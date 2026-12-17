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
    template <typename V, IsLuaClass C>
    static void configLuaGlmFloatVec(C& cls) noexcept
    {
        tryLog([&]
        {
            using vec = V;
            using val = typename V::value_type;
            LuaGlm::configVec<vec>(cls);
            cls.addFunction("norm", luaResolve<vec(const vec&)>(glm::normalize));
            cls.addFunction("radians", luaResolve<vec(const vec&)>(glm::radians));
            cls.addFunction("degrees", luaResolve<vec(const vec&)>(glm::degrees));
            cls.addFunction("clamp", luaResolve<vec(const vec&, const vec&, const vec&)>(glm::clamp), luaResolve<vec(const vec&, val, val)>(glm::clamp));
            cls.addFunction("almost_zero", [](const vec& v)
            {
                return Math::almostZero(v);
            }, [](const vec& v, int factor)
            {
                return Math::almostZero(v, factor);
            });
            cls.addFunction("dot", luaResolve<val(const vec&, const vec&)>(&glm::dot));
            cls.addFunction("lerp", &Math::lerp<vec>);
            cls.addFunction("length", luaResolve<val(const vec&)>(&glm::length));
            cls.addFunction("length2", luaResolve<val(const vec&)>(&glm::length2));
            cls.addFunction("abs", luaResolve<vec(const vec&)>(&glm::abs));
        });
    }

    void LuaMath::bindGlmVec(lua_State* L)
    {
        tryLog([&]
        {
            auto vec4 = luabridge::getGlobalNamespace(L).beginClass<glm::vec4>("Vec4", luaClassOptions);
            vec4.addConstructor(luaConstructor<glm::vec4, float>(),
                                luaConstructor<glm::vec4, float, float, float, float>(),
                                luaConstructor<glm::vec4, const glm::ivec2&, float, float>(),
                                luaConstructor<glm::vec4, const glm::ivec3&, float>(),
                                luaConstructor<glm::vec4, const glm::ivec4&>(),
                                luaConstructor<glm::vec4, const glm::uvec2&, float, float>(),
                                luaConstructor<glm::vec4, const glm::uvec3&, float>(),
                                luaConstructor<glm::vec4, const glm::uvec4&>(),
                                luaConstructor<glm::vec4, const glm::vec2&, float, float>(),
                                luaConstructor<glm::vec4, const glm::vec3&, float>(),
                                luaConstructor<glm::vec4, const glm::vec4&>());
            vec4.addProperty("x", &glm::vec4::x, &glm::vec4::x);
            vec4.addProperty("y", &glm::vec4::y, &glm::vec4::y);
            vec4.addProperty("z", &glm::vec4::z, &glm::vec4::z);
            vec4.addProperty("w", &glm::vec4::w, &glm::vec4::w);
            vec4.addFunction("rotate", luaResolve<glm::vec4(const glm::vec4&, const glm::f32&, const glm::vec3&)>(glm::rotate));
            vec4.addFunction("rotate_x", luaResolve<glm::vec4(const glm::vec4&, const glm::f32&)>(glm::rotateX));
            vec4.addFunction("rotate_y", luaResolve<glm::vec4(const glm::vec4&, const glm::f32&)>(glm::rotateY));
            vec4.addFunction("rotate_z", luaResolve<glm::vec4(const glm::vec4&, const glm::f32&)>(glm::rotateZ));
            configLuaGlmFloatVec<glm::vec4>(vec4);
            vec4.addFunction("__mul", luaResolve<glm::vec4(const glm::vec4&, const glm::vec4&)>(glm::operator*), luaResolve<glm::vec4(const glm::vec4&, float)>(glm::operator*), luaResolve<glm::vec4(const glm::vec4&, const glm::quat&)>(glm::operator*));

            auto vec3 = luabridge::getGlobalNamespace(L).beginClass<glm::vec3>("Vec3", luaClassOptions);
            vec3.addConstructor(luaConstructor<glm::vec3, float>(),
                                luaConstructor<glm::vec3, float, float, float>(),
                                luaConstructor<glm::vec3, const glm::ivec2&, float>(),
                                luaConstructor<glm::vec3, const glm::ivec3&>(),
                                luaConstructor<glm::vec3, const glm::ivec4&>(),
                                luaConstructor<glm::vec3, const glm::uvec2&, float>(),
                                luaConstructor<glm::vec3, const glm::uvec3&>(),
                                luaConstructor<glm::vec3, const glm::uvec4&>(),
                                luaConstructor<glm::vec3, const glm::vec2&, float>(),
                                luaConstructor<glm::vec3, const glm::vec4&>(),
                                luaConstructor<glm::vec3, const glm::vec3&>());
            vec3.addProperty("x", &glm::vec3::x, &glm::vec3::x);
            vec3.addProperty("y", &glm::vec3::y, &glm::vec3::y);
            vec3.addProperty("z", &glm::vec3::z, &glm::vec3::z);
            vec3.addStaticProperty("left", []()
            {
                return glm::vec3(-1, 0, 0);
            });
            vec3.addStaticProperty("right", []()
            {
                return glm::vec3(1, 0, 0);
            });
            vec3.addStaticProperty("up", []()
            {
                return glm::vec3(0, 1, 0);
            });
            vec3.addStaticProperty("down", []()
            {
                return glm::vec3(0, -1, 0);
            });
            vec3.addStaticProperty("forward", []()
            {
                return glm::vec3(0, 0, 1);
            });
            vec3.addStaticProperty("backward", []()
            {
                return glm::vec3(0, 0, -1);
            });
            vec3.addFunction("cross", luaResolve<glm::vec3(const glm::vec3&, const glm::vec3&)>(glm::cross));
            vec3.addFunction("project", luaResolve<glm::vec3(const glm::vec3&, const glm::mat4&, const glm::mat4&, const glm::ivec4&)>(glm::project));
            vec3.addFunction("unproject", luaResolve<glm::vec3(const glm::vec3&, const glm::mat4&, const glm::mat4&, const glm::ivec4&)>(glm::unProject));
            vec3.addFunction("rotate", luaResolve<glm::vec3(const glm::vec3&, const float&, const glm::vec3&)>(glm::rotate));
            vec3.addFunction("rotate_x", luaResolve<glm::vec3(const glm::vec3&, const glm::f32&)>(glm::rotateX));
            vec3.addFunction("rotate_y", luaResolve<glm::vec3(const glm::vec3&, const glm::f32&)>(glm::rotateY));
            vec3.addFunction("rotate_z", luaResolve<glm::vec3(const glm::vec3&, const glm::f32&)>(glm::rotateZ));
            vec3.addFunction("move_towards", &Math::moveTowards);
            vec3.addFunction("rotate_towards", luaResolve<glm::vec3(const glm::vec3&, const glm::vec3&, float, float)>(&Math::rotateTowards));
            configLuaGlmFloatVec<glm::vec3>(vec3);
            vec3.addFunction("__mul", luaResolve<glm::vec3(const glm::vec3&, const glm::vec3&)>(glm::operator*), luaResolve<glm::vec3(const glm::vec3&, float)>(glm::operator*), [](const glm::vec3& vec, const glm::quat& quat) -> glm::vec3
            {
                return vec * quat;
            });

            auto vec2 = luabridge::getGlobalNamespace(L).beginClass<glm::vec2>("Vec2", luaClassOptions);
            vec2.addConstructor(luaConstructor<glm::vec2, float>(),
                                luaConstructor<glm::vec2, float, float>(),
                                luaConstructor<glm::vec2, const glm::ivec2&>(),
                                luaConstructor<glm::vec2, const glm::ivec3&>(),
                                luaConstructor<glm::vec2, const glm::ivec4&>(),
                                luaConstructor<glm::vec2, const glm::uvec2&>(),
                                luaConstructor<glm::vec2, const glm::uvec3&>(),
                                luaConstructor<glm::vec2, const glm::uvec4&>(),
                                luaConstructor<glm::vec2, const glm::vec3&>(),
                                luaConstructor<glm::vec2, const glm::vec4&>(),
                                luaConstructor<glm::vec2, const glm::vec2&>());
            vec2.addProperty("x", &glm::vec2::x, &glm::vec2::x);
            vec2.addProperty("y", &glm::vec2::y, &glm::vec2::y);
            vec2.addFunction("rotate", [](const glm::vec2& v, float angle)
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
            configLuaGlmFloatVec<glm::vec2>(vec2);
        });
    }
} // namespace darmok