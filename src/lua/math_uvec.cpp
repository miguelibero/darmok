#include "lua/glm.hpp"
#include "lua/math.hpp"
#include <darmok/color.hpp>
#include <darmok/stream.hpp>
#include <glm/detail/qualifier.hpp>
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
#include <glm/glm.hpp>
#include <glm/gtx/norm.hpp>
#include <glm/gtx/rotate_normalized_axis.hpp>
#include <glm/gtx/rotate_vector.hpp>

namespace darmok
{
    template <typename V, IsLuaClass C>
    static void configLuaGlmUintVec(C& cls) noexcept
    {
        LuaGlm::configVec<V>(cls);
    }

    template <typename V, IsLuaClass C>
    static void configLuaGlmIntVec(C& cls) noexcept
    {
        LuaGlm::configVec<V>(cls);
    }

    void LuaMath::bindGlmUvec(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto uvec4 = luabridge::getGlobalNamespace(L).beginClass<glm::uvec4>("Uvec4", luaClassOptions);
            uvec4.addConstructor(luaConstructor<glm::uvec4, glm::uint>(),
                                 luaConstructor<glm::uvec4, glm::uint, glm::uint, glm::uint, glm::uint>(),
                                 luaConstructor<glm::uvec4, const glm::ivec2&, glm::uint, glm::uint>(),
                                 luaConstructor<glm::uvec4, const glm::ivec3&, glm::uint>(),
                                 luaConstructor<glm::uvec4, const glm::ivec4&>(),
                                 luaConstructor<glm::uvec4, const glm::uvec2&, glm::uint, glm::uint>(),
                                 luaConstructor<glm::uvec4, const glm::uvec3&, glm::uint>(),
                                 luaConstructor<glm::uvec4, const glm::vec2&, glm::uint, glm::uint>(),
                                 luaConstructor<glm::uvec4, const glm::vec3&, glm::uint>(),
                                 luaConstructor<glm::uvec4, const glm::vec4&>(),
                                 luaConstructor<glm::uvec4, const glm::uvec4&>());
            uvec4.addProperty("x", &glm::uvec4::x, &glm::uvec4::x);
            uvec4.addProperty("y", &glm::uvec4::y, &glm::uvec4::y);
            uvec4.addProperty("z", &glm::uvec4::z, &glm::uvec4::z);
            uvec4.addProperty("w", &glm::uvec4::w, &glm::uvec4::w);
            configLuaGlmUintVec<glm::uvec4>(uvec4);

            auto uvec3 = luabridge::getGlobalNamespace(L).beginClass<glm::uvec3>("Uvec3", luaClassOptions);
            uvec3.addConstructor(luaConstructor<glm::uvec3, glm::uint>(),
                                 luaConstructor<glm::uvec3, glm::uint, glm::uint, glm::uint>(),
                                 luaConstructor<glm::uvec3, const glm::ivec2&, glm::uint>(),
                                 luaConstructor<glm::uvec3, const glm::ivec4&>(),
                                 luaConstructor<glm::uvec3, const glm::uvec2&, glm::uint>(),
                                 luaConstructor<glm::uvec3, const glm::uvec3&>(),
                                 luaConstructor<glm::uvec3, const glm::uvec4&>(),
                                 luaConstructor<glm::uvec3, const glm::vec2&, glm::uint>(),
                                 luaConstructor<glm::uvec3, const glm::vec3&>(),
                                 luaConstructor<glm::uvec3, const glm::vec4&>(),
                                 luaConstructor<glm::uvec3, const glm::uvec3&>());
            uvec3.addProperty("x", &glm::uvec3::x, &glm::uvec3::x);
            uvec3.addProperty("y", &glm::uvec3::y, &glm::uvec3::y);
            uvec3.addProperty("z", &glm::uvec3::z, &glm::uvec3::z);
            configLuaGlmUintVec<glm::uvec3>(uvec3);

            auto uvec2 = luabridge::getGlobalNamespace(L).beginClass<glm::uvec2>("Uvec2", luaClassOptions);
            uvec2.addConstructor(luaConstructor<glm::uvec2, glm::uint>(),
                                 luaConstructor<glm::uvec2, glm::uint, glm::uint>(),
                                 luaConstructor<glm::uvec2, const glm::ivec3&>(),
                                 luaConstructor<glm::uvec2, const glm::ivec4&>(),
                                 luaConstructor<glm::uvec2, const glm::uvec2&>(),
                                 luaConstructor<glm::uvec2, const glm::uvec3&>(),
                                 luaConstructor<glm::uvec2, const glm::uvec4&>(),
                                 luaConstructor<glm::uvec2, const glm::vec2&>(),
                                 luaConstructor<glm::uvec2, const glm::vec3&>(),
                                 luaConstructor<glm::uvec2, const glm::vec4&>(),
                                 luaConstructor<glm::uvec2, const glm::uvec2&>());
            uvec2.addProperty("x", &glm::uvec2::x, &glm::uvec2::x);
            uvec2.addProperty("y", &glm::uvec2::y, &glm::uvec2::y);
            configLuaGlmUintVec<glm::uvec2>(uvec2);
        });
    }

    void LuaMath::bindGlmIvec(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto ivec4 = luabridge::getGlobalNamespace(L).beginClass<glm::ivec4>("Ivec4", luaClassOptions);
            ivec4.addConstructor(luaConstructor<glm::ivec4, int>(),
                                 luaConstructor<glm::ivec4, int, int, int, int>(),
                                 luaConstructor<glm::ivec4, const glm::ivec2&, int, int>(),
                                 luaConstructor<glm::ivec4, const glm::ivec3&, int>(),
                                 luaConstructor<glm::ivec4, const glm::uvec2&, int, int>(),
                                 luaConstructor<glm::ivec4, const glm::uvec3&, int>(),
                                 luaConstructor<glm::ivec4, const glm::uvec4&>(),
                                 luaConstructor<glm::ivec4, const glm::vec2&, int, int>(),
                                 luaConstructor<glm::ivec4, const glm::vec3&, int>(),
                                 luaConstructor<glm::ivec4, const glm::vec4&>(),
                                 luaConstructor<glm::ivec4, const glm::ivec4&>());
            ivec4.addProperty("x", &glm::ivec4::x, &glm::ivec4::x);
            ivec4.addProperty("y", &glm::ivec4::y, &glm::ivec4::y);
            ivec4.addProperty("z", &glm::ivec4::z, &glm::ivec4::z);
            ivec4.addProperty("w", &glm::ivec4::w, &glm::ivec4::w);
            configLuaGlmIntVec<glm::ivec4>(ivec4);

            auto ivec3 = luabridge::getGlobalNamespace(L).beginClass<glm::ivec3>("Ivec3", luaClassOptions);
            ivec3.addConstructor(luaConstructor<glm::ivec3, int>(),
                                 luaConstructor<glm::ivec3, int, int, int>(),
                                 luaConstructor<glm::ivec3, const glm::ivec2&, int>(),
                                 luaConstructor<glm::ivec3, const glm::ivec4&>(),
                                 luaConstructor<glm::ivec3, const glm::uvec2&, int>(),
                                 luaConstructor<glm::ivec3, const glm::uvec3&>(),
                                 luaConstructor<glm::ivec3, const glm::uvec4&>(),
                                 luaConstructor<glm::ivec3, const glm::vec2&, int>(),
                                 luaConstructor<glm::ivec3, const glm::vec3&>(),
                                 luaConstructor<glm::ivec3, const glm::vec4&>(),
                                 luaConstructor<glm::ivec3, const glm::ivec3&>());
            ivec3.addProperty("x", &glm::ivec3::x, &glm::ivec3::x);
            ivec3.addProperty("y", &glm::ivec3::y, &glm::ivec3::y);
            ivec3.addProperty("z", &glm::ivec3::z, &glm::ivec3::z);
            configLuaGlmIntVec<glm::ivec3>(ivec3);

            auto ivec2 = luabridge::getGlobalNamespace(L).beginClass<glm::ivec2>("Ivec2", luaClassOptions);
            ivec2.addConstructor(luaConstructor<glm::ivec2, int>(),
                                 luaConstructor<glm::ivec2, int, int>(),
                                 luaConstructor<glm::ivec2, const glm::ivec3&>(),
                                 luaConstructor<glm::ivec2, const glm::ivec4&>(),
                                 luaConstructor<glm::ivec2, const glm::uvec2&>(),
                                 luaConstructor<glm::ivec2, const glm::uvec3&>(),
                                 luaConstructor<glm::ivec2, const glm::uvec4&>(),
                                 luaConstructor<glm::ivec2, const glm::vec2&>(),
                                 luaConstructor<glm::ivec2, const glm::vec3&>(),
                                 luaConstructor<glm::ivec2, const glm::vec4&>(),
                                 luaConstructor<glm::ivec2, const glm::ivec2&>());
            ivec2.addProperty("x", &glm::ivec2::x, &glm::ivec2::x);
            ivec2.addProperty("y", &glm::ivec2::y, &glm::ivec2::y);
            configLuaGlmIntVec<glm::ivec2>(ivec2);
        });
    }
} // namespace darmok