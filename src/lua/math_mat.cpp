#include "lua/glm.hpp"
#include "lua/math.hpp"
#include <charconv>
#include <darmok/math.hpp>
#include <darmok/stream.hpp>
#include <glm/detail/qualifier.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/fwd.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/intersect.hpp>
#include <glm/gtx/transform.hpp>
#include <optional>
#include <string>
#include <tuple>

namespace darmok
{
    static std::optional<int> getIndex(const LuaRef& key) noexcept
    {
        if(key.isNumber())
        {
            return key.unsafe_cast<int>();
        }
        if(key.isString())
        {
            auto const str = key.unsafe_cast<std::string>();
            int idx = 0;
            auto const [ptr, ec] = std::from_chars(str.data(), str.data() + str.size(), idx);
            if(ec == std::errc{} && ptr == str.data() + str.size())
            {
                return idx;
            }
        }
        return std::nullopt;
    }

    template <typename M, IsLuaClass C>
    static void configLuaGlmMat(C& cls) noexcept
    {
        tryLog([&]
        {
            using mat = M;
            using val = typename M::value_type;
            LuaGlm::configUsertype<mat>(cls);
            cls.addStaticProperty("id", []()
            {
                return mat(1);
            });
            cls.addFunction("inverse", luaResolve<mat(const mat&)>(glm::inverse));
            cls.addFunction("transpose", luaResolve<mat(const mat&)>(glm::transpose));
            cls.addFunction("det", luaResolve<val(const mat&)>(glm::determinant));
            cls.addIndexMetaMethod([](mat& m, const LuaRef& key, lua_State* L) -> LuaRef
            {
                auto const idx = getIndex(key);
                if(!idx || *idx < 0 || *idx >= static_cast<int>(mat::length()))
                {
                    return LuaRef{L};
                }
                auto result = luabridge::Stack<typename mat::col_type>::push(L, m[*idx]);
                if(!result)
                {
                    throw LuaError{result.message()};
                }
                return LuaRef::fromStack(L);
            });
            cls.addNewIndexMetaMethod([](mat& m, const LuaRef& key, const LuaRef& value, lua_State* L) -> LuaRef
            {
                auto const idx = getIndex(key);
                if(idx && *idx >= 0 && *idx < static_cast<int>(mat::length()))
                {
                    m[*idx] = value.unsafe_cast<typename mat::col_type>();
                }
                return LuaRef{L};
            });
        });
    }

    void LuaMath::bindGlmMat(lua_State* L)
    {
        tryLog([&]
        {
            auto mat3 = luabridge::getGlobalNamespace(L).beginClass<glm::mat3>("Mat3", luaClassOptions);
            mat3.addConstructor<void(glm::f32), void(glm::vec3, glm::vec3, glm::vec3)>();
            configLuaGlmMat<glm::mat3>(mat3);
            mat3.addFunction("__mul", [](const glm::mat3& mat1, const glm::mat3& mat2)
            {
                return mat1 * mat2;
            }, [](const glm::mat3& mat, float val)
            {
                return mat * val;
            }, [](const glm::mat3& mat, const glm::vec3& vec)
            {
                return mat * vec;
            });
            auto mat4 = luabridge::getGlobalNamespace(L).beginClass<glm::mat4>("Mat4", luaClassOptions);
            mat4.addConstructor<void(glm::f32), void(glm::vec4, glm::vec4, glm::vec4, glm::vec4)>();
            mat4.addStaticFunction("ortho", luaResolve<glm::mat4(float, float, float, float, float, float)>(&Math::ortho), luaResolve<glm::mat4(const glm::vec2&, const glm::vec2&, float, float)>(&Math::ortho));
            mat4.addStaticFunction("perspective", luaResolve<glm::mat4(float, float, float, float)>(&Math::perspective), luaResolve<glm::mat4(float, float, float)>(&Math::perspective));
            mat4.addStaticFunction("frustum", luaResolve<glm::mat4(float, float, float, float, float, float)>(&Math::frustum), luaResolve<glm::mat4(const glm::vec2&, const glm::vec2&, float, float)>(&Math::frustum));
            mat4.addStaticFunction("look_at", luaResolve<glm::mat4(const glm::vec3&, const glm::vec3&, const glm::vec3&)>(&glm::lookAt));
            mat4.addStaticFunction("rotate", luaResolve<glm::mat4(const glm::quat&)>(&glm::mat4_cast), [](const glm::mat4& mat, const glm::quat& quat)
            {
                return mat * glm::mat4_cast(quat);
            });
            mat4.addStaticFunction("scale", luaResolve<glm::mat4(const glm::vec3&)>(&glm::scale), luaResolve<glm::mat4(const glm::mat4&, const glm::vec3&)>(&glm::scale));
            mat4.addStaticFunction("translate", luaResolve<glm::mat4(const glm::vec3&)>(&glm::translate), luaResolve<glm::mat4(const glm::mat4&, const glm::vec3&)>(&glm::translate));
            mat4.addStaticFunction("transform", &Math::transform);
            mat4.addFunction("decompose", [](const glm::mat4& mat)
            {
                glm::vec3 pos;
                glm::quat rot;
                glm::vec3 scale;
                Math::decompose(mat, pos, rot, scale);
                return std::make_tuple(pos, rot, scale);
            });
            mat4.addStaticFunction("translate_rotate_scale", &Math::transform);
            configLuaGlmMat<glm::mat4>(mat4);
            mat4.addFunction("__mul", [](const glm::mat4& mat1, const glm::mat4& mat2)
            {
                return mat1 * mat2;
            }, [](const glm::mat4& mat, float val)
            {
                return mat * val;
            }, [](const glm::mat4& mat, const glm::vec3& vec) -> glm::vec3
            {
                return mat * glm::vec4(vec, 1);
            }, [](const glm::mat4& mat, const glm::vec4& vec)
            {
                return mat * vec;
            }, [](const glm::mat4& mat, const glm::quat& quat)
            {
                return mat * glm::mat4_cast(quat);
            });
        });
    }
} // namespace darmok
