#pragma once

#include "lua/lua.hpp"
#include "lua/utils.hpp"
#include <darmok/convert.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/stream.hpp>

#include <LuaBridge/Vector.h>

namespace darmok
{
    template <typename T>
        requires std::is_base_of_v<google::protobuf::Message, T>
    class LuaProtobufBinding final
    {
      private:
        // the class registration stays open (on the lua stack) while the binding is alive,
        // bindings must be destroyed in reverse creation order (which is what happens with scoped variables)
        LuaClass<T> _class;
        using Message = google::protobuf::Message;

        static std::string_view getProtobufName(std::string_view name) noexcept
        {
            if(name.empty())
            {
                name = T::descriptor()->name();
            }
            return name;
        }

        // registers a lua property for a field with the given converter,
        // repeated fields are exposed as a vector
        template <typename Converter, typename V>
        void fieldProperty(const google::protobuf::FieldDescriptor& field) noexcept
        {
            if(field.is_repeated())
            {
                setProperty(field.name(),
                            [&field](const T& msg)
                {
                    return Converter{field}.getVector(msg);
                },
                            [&field](T& msg, const std::vector<V>& val)
                {
                    Converter{field}.setVector(msg, val);
                });
            }
            else
            {
                setProperty(field.name(),
                            [&field](const T& msg) -> V
                {
                    return Converter{field}.get(msg);
                },
                            [&field](T& msg, const V& val)
                {
                    Converter{field}.set(msg, val);
                });
            }
        }

        void basicProperty(const google::protobuf::FieldDescriptor& field) noexcept
        {
            using namespace google::protobuf;

            // message fields (and maps, which are repeated message fields)
            // are bound with protobufProperty or convertProtobufProperty
            switch(field.cpp_type())
            {
            case FieldDescriptor::CPPTYPE_INT32:
                return fieldProperty<darmok::protobuf::Int32FieldConverter<int32_t>, int32_t>(field);
            case FieldDescriptor::CPPTYPE_INT64:
                return fieldProperty<darmok::protobuf::Int64FieldConverter<int64_t>, int64_t>(field);
            case FieldDescriptor::CPPTYPE_UINT32:
                return fieldProperty<darmok::protobuf::Uint32FieldConverter<uint32_t>, uint32_t>(field);
            case FieldDescriptor::CPPTYPE_UINT64:
                return fieldProperty<darmok::protobuf::Uint64FieldConverter<uint64_t>, uint64_t>(field);
            case FieldDescriptor::CPPTYPE_DOUBLE:
                return fieldProperty<darmok::protobuf::DoubleFieldConverter<double>, double>(field);
            case FieldDescriptor::CPPTYPE_FLOAT:
                return fieldProperty<darmok::protobuf::FloatFieldConverter<float>, float>(field);
            case FieldDescriptor::CPPTYPE_BOOL:
                return fieldProperty<darmok::protobuf::BoolFieldConverter<bool>, bool>(field);
            case FieldDescriptor::CPPTYPE_ENUM:
                return fieldProperty<darmok::protobuf::EnumFieldConverter<int>, int>(field);
            case FieldDescriptor::CPPTYPE_STRING:
                return fieldProperty<darmok::protobuf::StringFieldConverter<std::string>, std::string>(field);
            case FieldDescriptor::CPPTYPE_MESSAGE:
                break;
            }
        }

        // luabridge can throw while registering, log the error instead of terminating
        template <typename... Fs>
        void setProperty(std::string_view name, Fs&&... funcs) noexcept
        {
            try
            {
                auto const key = std::string{name};
                _class.addProperty(key.c_str(), std::forward<Fs>(funcs)...);
            }
            catch(const std::exception& ex)
            {
                StreamUtils::log(std::string{"could not bind lua property: "} + ex.what(), true);
            }
        }

      public:
        LuaProtobufBinding(LuaClass<T>&& cls, bool autoRegister = true) noexcept
            : _class{std::move(cls)}
        {
            if(autoRegister)
            {
                // available both in the class and in the instances
                setProperty("type_id", [](const T&) -> IdType
                {
                    return protobuf::getTypeId<T>();
                });
                try
                {
                    _class.addStaticProperty("type_id", []() -> IdType
                    {
                        return protobuf::getTypeId<T>();
                    });
                }
                catch(const std::exception& ex)
                {
                    StreamUtils::log(std::string{"could not bind lua property: "} + ex.what(), true);
                }
                auto desc = T::descriptor();
                for(int i = 0; i < desc->field_count(); ++i)
                {
                    const auto* field = desc->field(i);
                    if(field == nullptr)
                    {
                        continue;
                    }
                    basicProperty(*field);
                }
            }
        }

        LuaProtobufBinding(lua_State* L, std::string_view name = {}, bool autoRegister = true)
            : LuaProtobufBinding(beginClass(L, name), autoRegister)
        {
        }

        // starts the class registration, with a default constructor
        static LuaClass<T> beginClass(lua_State* L, std::string_view name = {})
        {
            auto const cname = std::string{getProtobufName(name)};
            auto cls = luabridge::getGlobalNamespace(L).beginClass<T>(cname.c_str(), luaClassOptions);
            cls.template addConstructor<void()>();
            return cls;
        }

        // access to the class to add more registrations
        LuaClass<T>& cls() noexcept
        {
            return _class;
        }

        LuaProtobufBinding& basicProperty(std::string_view name) noexcept
        {
            auto desc = T::descriptor();
            auto field = desc->FindFieldByName(std::string{name});
            if(field)
            {
                basicProperty(*field);
            }
            return *this;
        }

        template <typename P>
        LuaProtobufBinding& protobufProperty(std::string_view name) noexcept
            requires std::is_base_of_v<Message, P>
        {
            auto desc = T::descriptor();
            auto field = desc->FindFieldByName(std::string{name});
            if(!field)
            {
                return *this;
            }

            setProperty(name,
                        [field](T& msg) -> P*
            {
                auto sub = msg.GetReflection()->MutableMessage(&msg, field);
                return static_cast<P*>(sub);
            },
                        [field](T& msg, const P& val)
            {
                auto sub = msg.GetReflection()->MutableMessage(&msg, field);
                sub->CopyFrom(val);
            });

            return *this;
        }

        template <typename V, typename P, typename ConvertTo, typename ConvertFrom>
        LuaProtobufBinding& convertProtobufProperty(std::string_view name, ConvertTo convertTo, ConvertFrom convertFrom) noexcept
            requires std::is_base_of_v<Message, P> && (std::invocable<ConvertTo, const P&> && std::same_as<std::invoke_result_t<ConvertTo, const P&>, V>) && (std::invocable<ConvertFrom, const V&> && std::same_as<std::invoke_result_t<ConvertFrom, const V&>, P>)
        {
            auto desc = T::descriptor();
            auto field = desc->FindFieldByName(std::string{name});
            if(!field)
            {
                return *this;
            }

            setProperty(name,
                        [field, convertTo = std::move(convertTo)](T& msg) -> V
            {
                auto sub = msg.GetReflection()->MutableMessage(&msg, field);
                return convertTo(static_cast<P&>(*sub));
            },
                        [field, convertFrom = std::move(convertFrom)](T& msg, const V& val)
            {
                auto sub = msg.GetReflection()->MutableMessage(&msg, field);
                sub->CopyFrom(convertFrom(val));
            });

            return *this;
        }

        template <typename V, typename P = typename V::Definition>
        LuaProtobufBinding& convertProtobufProperty(std::string_view name) noexcept
            requires std::is_base_of_v<Message, P> && IsMutuallyConvertible<V, P>
        {
            return convertProtobufProperty<V, P>(name,
                                                 convert<V, P>,
                                                 convert<P, V>);
        }
    };
} // namespace darmok