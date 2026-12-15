#pragma once

#include <darmok/app.hpp>
#include <darmok/export.h>
#ifdef DARMOK_LUAU
// the vcpkg lua port installs its headers in the same include dir,
// so the luau ones have to be included with their folder
#include <luau/Luau/Common.h>
#include <luau/lua.h>
#include <luau/luacode.h>
#include <luau/lualib.h>
#else
extern "C"
{
#include <lauxlib.h>
#ifdef DARMOK_LUAJIT
#include <luajit.h>
#endif
#include <lua.h>
#include <lualib.h>
}
#endif

#include <cstdlib>
#include <memory>
#include <string_view>
#include <type_traits>

#ifdef DARMOK_LUAU
#ifndef LUA_OK
#define LUA_OK 0
#endif

namespace darmok
{
    DARMOK_EXPORT int luauDebugLevel() noexcept;
    DARMOK_EXPORT void luauDebugOnLoad(lua_State* L, std::string_view chunkName);
} // namespace darmok

inline int luaL_loadbuffer(lua_State* L, const char* data, size_t size, const char* name)
{
    lua_CompileOptions options{};
    options.debugLevel = darmok::luauDebugLevel();
    options.optimizationLevel = options.debugLevel > 1 ? 0 : 1;
    size_t bytecodeSize = 0;
    char* bytecode = luau_compile(data, size, &options, &bytecodeSize);
    int result = luau_load(L, name, bytecode, bytecodeSize, 0);
    free(bytecode);
    if(result == LUA_OK)
    {
        darmok::luauDebugOnLoad(L, name);
    }
    return result;
}

// older luabridge3 releases pass a destructor taking only the userdata pointer,
// current luau destructors also receive the lua_State
template <typename F>
    requires std::is_invocable_v<F, void*> && (!std::is_invocable_v<F, lua_State*, void*>)
inline void* lua_newuserdatadtor(lua_State* L, size_t size, F)
{
    return lua_newuserdatadtor(L, size, [](lua_State*, void* ptr)
    {
        F{}(ptr);
    });
}
#endif

#include <LuaBridge/LuaBridge.h>

#ifdef DARMOK_LUAJIT
// luajit has the lua 5.1 api
#define lua_pushglobaltable(L) lua_pushvalue(L, LUA_GLOBALSINDEX)
#define LUA_LOADED_TABLE "_LOADED"

inline const char* luaL_tolstring(lua_State* L, int idx, size_t* len)
{
    if(!luaL_callmeta(L, idx, "__tostring"))
    {
        switch(lua_type(L, idx))
        {
        case LUA_TNUMBER:
        case LUA_TSTRING:
            lua_pushvalue(L, idx);
            break;
        case LUA_TBOOLEAN:
            lua_pushstring(L, lua_toboolean(L, idx) ? "true" : "false");
            break;
        case LUA_TNIL:
            lua_pushliteral(L, "nil");
            break;
        default:
            lua_pushfstring(L, "%s: %p", luaL_typename(L, idx), lua_topointer(L, idx));
            break;
        }
    }
    return lua_tolstring(L, -1, len);
}

inline int luaL_getsubtable(lua_State* L, int idx, const char* name)
{
    if(idx < 0 && idx > LUA_REGISTRYINDEX)
    {
        idx = lua_gettop(L) + idx + 1;
    }
    lua_getfield(L, idx, name);
    if(lua_istable(L, -1))
    {
        return 1;
    }
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, idx, name);
    return 0;
}
#endif

#ifdef DARMOK_LUAU
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#undef lua_pushcfunction
#undef lua_pushcclosure
#define lua_pushcfunction(L, f) lua_pushcclosurek(L, f, #f, 0, nullptr)
#define lua_pushcclosure(L, f, n) lua_pushcclosurek(L, f, "closure", n, nullptr)
#define lua_pushglobaltable(L) lua_pushvalue(L, LUA_GLOBALSINDEX)
#define LUA_LOADED_TABLE "_LOADED"

inline int luaL_loadstring(lua_State* L, const char* str)
{
    return luaL_loadbuffer(L, str, std::char_traits<char>::length(str), str);
}

inline int luaL_loadfile(lua_State* L, const char* path)
{
    std::ifstream in(path, std::ios::binary);
    if(!in)
    {
        lua_pushfstring(L, "cannot open %s", path);
        return LUA_ERRSYNTAX;
    }
    std::string const content{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    // absolute to match the paths of the editor
    std::error_code ec;
    auto const absolute = std::filesystem::absolute(path, ec);
    std::string const name = std::string("@") + (ec ? std::string{path} : absolute.string());
    return luaL_loadbuffer(L, content.data(), content.size(), name.c_str());
}

#define luaL_dostring(L, s) (luaL_loadstring(L, s) || lua_pcall(L, 0, LUA_MULTRET, 0))
#define luaL_dofile(L, f) (luaL_loadfile(L, f) || lua_pcall(L, 0, LUA_MULTRET, 0))

inline int luaL_getsubtable(lua_State* L, int idx, const char* name)
{
    if(lua_getfield(L, idx, name) == LUA_TTABLE)
    {
        return 1;
    }
    lua_pop(L, 1);
    if(idx < 0 && idx > LUA_REGISTRYINDEX)
    {
        --idx;
    }
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, idx < 0 && idx > LUA_REGISTRYINDEX ? idx - 1 : idx, name);
    return 0;
}
#endif

namespace darmok
{
    inline void luaSetChunkEnv(lua_State* L) noexcept
    {
#if defined(DARMOK_LUAU) || defined(DARMOK_LUAJIT)
        // luau and luajit chunks have no _ENV upvalue
        lua_setfenv(L, -2);
#else
        lua_setupvalue(L, -2, 1);
#endif
    }

    struct LuaStateDeleter final
    {
        void operator()(lua_State* L) const noexcept
        {
            if(L != nullptr)
            {
                lua_close(L);
            }
        }
    };

    using LuaStatePtr = std::unique_ptr<lua_State, LuaStateDeleter>;

    class LuaAppDelegateImpl;

    class DARMOK_EXPORT LuaAppDelegate final : public IAppDelegate
    {
      public:
        LuaAppDelegate(App& app) noexcept;
        ~LuaAppDelegate() noexcept override;
        expected<int32_t, std::string> setup(const CmdArgs& args) noexcept override;
        expected<void, std::string> init() noexcept override;
        expected<void, std::string> earlyShutdown() noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        [[nodiscard]] expected<void, std::string> render() const noexcept override;

      protected:
      private:
        std::unique_ptr<LuaAppDelegateImpl> _impl;
    };
} // namespace darmok
