#pragma once

#include "lua/lua.hpp"
#include "lua/utils.hpp"
#include <darmok/convert.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/stream.hpp>

#include <LuaBridge/Vector.h>

namespace darmok
{
    namespace LuaProtobufUtils
    {
        using Message = google::protobuf::Message;


        template <typename T>
        concept IsMessage = std::is_base_of_v<Message, T>;

        template <typename T>
        auto beginClass(lua_State* L, std::string name = {}, bool autoRegister = true)
        {
            if(name.empty())
            {
                name = T::descriptor()->name();
            }
            auto cls = luabridge::getGlobalNamespace(L).beginClass<T>(name.c_str(), luaClassOptions);
            cls.template addConstructor<void()>();

            if(autoRegister)
            {
                cls.addStaticProperty("type_id", [](const T&) -> IdType
                {
                    return protobuf::getTypeId<T>();
                });
                auto desc = T::descriptor();
                for(int i = 0; i < desc->field_count(); ++i)
                {
                    const auto* field = desc->field(i);
                    if(field == nullptr)
                    {
                        continue;
                    }
                    basicProperty(cls, *field);
                }
            }

            return cls;
        }

        // registers a lua property for a field with the given converter,
        // repeated fields are exposed as a vector
        template <typename Converter, typename V, typename C>
            requires IsLuaClass<C>
        C& fieldProperty(C& cls, const google::protobuf::FieldDescriptor& field) noexcept
        {
            if(field.is_repeated())
            {
                cls.template addProperty<V>(field.name(),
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
                cls.template addProperty<V>(field.name(),
                            [&field](const T& msg) -> V
                {
                    return Converter{field}.get(msg);
                },
                            [&field](T& msg, const V& val)
                {
                    Converter{field}.set(msg, val);
                });
            }
            return cls;
        }

        template <typename T, typename C>
            requires IsMessage<T> && IsLuaClass<C>
        C& basicProperty(C& cls, std::string_view name) noexcept
        {
            auto desc = T::descriptor();
            auto field = desc->FindFieldByName(std::string{name});
            if(field)
            {
                basicProperty(*field);
            }
            return cls;
        }


        template <typename C>
            requires IsLuaClass<C>
        void basicProperty(C& cls, const google::protobuf::FieldDescriptor& field) noexcept
        {
            using namespace google::protobuf;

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

        
        template <typename T, typename P, typename C>
                requires IsMessage<T> && IsMessage<P> && IsLuaClass<C>
        C& messageProperty(C& cls, std::string_view name) noexcept
        {
            auto desc = T::descriptor();
            auto field = desc->FindFieldByName(std::string{name});
            if(!field)
            {
                return cls;
            }

            cls.addProperty(name,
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

             
        template <typename V, typename T, typename ConvertTo, typename ConvertFrom, typename C>
            requires IsMessage<T> && IsLuaClass<C>
                && (std::invocable<ConvertTo, const T&> && std::same_as<std::invoke_result_t<ConvertTo, const T&>, V>)
                && (std::invocable<ConvertFrom, const V&> && std::same_as<std::invoke_result_t<ConvertFrom, const V&>, T>)
        C& convertProperty(C& cls, std::string_view name, ConvertTo convertTo, ConvertFrom convertFrom) noexcept
        {
            auto desc = T::descriptor();
            auto field = desc->FindFieldByName(std::string{name});
            if(!field)
            {
                return *this;
            }

            cls.addProperty(name,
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

        template <typename V, typename T = typename V::Definition, typename C>
        C& convertProperty(C& cls, std::string_view name) noexcept
            requires IsMessage<T> && IsLuaClass<C> && IsMutuallyConvertible<V, T>
        {
            return convertProperty<V, T>(cls, name,
                                                 convert<V, T>,
                                                 convert<T, V>);
        }

    } // namespace LuaProtobufUtils
} // namespace darmok
