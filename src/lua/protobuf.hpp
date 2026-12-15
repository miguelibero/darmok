#pragma once

#include "lua/lua.hpp"
#include "lua/utils.hpp"
#include <darmok/convert.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/stream.hpp>

#include <LuaBridge/Vector.h>

namespace darmok
{
    // functions to bind protobuf messages to lua,
    // the luabridge class object (C) is always passed as an argument
    // since luabridge::Namespace::Class<T> is private
    namespace LuaProtobufUtils
    {
        using Message = google::protobuf::Message;

        template <typename T>
        concept IsMessage = std::is_base_of_v<Message, T>;

        template <IsLuaClass C, typename... Fs>
        void setProperty(C& cls, std::string_view name, Fs&&... funcs) noexcept
        {
            try
            {
                auto const key = std::string{name};
                cls.addProperty(key.c_str(), std::forward<Fs>(funcs)...);
            }
            catch(const std::exception& ex)
            {
                StreamUtils::log(std::string{"could not bind lua property: "} + ex.what(), true);
            }
        }

        // registers a lua property for a field with the given converter,
        // repeated fields are exposed as a vector
        template <typename T, typename Converter, typename V, IsLuaClass C>
            requires IsMessage<T>
        void fieldProperty(C& cls, const google::protobuf::FieldDescriptor& field) noexcept
        {
            if(field.is_repeated())
            {
                setProperty(cls, field.name(),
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
                setProperty(cls, field.name(),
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

        // message fields (and maps, which are repeated message fields)
        // are bound with messageProperty or convertProperty
        template <typename T, IsLuaClass C>
            requires IsMessage<T>
        void basicProperty(C& cls, const google::protobuf::FieldDescriptor& field) noexcept
        {
            using namespace google::protobuf;

            switch(field.cpp_type())
            {
            case FieldDescriptor::CPPTYPE_INT32:
                return fieldProperty<T, darmok::protobuf::Int32FieldConverter<int32_t>, int32_t>(cls, field);
            case FieldDescriptor::CPPTYPE_INT64:
                return fieldProperty<T, darmok::protobuf::Int64FieldConverter<int64_t>, int64_t>(cls, field);
            case FieldDescriptor::CPPTYPE_UINT32:
                return fieldProperty<T, darmok::protobuf::Uint32FieldConverter<uint32_t>, uint32_t>(cls, field);
            case FieldDescriptor::CPPTYPE_UINT64:
                return fieldProperty<T, darmok::protobuf::Uint64FieldConverter<uint64_t>, uint64_t>(cls, field);
            case FieldDescriptor::CPPTYPE_DOUBLE:
                return fieldProperty<T, darmok::protobuf::DoubleFieldConverter<double>, double>(cls, field);
            case FieldDescriptor::CPPTYPE_FLOAT:
                return fieldProperty<T, darmok::protobuf::FloatFieldConverter<float>, float>(cls, field);
            case FieldDescriptor::CPPTYPE_BOOL:
                return fieldProperty<T, darmok::protobuf::BoolFieldConverter<bool>, bool>(cls, field);
            case FieldDescriptor::CPPTYPE_ENUM:
                return fieldProperty<T, darmok::protobuf::EnumFieldConverter<int>, int>(cls, field);
            case FieldDescriptor::CPPTYPE_STRING:
                return fieldProperty<T, darmok::protobuf::StringFieldConverter<std::string>, std::string>(cls, field);
            case FieldDescriptor::CPPTYPE_MESSAGE:
                break;
            }
        }

        template <typename T, IsLuaClass C>
            requires IsMessage<T>
        C& basicProperty(C& cls, std::string_view name) noexcept
        {
            auto desc = T::descriptor();
            auto field = desc->FindFieldByName(std::string{name});
            if(field)
            {
                basicProperty<T>(cls, *field);
            }
            return cls;
        }

        // registers the type id and the properties of all the basic fields
        template <typename T, IsLuaClass C>
            requires IsMessage<T>
        C& basicProperties(C& cls) noexcept
        {
            setProperty(cls, "type_id", [](const T&) -> IdType
            {
                return protobuf::getTypeId<T>();
            });
            try
            {
                cls.addStaticProperty("type_id", []() -> IdType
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
                basicProperty<T>(cls, *field);
            }
            return cls;
        }

        // creates a new constructible lua class for the message
        template <typename T>
            requires IsMessage<T>
        auto beginClass(lua_State* L, std::string_view name = {}, bool autoRegister = true)
        {
            auto const cname = std::string{name.empty() ? std::string_view{T::descriptor()->name()} : name};
            auto cls = luabridge::getGlobalNamespace(L).beginClass<T>(cname.c_str(), luaClassOptions);
            cls.template addConstructor<void()>();
            if(autoRegister)
            {
                basicProperties<T>(cls);
            }
            return cls;
        }

        // exposes a message field as a lua object of the message type P
        template <typename T, typename P, IsLuaClass C>
            requires IsMessage<T> && IsMessage<P>
        C& messageProperty(C& cls, std::string_view name) noexcept
        {
            auto desc = T::descriptor();
            auto field = desc->FindFieldByName(std::string{name});
            if(!field)
            {
                return cls;
            }

            setProperty(cls, name,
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
            return cls;
        }

        // exposes a message field of type P as a lua object of type V
        template <typename T, typename V, typename P, typename ConvertTo, typename ConvertFrom, IsLuaClass C>
            requires IsMessage<T> && IsMessage<P>
            && (std::invocable<ConvertTo, const P&> && std::same_as<std::invoke_result_t<ConvertTo, const P&>, V>)
            && (std::invocable<ConvertFrom, const V&> && std::same_as<std::invoke_result_t<ConvertFrom, const V&>, P>)
        C& convertProperty(C& cls, std::string_view name, ConvertTo convertTo, ConvertFrom convertFrom) noexcept
        {
            auto desc = T::descriptor();
            auto field = desc->FindFieldByName(std::string{name});
            if(!field)
            {
                return cls;
            }

            setProperty(cls, name,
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
            return cls;
        }

        template <typename T, typename V, typename P = typename V::Definition, IsLuaClass C>
            requires IsMessage<T> && IsMessage<P> && IsMutuallyConvertible<V, P>
        C& convertProperty(C& cls, std::string_view name) noexcept
        {
            return convertProperty<T, V, P>(cls, name, convert<V, P>, convert<P, V>);
        }
    } // namespace LuaProtobufUtils
} // namespace darmok
