#include "lua/glm.hpp"
#include "lua/math.hpp"
#include <cmath>
#include <darmok/math.hpp>
#include <darmok/stream.hpp>
#include <glm/detail/qualifier.hpp>
#include <glm/detail/type_quat.hpp>
#include <glm/detail/type_vec3.hpp>
#include <glm/detail/type_vec4.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_projection.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/ext/vector_int2.hpp>
#include <glm/ext/vector_int3.hpp>
#include <glm/ext/vector_int4.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <glm/ext/vector_uint3.hpp>
#include <glm/ext/vector_uint4.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/glm.hpp>
#include <glm/gtx/norm.hpp>
#include <glm/gtx/rotate_normalized_axis.hpp>
#include <glm/gtx/rotate_vector.hpp>

namespace darmok
{
    template <glm::length_t L, glm::qualifier Q = glm::defaultp>
    static void configLuaGlmFloatVec(LuaClass<glm::vec<L, glm::f32, Q>>& cls) noexcept
    {
        StreamUtils::tryLog([&]
        {
            using vec = glm::vec<L, glm::f32, Q>;
            using val = glm::f32;
            LuaGlm::configVec(cls);
            luaAdd(cls, "norm", luaResolve<vec(const vec&)>(glm::normalize));
            luaAdd(cls, "radians", luaResolve<vec(const vec&)>(glm::radians));
            luaAdd(cls, "degrees", luaResolve<vec(const vec&)>(glm::degrees));
            luaAdd(cls, "clamp", luaResolve<vec(const vec&, const vec&, const vec&)>(glm::clamp), luaResolve<vec(const vec&, val, val)>(glm::clamp));
            luaAdd(cls, "almost_zero", [](const vec& v)
            {
                return Math::almostZero(v);
            }, [](const vec& v, int factor)
            {
                return Math::almostZero(v, factor);
            });
            luaAdd(cls, "dot", &glm::dot<L, val, Q>);
            luaAdd(cls, "lerp", &Math::lerp<vec>);
            luaAdd(cls, "length", luaResolve<val(const vec&)>(&glm::length));
            luaAdd(cls, "length2", luaResolve<val(const vec&)>(&glm::length2));
            luaAdd(cls, "abs", luaResolve<vec(const vec&)>(&glm::abs));
        });
    }

    void LuaMath::bindGlmVec(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto vec4 = luabridge::getGlobalNamespace(L).beginClass<glm::vec4>("Vec4", luaClassOptions);
            vec4.addConstructor(luaFactory<glm::vec4>([](float v)
            {
                return glm::vec4(v);
            }),
                                luaFactory<glm::vec4>([](float x, float y, float z, float w)
            {
                return glm::vec4(x, y, z, w);
            }),
                                luaFactory<glm::vec4>([](const glm::ivec2& v, float z, float w)
            {
                return glm::vec4(v, z, w);
            }),
                                luaFactory<glm::vec4>([](const glm::ivec3& v, float w)
            {
                return glm::vec4(v, w);
            }),
                                luaFactory<glm::vec4>([](const glm::ivec4& v)
            {
                return glm::vec4(v);
            }),
                                luaFactory<glm::vec4>([](const glm::uvec2& v, float z, float w)
            {
                return glm::vec4(v, z, w);
            }),
                                luaFactory<glm::vec4>([](const glm::uvec3& v, float w)
            {
                return glm::vec4(v, w);
            }),
                                luaFactory<glm::vec4>([](const glm::uvec4& v)
            {
                return glm::vec4(v);
            }),
                                luaFactory<glm::vec4>([](const glm::vec2& v, float z, float w)
            {
                return glm::vec4(v, z, w);
            }),
                                luaFactory<glm::vec4>([](const glm::vec3& v, float w)
            {
                return glm::vec4(v, w);
            }),
                                luaFactory<glm::vec4>([](const LuaTableArg<glm::vec4>& tab)
            {
                return tab.value;
            }));
            luaAdd(vec4, "x", &glm::vec4::x);
            luaAdd(vec4, "y", &glm::vec4::y);
            luaAdd(vec4, "z", &glm::vec4::z);
            luaAdd(vec4, "w", &glm::vec4::w);
            luaAdd(vec4, "rotate", luaResolve<glm::vec4(const glm::vec4&, const glm::f32&, const glm::vec3&)>(glm::rotate));
            luaAdd(vec4, "rotate_x", luaResolve<glm::vec4(const glm::vec4&, const glm::f32&)>(glm::rotateX));
            luaAdd(vec4, "rotate_y", luaResolve<glm::vec4(const glm::vec4&, const glm::f32&)>(glm::rotateY));
            luaAdd(vec4, "rotate_z", luaResolve<glm::vec4(const glm::vec4&, const glm::f32&)>(glm::rotateZ));
            configLuaGlmFloatVec(vec4);
            luaAdd(vec4, "__mul", luaResolve<glm::vec4(const glm::vec4&, const glm::vec4&)>(glm::operator*), luaResolve<glm::vec4(const glm::vec4&, float)>(glm::operator*), luaResolve<glm::vec4(const glm::vec4&, const glm::quat&)>(glm::operator*));

            auto vec3 = luabridge::getGlobalNamespace(L).beginClass<glm::vec3>("Vec3", luaClassOptions);
            vec3.addConstructor(luaFactory<glm::vec3>([](float v)
            {
                return glm::vec3(v);
            }),
                                luaFactory<glm::vec3>([](float x, float y, float z)
            {
                return glm::vec3(x, y, z);
            }),
                                luaFactory<glm::vec3>([](const glm::ivec2& v, float z)
            {
                return glm::vec3(v, z);
            }),
                                luaFactory<glm::vec3>([](const glm::ivec3& v)
            {
                return glm::vec3(v);
            }),
                                luaFactory<glm::vec3>([](const glm::ivec4& v)
            {
                return glm::vec3(v);
            }),
                                luaFactory<glm::vec3>([](const glm::uvec2& v, float z)
            {
                return glm::vec3(v, z);
            }),
                                luaFactory<glm::vec3>([](const glm::uvec3& v)
            {
                return glm::vec3(v);
            }),
                                luaFactory<glm::vec3>([](const glm::uvec4& v)
            {
                return glm::vec3(v);
            }),
                                luaFactory<glm::vec3>([](const glm::vec2& v, float z)
            {
                return glm::vec3(v, z);
            }),
                                luaFactory<glm::vec3>([](const glm::vec4& v)
            {
                return glm::vec3(v);
            }),
                                luaFactory<glm::vec3>([](const LuaTableArg<glm::vec3>& tab)
            {
                return tab.value;
            }));
            luaAdd(vec3, "x", &glm::vec3::x);
            luaAdd(vec3, "y", &glm::vec3::y);
            luaAdd(vec3, "z", &glm::vec3::z);
            luaAddStaticValue(vec3, "left", glm::vec3(-1, 0, 0));
            luaAddStaticValue(vec3, "right", glm::vec3(1, 0, 0));
            luaAddStaticValue(vec3, "up", glm::vec3(0, 1, 0));
            luaAddStaticValue(vec3, "down", glm::vec3(0, -1, 0));
            luaAddStaticValue(vec3, "forward", glm::vec3(0, 0, 1));
            luaAddStaticValue(vec3, "backward", glm::vec3(0, 0, -1));
            luaAdd(vec3, "cross", luaResolve<glm::vec3(const glm::vec3&, const glm::vec3&)>(glm::cross));
            luaAdd(vec3, "project", luaResolve<glm::vec3(const glm::vec3&, const glm::mat4&, const glm::mat4&, const glm::ivec4&)>(glm::project));
            luaAdd(vec3, "unproject", luaResolve<glm::vec3(const glm::vec3&, const glm::mat4&, const glm::mat4&, const glm::ivec4&)>(glm::unProject));
            luaAdd(vec3, "rotate", luaResolve<glm::vec3(const glm::vec3&, const float&, const glm::vec3&)>(glm::rotate));
            luaAdd(vec3, "rotate_x", luaResolve<glm::vec3(const glm::vec3&, const glm::f32&)>(glm::rotateX));
            luaAdd(vec3, "rotate_y", luaResolve<glm::vec3(const glm::vec3&, const glm::f32&)>(glm::rotateY));
            luaAdd(vec3, "rotate_z", luaResolve<glm::vec3(const glm::vec3&, const glm::f32&)>(glm::rotateZ));
            luaAdd(vec3, "move_towards", &Math::moveTowards);
            luaAdd(vec3, "rotate_towards", luaResolve<glm::vec3(const glm::vec3&, const glm::vec3&, float, float)>(&Math::rotateTowards));
            configLuaGlmFloatVec(vec3);
            luaAdd(vec3, "__mul", luaResolve<glm::vec3(const glm::vec3&, const glm::vec3&)>(glm::operator*), luaResolve<glm::vec3(const glm::vec3&, float)>(glm::operator*), [](const glm::vec3& vec, const glm::quat& quat) -> glm::vec3
            {
                return vec * quat;
            });

            auto vec2 = luabridge::getGlobalNamespace(L).beginClass<glm::vec2>("Vec2", luaClassOptions);
            vec2.addConstructor(luaFactory<glm::vec2>([](float v)
            {
                return glm::vec2(v);
            }),
                                luaFactory<glm::vec2>([](float x, float y)
            {
                return glm::vec2(x, y);
            }),
                                luaFactory<glm::vec2>([](const glm::ivec2& v)
            {
                return glm::vec2(v);
            }),
                                luaFactory<glm::vec2>([](const glm::ivec3& v)
            {
                return glm::vec2(v);
            }),
                                luaFactory<glm::vec2>([](const glm::ivec4& v)
            {
                return glm::vec2(v);
            }),
                                luaFactory<glm::vec2>([](const glm::uvec2& v)
            {
                return glm::vec2(v);
            }),
                                luaFactory<glm::vec2>([](const glm::uvec3& v)
            {
                return glm::vec2(v);
            }),
                                luaFactory<glm::vec2>([](const glm::uvec4& v)
            {
                return glm::vec2(v);
            }),
                                luaFactory<glm::vec2>([](const glm::vec3& v)
            {
                return glm::vec2(v);
            }),
                                luaFactory<glm::vec2>([](const glm::vec4& v)
            {
                return glm::vec2(v);
            }),
                                luaFactory<glm::vec2>([](const LuaTableArg<glm::vec2>& tab)
            {
                return tab.value;
            }));
            luaAdd(vec2, "x", &glm::vec2::x);
            luaAdd(vec2, "y", &glm::vec2::y);
            luaAdd(vec2, "rotate", [](const glm::vec2& v, float angle)
            {
                return glm::rotate(v, angle);
            });
            vec2.addProperty("angle", [](const glm::vec2& v)
            {
                return std::atan2(v.y, v.x);
            });
            vec2.addProperty("vert_angle", [](const glm::vec2& v)
            {
                return std::atan2(v.x, v.y);
            });
            configLuaGlmFloatVec(vec2);
        });
    }
} // namespace darmok