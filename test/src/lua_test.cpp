#include "lua/lua.hpp"
#include <darmok/lua.hpp>
#include "lua/math.hpp"
#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <string>

namespace darmok::tests
{
    namespace
    {
        struct LuaTestState final
        {
            LuaStatePtr state{luaL_newstate()};

            LuaTestState()
            {
                luaL_openlibs(state.get());
                luabridge::enableExceptions(state.get());
                LuaMath::bind(state.get());
            }

            bool run(const std::string& script, std::string& error)
            {
                if(luaL_dostring(state.get(), script.c_str()) != 0)
                {
                    error = lua_tostring(state.get(), -1);
                    return false;
                }
                return true;
            }
        };
    } // namespace

#define REQUIRE_LUA(script)                                  \
        do                                                       \
        {                                                        \
            LuaTestState lua;                                    \
            std::string error;                                   \
            INFO(error);                                         \
            REQUIRE(lua.run(script, error));                     \
        } while(false)

    TEST_CASE("lua vectors", "[lua]")
    {
        REQUIRE_LUA(R"(
        local v = Vec3(1, 2, 3)
        assert(v.x == 1 and v.z == 3)
        assert((v + Vec3(1, 0, 0)).x == 2)
        assert((v * 2).z == 6)
        assert((-v).x == -1)
        assert(v == Vec3(1, 2, 3))
        assert(Vec3.zero.x == 0 and Vec3.up.y == 1)
        assert(Vec3(1, 2, 3):length() == Vec3.length(v))
        assert(Vec3.cross(Vec3(1, 0, 0), Vec3(0, 1, 0)).z == 1)
        assert(Vec4(v, 1).w == 1)
        assert(Uvec2(1, 2).y == 2)
        assert(Ivec3(1, 2, 3).z == 3)
    )");
    }

    TEST_CASE("lua tables convert to vectors", "[lua]")
    {
        REQUIRE_LUA(R"(
        assert(Vec3({ 1, 2, 3 }).y == 2)
        assert(Vec3.cross({ 1, 0, 0 }, { 0, 1, 0 }).z == 1)
        assert((Vec3(1, 1, 1) + { 1, 2, 3 }).z == 4)
    )");
    }

    TEST_CASE("lua quaternions and matrices", "[lua]")
    {
        REQUIRE_LUA(R"(
        local q = Quat.angle_axis(1.0, Vec3(0, 1, 0))
        local r = q * Vec3(1, 0, 0)
        assert(math.abs(r.x - math.cos(1.0)) < 1e-5)
        local m = Mat4(1)
        assert(m == Mat4(1))
        local t = Mat4.translate(Vec3(1, 2, 3))
        assert(t == Mat4.translate(Mat4(1), Vec3(1, 2, 3)))
        assert(t:det() == 1)
        assert(Mat4.scale(Vec3(2, 2, 2))[0].x == 2)
        m[1] = Vec4(5, 6, 7, 8)
        assert(m[1].y == 6)
        assert((t * Vec4(0, 0, 0, 1)).x == 1)
    )");
    }

    TEST_CASE("lua math functions", "[lua]")
    {
        REQUIRE_LUA(R"(
        assert(Math.clamp(5, 0, 3) == 3)
        assert(Math.clamp(0.5, 0, 1) == 0.5)
        assert(Math.pi > 3.14)
    )");
#ifndef DARMOK_LUAU
        // luau numbers are always doubles, it has no integer subtype
        REQUIRE_LUA(R"(
        assert(math.type(Math.clamp(5, 0, 3)) == "integer")
    )");
#endif
    }

    TEST_CASE("lua colors", "[lua]")
    {
        REQUIRE_LUA(R"(
        assert(Color(1, 2, 3, 4).g == 2)
        assert(Color.red.r == 255)
    )");
    }

    TEST_CASE("lua errors on wrong arguments", "[lua]")
    {
        REQUIRE_LUA(R"(
        local ok, err = pcall(function() return Vec3("x") end)
        assert(not ok)
        assert(type(err) == "string")
    )");
    }

    TEST_CASE("lua chunk environment", "[lua]")
    {
        LuaTestState lua;
        auto* L = lua.state.get();
        auto const top = lua_gettop(L);

        // environment table with a value only visible through it, falling back to globals
        lua_newtable(L);
        lua_newtable(L);
        lua_pushglobaltable(L);
        lua_setfield(L, -2, "__index");
        lua_setmetatable(L, -2);
        lua_pushinteger(L, 42);
        lua_setfield(L, -2, "secret");

        std::string const code = "return secret + (Math.pi > 3 and 1 or 0)";
        REQUIRE(luaL_loadbuffer(L, code.data(), code.size(), "env") == LUA_OK);
        lua_pushvalue(L, -2);
        luaSetChunkEnv(L);
        REQUIRE(lua_pcall(L, 0, 1, 0) == LUA_OK);
        CHECK(lua_tointeger(L, -1) == 43);
        lua_settop(L, top);

        lua_getglobal(L, "secret");
        CHECK(lua_isnil(L, -1));
        lua_settop(L, top);
    }
} // namespace darmok::tests
