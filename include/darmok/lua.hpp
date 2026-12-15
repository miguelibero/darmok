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
#include <lua.h>
#include <lualib.h>
}
#endif

#include <cstdlib>
#include <memory>
#include <type_traits>

#ifdef DARMOK_LUAU
#ifndef LUA_OK
#define LUA_OK 0
#endif

// luau has no luaL_loadbuffer: compile the source to bytecode and load it
inline int luaL_loadbuffer(lua_State* L, const char* data, size_t size, const char* name)
{
    size_t bytecodeSize = 0;
    char* bytecode = luau_compile(data, size, nullptr, &bytecodeSize);
    int const result = luau_load(L, name, bytecode, bytecodeSize, 0);
    free(bytecode);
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

#ifdef DARMOK_LUAU
#include <fstream>
#include <iterator>
#include <string>

// luau has a different api to the one of PUC lua, these map the used subset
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
    std::string const name = std::string("@") + path;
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
    /// pops a table from the stack and sets it as the global environment
    /// of the loaded chunk that is now at the top of the stack
    inline void luaSetChunkEnv(lua_State* L) noexcept
    {
#ifdef DARMOK_LUAU
        // luau chunks have no _ENV upvalue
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
