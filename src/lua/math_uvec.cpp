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
    template <glm::length_t L, glm::qualifier Q = glm::defaultp>
    static void configLuaGlmUintVec(LuaClass<glm::vec<L, glm::uint, Q>>& cls) noexcept
    {
        LuaGlm::configVec(cls);
    }

    template <glm::length_t L, glm::qualifier Q = glm::defaultp>
    static void configLuaGlmIntVec(LuaClass<glm::vec<L, int, Q>>& cls) noexcept
    {
        LuaGlm::configVec(cls);
    }

    void LuaMath::bindGlmUvec(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto uvec4 = luabridge::getGlobalNamespace(L).beginClass<glm::uvec4>("Uvec4", luaClassOptions);
            uvec4.addConstructor(luaFactory<glm::uvec4>([](glm::uint v)
            {
                return glm::uvec4(v);
            }),
                                 luaFactory<glm::uvec4>([](glm::uint x, glm::uint y, glm::uint z, glm::uint w)
            {
                return glm::uvec4(x, y, z, w);
            }),
                                 luaFactory<glm::uvec4>([](const glm::ivec2& v, glm::uint z, glm::uint w)
            {
                return glm::uvec4(v, z, w);
            }),
                                 luaFactory<glm::uvec4>([](const glm::ivec3& v, glm::uint w)
            {
                return glm::uvec4(v, w);
            }),
                                 luaFactory<glm::uvec4>([](const glm::ivec4& v)
            {
                return glm::uvec4(v);
            }),
                                 luaFactory<glm::uvec4>([](const glm::uvec2& v, glm::uint z, glm::uint w)
            {
                return glm::uvec4(v, z, w);
            }),
                                 luaFactory<glm::uvec4>([](const glm::uvec3& v, glm::uint w)
            {
                return glm::uvec4(v, w);
            }),
                                 luaFactory<glm::uvec4>([](const glm::vec2& v, glm::uint z, glm::uint w)
            {
                return glm::uvec4(v, z, w);
            }),
                                 luaFactory<glm::uvec4>([](const glm::vec3& v, glm::uint w)
            {
                return glm::uvec4(v, w);
            }),
                                 luaFactory<glm::uvec4>([](const glm::vec4& v)
            {
                return glm::uvec4(v);
            }),
                                 luaFactory<glm::uvec4>([](const LuaTableArg<glm::uvec4>& tab)
            {
                return tab.value;
            }));
            luaAdd(uvec4, "x", &glm::uvec4::x);
            luaAdd(uvec4, "y", &glm::uvec4::y);
            luaAdd(uvec4, "z", &glm::uvec4::z);
            luaAdd(uvec4, "w", &glm::uvec4::w);
            configLuaGlmUintVec(uvec4);

            auto uvec3 = luabridge::getGlobalNamespace(L).beginClass<glm::uvec3>("Uvec3", luaClassOptions);
            uvec3.addConstructor(luaFactory<glm::uvec3>([](glm::uint v)
            {
                return glm::uvec3(v);
            }),
                                 luaFactory<glm::uvec3>([](glm::uint x, glm::uint y, glm::uint z)
            {
                return glm::uvec3(x, y, z);
            }),
                                 luaFactory<glm::uvec3>([](const glm::ivec2& v, glm::uint z)
            {
                return glm::uvec3(v, z);
            }),
                                 luaFactory<glm::uvec3>([](const glm::ivec4& v)
            {
                return glm::uvec3(v);
            }),
                                 luaFactory<glm::uvec3>([](const glm::uvec2& v, glm::uint z)
            {
                return glm::uvec3(v, z);
            }),
                                 luaFactory<glm::uvec3>([](const glm::uvec3& v)
            {
                return glm::uvec3(v);
            }),
                                 luaFactory<glm::uvec3>([](const glm::uvec4& v)
            {
                return glm::uvec3(v);
            }),
                                 luaFactory<glm::uvec3>([](const glm::vec2& v, glm::uint z)
            {
                return glm::uvec3(v, z);
            }),
                                 luaFactory<glm::uvec3>([](const glm::vec3& v)
            {
                return glm::uvec3(v);
            }),
                                 luaFactory<glm::uvec3>([](const glm::vec4& v)
            {
                return glm::uvec3(v);
            }),
                                 luaFactory<glm::uvec3>([](const LuaTableArg<glm::uvec3>& tab)
            {
                return tab.value;
            }));
            luaAdd(uvec3, "x", &glm::uvec3::x);
            luaAdd(uvec3, "y", &glm::uvec3::y);
            luaAdd(uvec3, "z", &glm::uvec3::z);
            configLuaGlmUintVec(uvec3);

            auto uvec2 = luabridge::getGlobalNamespace(L).beginClass<glm::uvec2>("Uvec2", luaClassOptions);
            uvec2.addConstructor(luaFactory<glm::uvec2>([](glm::uint v)
            {
                return glm::uvec2(v);
            }),
                                 luaFactory<glm::uvec2>([](glm::uint x, glm::uint y)
            {
                return glm::uvec2(x, y);
            }),
                                 luaFactory<glm::uvec2>([](const glm::ivec3& v)
            {
                return glm::uvec2(v);
            }),
                                 luaFactory<glm::uvec2>([](const glm::ivec4& v)
            {
                return glm::uvec2(v);
            }),
                                 luaFactory<glm::uvec2>([](const glm::uvec2& v)
            {
                return glm::uvec2(v);
            }),
                                 luaFactory<glm::uvec2>([](const glm::uvec3& v)
            {
                return glm::uvec2(v);
            }),
                                 luaFactory<glm::uvec2>([](const glm::uvec4& v)
            {
                return glm::uvec2(v);
            }),
                                 luaFactory<glm::uvec2>([](const glm::vec2& v)
            {
                return glm::uvec2(v);
            }),
                                 luaFactory<glm::uvec2>([](const glm::vec3& v)
            {
                return glm::uvec2(v);
            }),
                                 luaFactory<glm::uvec2>([](const glm::vec4& v)
            {
                return glm::uvec2(v);
            }),
                                 luaFactory<glm::uvec2>([](const LuaTableArg<glm::uvec2>& tab)
            {
                return tab.value;
            }));
            luaAdd(uvec2, "x", &glm::uvec2::x);
            luaAdd(uvec2, "y", &glm::uvec2::y);
            configLuaGlmUintVec(uvec2);
        });
    }

    void LuaMath::bindGlmIvec(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto ivec4 = luabridge::getGlobalNamespace(L).beginClass<glm::ivec4>("Ivec4", luaClassOptions);
            ivec4.addConstructor(luaFactory<glm::ivec4>([](int v)
            {
                return glm::ivec4(v);
            }),
                                 luaFactory<glm::ivec4>([](int x, int y, int z, int w)
            {
                return glm::ivec4(x, y, z, w);
            }),
                                 luaFactory<glm::ivec4>([](const glm::ivec2& v, int z, int w)
            {
                return glm::ivec4(v, z, w);
            }),
                                 luaFactory<glm::ivec4>([](const glm::ivec3& v, int w)
            {
                return glm::ivec4(v, w);
            }),
                                 luaFactory<glm::ivec4>([](const glm::uvec2& v, int z, int w)
            {
                return glm::ivec4(v, z, w);
            }),
                                 luaFactory<glm::ivec4>([](const glm::uvec3& v, int w)
            {
                return glm::ivec4(v, w);
            }),
                                 luaFactory<glm::ivec4>([](const glm::uvec4& v)
            {
                return glm::ivec4(v);
            }),
                                 luaFactory<glm::ivec4>([](const glm::vec2& v, int z, int w)
            {
                return glm::ivec4(v, z, w);
            }),
                                 luaFactory<glm::ivec4>([](const glm::vec3& v, int w)
            {
                return glm::ivec4(v, w);
            }),
                                 luaFactory<glm::ivec4>([](const glm::vec4& v)
            {
                return glm::ivec4(v);
            }),
                                 luaFactory<glm::ivec4>([](const LuaTableArg<glm::ivec4>& tab)
            {
                return tab.value;
            }));
            luaAdd(ivec4, "x", &glm::ivec4::x);
            luaAdd(ivec4, "y", &glm::ivec4::y);
            luaAdd(ivec4, "z", &glm::ivec4::z);
            luaAdd(ivec4, "w", &glm::ivec4::w);
            configLuaGlmIntVec(ivec4);

            auto ivec3 = luabridge::getGlobalNamespace(L).beginClass<glm::ivec3>("Ivec3", luaClassOptions);
            ivec3.addConstructor(luaFactory<glm::ivec3>([](int v)
            {
                return glm::ivec3(v);
            }),
                                 luaFactory<glm::ivec3>([](int x, int y, int z)
            {
                return glm::ivec3(x, y, z);
            }),
                                 luaFactory<glm::ivec3>([](const glm::ivec2& v, int z)
            {
                return glm::ivec3(v, z);
            }),
                                 luaFactory<glm::ivec3>([](const glm::ivec4& v)
            {
                return glm::ivec3(v);
            }),
                                 luaFactory<glm::ivec3>([](const glm::uvec2& v, int z)
            {
                return glm::ivec3(v, z);
            }),
                                 luaFactory<glm::ivec3>([](const glm::uvec3& v)
            {
                return glm::ivec3(v);
            }),
                                 luaFactory<glm::ivec3>([](const glm::uvec4& v)
            {
                return glm::ivec3(v);
            }),
                                 luaFactory<glm::ivec3>([](const glm::vec2& v, int z)
            {
                return glm::ivec3(v, z);
            }),
                                 luaFactory<glm::ivec3>([](const glm::vec3& v)
            {
                return glm::ivec3(v);
            }),
                                 luaFactory<glm::ivec3>([](const glm::vec4& v)
            {
                return glm::ivec3(v);
            }),
                                 luaFactory<glm::ivec3>([](const LuaTableArg<glm::ivec3>& tab)
            {
                return tab.value;
            }));
            luaAdd(ivec3, "x", &glm::ivec3::x);
            luaAdd(ivec3, "y", &glm::ivec3::y);
            luaAdd(ivec3, "z", &glm::ivec3::z);
            configLuaGlmIntVec(ivec3);

            auto ivec2 = luabridge::getGlobalNamespace(L).beginClass<glm::ivec2>("Ivec2", luaClassOptions);
            ivec2.addConstructor(luaFactory<glm::ivec2>([](int v)
            {
                return glm::ivec2(v);
            }),
                                 luaFactory<glm::ivec2>([](int x, int y)
            {
                return glm::ivec2(x, y);
            }),
                                 luaFactory<glm::ivec2>([](const glm::ivec3& v)
            {
                return glm::ivec2(v);
            }),
                                 luaFactory<glm::ivec2>([](const glm::ivec4& v)
            {
                return glm::ivec2(v);
            }),
                                 luaFactory<glm::ivec2>([](const glm::uvec2& v)
            {
                return glm::ivec2(v);
            }),
                                 luaFactory<glm::ivec2>([](const glm::uvec3& v)
            {
                return glm::ivec2(v);
            }),
                                 luaFactory<glm::ivec2>([](const glm::uvec4& v)
            {
                return glm::ivec2(v);
            }),
                                 luaFactory<glm::ivec2>([](const glm::vec2& v)
            {
                return glm::ivec2(v);
            }),
                                 luaFactory<glm::ivec2>([](const glm::vec3& v)
            {
                return glm::ivec2(v);
            }),
                                 luaFactory<glm::ivec2>([](const glm::vec4& v)
            {
                return glm::ivec2(v);
            }),
                                 luaFactory<glm::ivec2>([](const LuaTableArg<glm::ivec2>& tab)
            {
                return tab.value;
            }));
            luaAdd(ivec2, "x", &glm::ivec2::x);
            luaAdd(ivec2, "y", &glm::ivec2::y);
            configLuaGlmIntVec(ivec2);
        });
    }
} // namespace darmok