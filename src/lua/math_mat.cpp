#include "lua/glm.hpp"
#include "lua/math.hpp"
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
#include <charconv>
#include <optional>
#include <string>
#include <tuple>

namespace darmok
{
    // luabridge converts the key to a string in place before calling the index fallback,
    // so the numeric keys can arrive as numbers or as strings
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

    template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q = glm::defaultp>
    static void configLuaGlmMat(LuaClass<glm::mat<L1, L2, T, Q>>& cls) noexcept
    {
        StreamUtils::tryLog([&]
        {
            using mat = glm::mat<L1, L2, T, Q>;
            using val = T;
            LuaGlm::configUsertype(cls);
            luaAddStaticValue(cls, "id", mat(1));
            luaAdd(cls, "inverse", luaResolve<mat(const mat&)>(glm::inverse));
            luaAdd(cls, "transpose", luaResolve<mat(const mat&)>(glm::transpose));
            luaAdd(cls, "det", luaResolve<val(const mat&)>(glm::determinant));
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
                    m[*idx] = value.unsafe_cast<LuaTableArg<typename mat::col_type>>();
                }
                return LuaRef{L};
            });
        });
    }

    void LuaMath::bindGlmMat(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto mat3 = luabridge::getGlobalNamespace(L).beginClass<glm::mat3>("Mat3", luaClassOptions);
mat3.addConstructor<void(glm::f32), void(glm::vec3, glm::vec3, glm::vec3)>();
            configLuaGlmMat(mat3);
            luaAdd(mat3, "__mul", [](const glm::mat3& mat1, const glm::mat3& mat2)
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
luaAdd(mat4, "ortho", luaResolve<glm::mat4(float, float, float, float, float, float)>(&Math::ortho), luaResolve<glm::mat4(const glm::vec2&, const glm::vec2&, float, float)>(&Math::ortho));
luaAdd(mat4, "perspective", luaResolve<glm::mat4(float, float, float, float)>(&Math::perspective), luaResolve<glm::mat4(float, float, float)>(&Math::perspective));
luaAdd(mat4, "frustum", luaResolve<glm::mat4(float, float, float, float, float, float)>(&Math::frustum), luaResolve<glm::mat4(const glm::vec2&, const glm::vec2&, float, float)>(&Math::frustum));
luaAdd(mat4, "look_at", luaResolve<glm::mat4(const glm::vec3&, const glm::vec3&, const glm::vec3&)>(&glm::lookAt));
luaAdd(mat4, "rotate", luaResolve<glm::mat4(const glm::quat&)>(&glm::mat4_cast), [](const glm::mat4& mat, const glm::quat& quat)
            {
                return mat * glm::mat4_cast(quat);
            });
luaAdd(mat4, "scale", luaResolve<glm::mat4(const glm::vec3&)>(&glm::scale), luaResolve<glm::mat4(const glm::mat4&, const glm::vec3&)>(&glm::scale));
luaAdd(mat4, "translate", luaResolve<glm::mat4(const glm::vec3&)>(&glm::translate), luaResolve<glm::mat4(const glm::mat4&, const glm::vec3&)>(&glm::translate));
luaAdd(mat4, "transform", &Math::transform);
luaAdd(mat4, "decompose", [](const glm::mat4& mat)
            {
                glm::vec3 pos;
                glm::quat rot;
                glm::vec3 scale;
                Math::decompose(mat, pos, rot, scale);
                return std::make_tuple(pos, rot, scale);
            });
luaAdd(mat4, "translate_rotate_scale", &Math::transform);
            configLuaGlmMat(mat4);
            luaAdd(mat4, "__mul", [](const glm::mat4& mat1, const glm::mat4& mat2)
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