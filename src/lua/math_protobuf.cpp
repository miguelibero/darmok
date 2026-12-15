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
        template <typename G, typename C, typename T>
            requires IsLuaClass<C>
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
                auto def = LuaProtobufBinding<protobuf::Uvec2>::beginClass(L, "Uvec2Def");
                LuaMathProtobufDetail::bindGlm<glm::uvec2>(def);
                LuaProtobufBinding{std::move(def)};
            }
            {
                auto def = LuaProtobufBinding<protobuf::Vec2>::beginClass(L, "Vec2Def");
                LuaMathProtobufDetail::bindGlm<glm::vec2>(def);
                LuaProtobufBinding{std::move(def)};
            }
            {
                auto def = LuaProtobufBinding<protobuf::Vec3>::beginClass(L, "Vec3Def");
                LuaMathProtobufDetail::bindGlm<glm::vec3>(def);
                LuaProtobufBinding{std::move(def)};
            }
            {
                auto def = LuaProtobufBinding<protobuf::Vec4>::beginClass(L, "Vec4Def");
                LuaMathProtobufDetail::bindGlm<glm::vec4>(def);
                LuaProtobufBinding{std::move(def)};
            }
            {
                auto def = LuaProtobufBinding<protobuf::Quat>::beginClass(L, "QuatDef");
                LuaMathProtobufDetail::bindGlm<glm::quat>(def);
                LuaProtobufBinding{std::move(def)};
            }
            {
                auto def = LuaProtobufBinding<protobuf::Mat3>::beginClass(L, "Mat3Def");
                LuaMathProtobufDetail::bindGlm<glm::mat3>(def);
                LuaProtobufBinding{std::move(def)}
                    .convertProtobufProperty<glm::vec3, protobuf::Vec3>("col1")
                    .convertProtobufProperty<glm::vec3, protobuf::Vec3>("col2")
                    .convertProtobufProperty<glm::vec3, protobuf::Vec3>("col3");
            }
            {
                auto def = LuaProtobufBinding<protobuf::Mat4>::beginClass(L, "Mat4Def");
                LuaMathProtobufDetail::bindGlm<glm::mat4>(def);
                LuaProtobufBinding{std::move(def)}
                    .convertProtobufProperty<glm::vec4, protobuf::Vec4>("col1")
                    .convertProtobufProperty<glm::vec4, protobuf::Vec4>("col2")
                    .convertProtobufProperty<glm::vec4, protobuf::Vec4>("col3")
                    .convertProtobufProperty<glm::vec4, protobuf::Vec4>("col4");
            }
            {
                auto def = LuaProtobufBinding<protobuf::Color>::beginClass(L, "ColorDef");
                LuaMathProtobufDetail::bindGlm<darmok::Color>(def);
                LuaProtobufBinding{std::move(def)};
            }
            {
                auto def = LuaProtobufBinding<protobuf::Color3>::beginClass(L, "Color3Def");
                LuaMathProtobufDetail::bindGlm<darmok::Color3>(def);
                LuaProtobufBinding{std::move(def)};
            }
        });
    }
} // namespace darmok
