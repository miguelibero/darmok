#include "lua/math.hpp"
#include "lua/protobuf.hpp"
#include <darmok/color_fwd.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/protobuf/math.pb.h>
#include <darmok/stream.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <glm/fwd.hpp>
#include <utility>

namespace darmok
{
    namespace LuaMathProtobufDetail
    {
        template <typename G, typename T, IsLuaClass C>
        static void bindGlm(C& cls)
        {
            cls.addProperty("glm", [](const T& self)
            {
                return convert<G>(self);
            }, [](T& self, const G& v)
            {
                self = convert<T>(v);
            });
        }

    } // namespace LuaMathProtobufDetail

    void LuaMath::bindProtobuf(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            {
                auto def = LuaProtobufUtils::beginClass<protobuf::Uvec2>(L, "Uvec2Def", false);
                LuaMathProtobufDetail::bindGlm<glm::uvec2, protobuf::Uvec2>(def);
                LuaProtobufUtils::basicProperties<protobuf::Uvec2>(def);
            }
            {
                auto def = LuaProtobufUtils::beginClass<protobuf::Vec2>(L, "Vec2Def", false);
                LuaMathProtobufDetail::bindGlm<glm::vec2, protobuf::Vec2>(def);
                LuaProtobufUtils::basicProperties<protobuf::Vec2>(def);
            }
            {
                auto def = LuaProtobufUtils::beginClass<protobuf::Vec3>(L, "Vec3Def", false);
                LuaMathProtobufDetail::bindGlm<glm::vec3, protobuf::Vec3>(def);
                LuaProtobufUtils::basicProperties<protobuf::Vec3>(def);
            }
            {
                auto def = LuaProtobufUtils::beginClass<protobuf::Vec4>(L, "Vec4Def", false);
                LuaMathProtobufDetail::bindGlm<glm::vec4, protobuf::Vec4>(def);
                LuaProtobufUtils::basicProperties<protobuf::Vec4>(def);
            }
            {
                auto def = LuaProtobufUtils::beginClass<protobuf::Quat>(L, "QuatDef", false);
                LuaMathProtobufDetail::bindGlm<glm::quat, protobuf::Quat>(def);
                LuaProtobufUtils::basicProperties<protobuf::Quat>(def);
            }
            {
                auto def = LuaProtobufUtils::beginClass<protobuf::Mat3>(L, "Mat3Def", false);
                LuaMathProtobufDetail::bindGlm<glm::mat3, protobuf::Mat3>(def);
                LuaProtobufUtils::basicProperties<protobuf::Mat3>(def);
                LuaProtobufUtils::convertProperty<protobuf::Mat3, glm::vec3, protobuf::Vec3>(def, "col1");
                LuaProtobufUtils::convertProperty<protobuf::Mat3, glm::vec3, protobuf::Vec3>(def, "col2");
                LuaProtobufUtils::convertProperty<protobuf::Mat3, glm::vec3, protobuf::Vec3>(def, "col3");
            }
            {
                auto def = LuaProtobufUtils::beginClass<protobuf::Mat4>(L, "Mat4Def", false);
                LuaMathProtobufDetail::bindGlm<glm::mat4, protobuf::Mat4>(def);
                LuaProtobufUtils::basicProperties<protobuf::Mat4>(def);
                LuaProtobufUtils::convertProperty<protobuf::Mat4, glm::vec4, protobuf::Vec4>(def, "col1");
                LuaProtobufUtils::convertProperty<protobuf::Mat4, glm::vec4, protobuf::Vec4>(def, "col2");
                LuaProtobufUtils::convertProperty<protobuf::Mat4, glm::vec4, protobuf::Vec4>(def, "col3");
                LuaProtobufUtils::convertProperty<protobuf::Mat4, glm::vec4, protobuf::Vec4>(def, "col4");
            }
            {
                auto def = LuaProtobufUtils::beginClass<protobuf::Color>(L, "ColorDef", false);
                LuaMathProtobufDetail::bindGlm<darmok::Color, protobuf::Color>(def);
                LuaProtobufUtils::basicProperties<protobuf::Color>(def);
            }
            {
                auto def = LuaProtobufUtils::beginClass<protobuf::Color3>(L, "Color3Def", false);
                LuaMathProtobufDetail::bindGlm<darmok::Color3, protobuf::Color3>(def);
                LuaProtobufUtils::basicProperties<protobuf::Color3>(def);
            }
        });
    }
} // namespace darmok
