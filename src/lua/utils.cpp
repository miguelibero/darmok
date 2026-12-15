#include "lua/utils.hpp"
#include <bx/debug.h>
#include <bx/string.h>
#include <cstdint>
#include <darmok/app.hpp>
#include <darmok/expected.hpp>
#include <darmok/stream.hpp>
#include <darmok/utils.hpp>
#include <entt/core/fwd.hpp>
#include <functional>
#include <iostream>
#include <optional>
#include <sstream>
#include <string_view>
#include <utility>

namespace darmok
{
    namespace LuaUtils
    {
        App& getApp(lua_State* L)
        {
            auto const luaApp = luabridge::getGlobal(L, "app");
            auto app = luaApp.cast<App*>();
            if(!app || !*app)
            {
                throw LuaError{"missing app global"};
            }
            return **app;
        }

        bool isArray(const LuaRef& table) noexcept
        {
            if(!table.isTable())
            {
                return false;
            }
            for(auto const& [key, value] : luabridge::pairs(table))
            {
                return key.isNumber() && key.unsafe_cast<int>() == 1;
            }
            return true;
        }

        void logError(std::string_view desc, const std::exception& err) noexcept
        {
            std::stringstream ss;
            ss << "recovered lua error " << desc << ":" << '\n';
            ss << err.what() << '\n';

            StreamUtils::log(ss.str(), true);
        }

        LuaRef createErrorHandler(lua_State* L) noexcept
        {
            if(luaL_loadstring(L, "return function(err) return debug.traceback(err, 2) end") != LUA_OK || lua_pcall(L, 0, 1, 0) != LUA_OK)
            {
                lua_pop(L, 1);
                return LuaRef{L};
            }
            return LuaRef::fromStack(L);
        }

        static entt::id_type ptrTypeId(const void* ptr) noexcept
        {
            auto addr = reinterpret_cast<std::uintptr_t>(ptr);
            auto const hash = std::hash<std::uintptr_t>{}(addr);
            return static_cast<entt::id_type>(hash);
        }

        std::optional<entt::id_type> getTypeId(const LuaRef& type) noexcept
        {
            if(type.isNumber())
            {
                return type.unsafe_cast<entt::id_type>();
            }
            if(type.isTable())
            {
                LuaRef table = type;
                LuaRef const cls = table["class"];
                if(cls.isTable())
                {
                    table = cls;
                }
                LuaRef const entry = table["type_id"];
                if(entry.isNumber())
                {
                    return entry.unsafe_cast<entt::id_type>();
                }
                auto* L = table.state();
                if(entry.isTable() || entry.isFunction() || entry.isUserdata())
                {
                    entry.push();
                    auto const ptr = lua_topointer(L, -1);
                    lua_pop(L, 1);
                    return ptrTypeId(ptr);
                }
                table.push();
                auto const ptr = lua_topointer(L, -1);
                lua_pop(L, 1);
                return ptrTypeId(ptr);
            }
            return std::nullopt;
        }

        LuaRef mainRef(const LuaRef& ref) noexcept
        {
            auto* L = ref.state();
#if defined(DARMOK_LUAU)
            auto* main = lua_mainthread(L);
#elif defined(DARMOK_LUAJIT)
            lua_getfield(L, LUA_REGISTRYINDEX, "darmok_main_thread");
            auto* main = lua_tothread(L, -1);
            lua_pop(L, 1);
#else
            lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_MAINTHREAD);
            auto* main = lua_tothread(L, -1);
            lua_pop(L, 1);
#endif
            if(main == nullptr || main == L)
            {
                return ref;
            }
            ref.push(L);
            lua_xmove(L, main, 1);
            return LuaRef::fromStack(main);
        }

        int deny(lua_State* L) noexcept
        {
            luaL_error(L, "operation not allowed");
            return 0;
        }

        std::string prefixError(std::string_view error, std::string_view prefix) noexcept
        {
            if(prefix.empty())
            {
                return std::string{error};
            }
            return std::string{prefix} + ": " + std::string{error};
        }

        std::string errorMessage(const std::error_code& ec) noexcept
        {
            return ec.message();
        }

        template <>
        void unwrapExpected(expected<void, std::string> v, std::string_view prefix)
        {
            if(v)
            {
                return;
            }
            if(prefix.empty())
            {
                throw LuaError{std::move(v).error()};
            }
            throw LuaError{std::string{prefix} + v.error()};
        }

        template <>
        expected<void, std::string> wrapObject(const LuaRef& /*v*/, std::string_view /*prefix*/)
        {
            return {};
        }

        template <>
        expected<LuaRef, std::string> wrapObject(const LuaRef& v, std::string_view /*prefix*/)
        {
            return expected<LuaRef, std::string>{std::in_place, v};
        }
    } // namespace LuaUtils

    LuaTableDelegateDefinition::LuaTableDelegateDefinition(std::string key, std::string desc) noexcept
        : _key{std::move(key)}, _desc{std::move(desc)}
    {
    }

    LuaDelegate::LuaDelegate(const LuaRef& obj, std::string tableKey, std::string desc) noexcept
        : _obj{obj}, _tableKey{tableKey.empty() ? "__call" : std::move(tableKey)}, _desc{std::move(desc)}
    {
    }

    LuaDelegate::operator bool() const noexcept
    {
        return _obj.isFunction() || _obj.isTable();
    }

    bool LuaDelegate::operator==(const LuaRef& obj) const noexcept
    {
        return _obj.rawequal(obj);
    }

    bool LuaDelegate::operator!=(const LuaRef& obj) const noexcept
    {
        return !operator==(obj);
    }

    bool LuaDelegate::operator==(const LuaDelegate& dlg) const noexcept
    {
        return _obj.rawequal(dlg._obj) && _tableKey == dlg._tableKey;
    }

    bool LuaDelegate::operator!=(const LuaDelegate& dlg) const noexcept
    {
        return !operator==(dlg);
    }
} // namespace darmok
