#pragma once

#include "lua/lua.hpp"
#include <darmok/expected.hpp>
#include <darmok/string.hpp>
#include <darmok/utils.hpp>

#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <entt/entt.hpp>
#include <magic_enum/magic_enum.hpp>

namespace darmok
{
    class App;

    namespace LuaUtils
    {
        App& getApp(lua_State* L);
        bool isArray(const LuaRef& table) noexcept;
        void logError(std::string_view desc, const std::exception& err) noexcept;
        // creates a function that appends a traceback to the error message, to be used with callWithHandler
        LuaRef createErrorHandler(lua_State* L) noexcept;
        std::optional<entt::id_type> getTypeId(const LuaRef& type) noexcept;
        int deny(lua_State* L) noexcept;
        // returns a reference that belongs to the main lua thread, references created inside
        // lua coroutines are bound to the coroutine thread, which can be collected before the reference is released
        LuaRef mainRef(const LuaRef& ref) noexcept;
        std::string prefixError(std::string_view error, std::string_view prefix) noexcept;
        std::string errorMessage(const std::error_code& ec) noexcept;

        template <typename T>
        T unwrapExpected(expected<T, std::string> v, std::string_view prefix = {})
        {
            if(v)
            {
                return std::move(*v);
            }
            throw LuaError{prefixError(v.error(), prefix)};
        }

        template <>
        void unwrapExpected(expected<void, std::string> v, std::string_view prefix);

        template <typename T = LuaRef>
        expected<T, std::string> wrapObject(const LuaRef& v, std::string_view prefix = {})
        {
            auto result = v.cast<T>();
            if(!result)
            {
                return unexpected{prefixError("unexpected type", prefix)};
            }
            return std::move(*result);
        }

        template <>
        expected<void, std::string> wrapObject(const LuaRef& v, std::string_view prefix);

        template <>
        expected<LuaRef, std::string> wrapObject(const LuaRef& v, std::string_view prefix);

        // calls the function catching the lua errors, the result is the first returned value
        template <typename T = LuaRef, typename... Args>
        expected<T, std::string> callFunction(const LuaRef& func, std::string_view prefix, Args&&... args)
        {
            return catchExceptions([&] -> expected<T, std::string>
            {
                // not luabridge::callWithHandler, since it fails when the function returns no values
                auto* L = func.state();
                const int top = lua_gettop(L);
                func.push();
                const auto [pushed, pushedCount] = luabridge::detail::push_arguments(L, std::forward_as_tuple(args...));
                if(!pushed)
                {
                    lua_settop(L, top);
                    return unexpected{prefixError("could not push arguments", prefix)};
                }
                if(lua_pcall(L, sizeof...(Args), LUA_MULTRET, 0) != LUA_OK)
                {
                    auto msg = lua_isstring(L, -1) ? std::string{lua_tostring(L, -1)} : std::string{"unknown error"};
                    lua_settop(L, top);
                    return unexpected{prefixError(msg, prefix)};
                }
                auto result = lua_gettop(L) > top ? LuaRef::fromStack(L, top + 1) : LuaRef{L};
                lua_settop(L, top);
                return wrapObject<T>(result, prefix);
            });
        }

        template <typename T = bool>
        T checkResult(const expected<LuaRef, std::string>& v, const T& def = {})
        {
            if(!v)
            {
                throw LuaError{v.error()};
            }
            auto result = v->template cast<T>();
            if(result)
            {
                return *result;
            }
            return def;
        }

        template <typename T>
        void newEnum(lua_State* L, std::string_view name = {}, bool stringValues = false, std::string_view replaceKeyPart = {})
        {
            if(name.empty())
            {
                name = magic_enum::enum_type_name<T>();
            }
            auto metatable = luabridge::newTable(L);
            auto const prefix = std::string{name} + ".";
            for(auto& [val, valueName] : StringUtils::getEnumValues<T>())
            {
                auto key = valueName;
                StringUtils::replace(key, replaceKeyPart, {});
                if(stringValues)
                {
                    metatable[key] = prefix + key;
                }
                else
                {
                    metatable[key] = val;
                }
            }
            auto table = luabridge::newTable(L);
            metatable["__newindex"] = static_cast<lua_CFunction>(&deny);
            metatable["__index"] = metatable;
            table.push();
            metatable.push();
            lua_setmetatable(L, -2);
            lua_pop(L, 1);
            luabridge::setGlobal(L, table, std::string{name}.c_str());
        }
    }; // namespace LuaUtils

    class LuaTableDelegateDefinition final
    {
      public:
        LuaTableDelegateDefinition(std::string key, std::string desc = {}) noexcept;

        template <typename... Args>
        LuaRef operator()(const LuaRef& table, Args&&... args) const
        {
            auto result = tryGet<LuaRef>(table, std::forward<Args>(args)...);
            return LuaUtils::unwrapExpected(std::move(result));
        }

        [[nodiscard]] bool valid(const LuaRef& table) const noexcept
        {
            return table[_key].isFunction();
        }

        template <typename... Args>
        [[nodiscard]] expected<void, std::string> tryRun(const LuaRef& table, Args&&... args) const noexcept
        {
            if(!valid(table))
            {
                return {};
            }
            return tryGet<void>(table, std::forward<Args>(args)...);
        }

        template <typename T, typename... Args>
        [[nodiscard]] expected<T, std::string> tryGet(const LuaRef& table, Args&&... args) const noexcept
        {
            return catchExceptions([&] -> expected<T, std::string>
            {
                LuaRef const elm = table[_key];
                if(!elm.isFunction())
                {
                    return LuaUtils::wrapObject<T>(elm, _desc);
                }
                return LuaUtils::callFunction<T>(elm, _desc, table, std::forward<Args>(args)...);
            });
        }

        template <typename T, typename... Args>
        void operator()(const std::vector<T>& tables, Args&&... args) const
        {
            for(auto& table : tables)
            {
                operator()(table, std::forward<Args>(args)...);
            }
        }

      private:
        std::string _key;
        std::string _desc;
    };

    class LuaDelegate final
    {
      public:
        LuaDelegate(const LuaRef& obj, std::string tableKey, std::string desc = {}) noexcept;
        operator bool() const noexcept;

        bool operator==(const LuaRef& obj) const noexcept;
        bool operator!=(const LuaRef& obj) const noexcept;
        bool operator==(const LuaDelegate& dlg) const noexcept;
        bool operator!=(const LuaDelegate& dlg) const noexcept;

        template <typename... Args>
        LuaRef operator()(Args&&... args) const
        {
            auto result = tryGet<LuaRef>(std::forward<Args>(args)...);
            return LuaUtils::unwrapExpected(std::move(result));
        }

        [[nodiscard]] bool valid() const noexcept
        {
            if(_obj.isFunction())
            {
                return true;
            }
            return _obj.isTable() && _obj[_tableKey].isFunction();
        }

        template <typename... Args>
        [[nodiscard]] expected<void, std::string> tryRun(Args&&... args) const noexcept
        {
            if(!valid())
            {
                return {};
            }
            return tryGet<void>(std::forward<Args>(args)...);
        }

        template <typename T, typename... Args>
        [[nodiscard]] expected<T, std::string> tryGet(Args&&... args) const noexcept
        {
            return catchExceptions([&] -> expected<T, std::string>
            {
                if(_obj.isFunction())
                {
                    return LuaUtils::callFunction<T>(_obj, _desc, std::forward<Args>(args)...);
                }
                if(_obj.isTable())
                {
                    LuaRef const func = _obj[_tableKey];
                    if(func.isFunction())
                    {
                        return LuaUtils::callFunction<T>(func, _desc, _obj, std::forward<Args>(args)...);
                    }
                    return unexpected<std::string>{"function not found in table"};
                }

                return LuaUtils::wrapObject<T>(_obj, _desc);
            });
        }

      private:
        LuaObject _obj;
        std::string _tableKey;
        std::string _desc;
    };

    template <typename T>
    struct LuaTableInit;

    template <typename T>
    bool luaCheckTableAlternatives(lua_State* L, int index) noexcept
    {
        if constexpr(requires { typename LuaTableInit<T>::alternatives; })
        {
            return []<typename... A>(std::tuple<A...>*, lua_State* L, int index)
            {
                return (luabridge::Stack<A>::isInstance(L, index) || ...);
            }(static_cast<typename LuaTableInit<T>::alternatives*>(nullptr), L, index);
        }
        else
        {
            return false;
        }
    }

    template <typename T>
    std::optional<T> luaGetTableAlternatives(lua_State* L, int index)
    {
        std::optional<T> result;
        if constexpr(requires { typename LuaTableInit<T>::alternatives; })
        {
            []<typename... A>(std::tuple<A...>*, std::optional<T>& result, lua_State* L, int index)
            {
                auto tryGet = [&]<typename V>(std::type_identity<V>)
                {
                    if(!result && luabridge::Stack<V>::isInstance(L, index))
                    {
                        auto val = luabridge::Stack<V>::get(L, index);
                        if(val)
                        {
                            result = T(*val);
                        }
                    }
                };
                (tryGet(std::type_identity<A>{}), ...);
            }(static_cast<typename LuaTableInit<T>::alternatives*>(nullptr), result, L, index);
        }
        return result;
    }

    // argument that can be passed from lua as a userdata of the type or as a table that initializes it
    template <typename T, bool Broadcast = false>
    struct LuaTableArg final
    {
        T value;

        operator const T&() const noexcept
        {
            return value;
        }
    };

    template <typename T>
    using LuaTableBroadcastArg = LuaTableArg<T, true>;
} // namespace darmok

namespace luabridge
{
    template <typename T, bool Broadcast>
    struct Stack<darmok::LuaTableArg<T, Broadcast>>
    {
        using Arg = darmok::LuaTableArg<T, Broadcast>;

        [[nodiscard]] static Result push(lua_State* L, const Arg& arg)
        {
            return Stack<T>::push(L, arg.value);
        }

        [[nodiscard]] static TypeResult<Arg> get(lua_State* L, int index)
        {
            auto const type = lua_type(L, index);
            if(type == LUA_TTABLE && !Stack<T>::isInstance(L, index))
            {
                Arg arg{};
                darmok::LuaTableInit<T>::run(arg.value, LuaRef::fromStack(L, index));
                return arg;
            }
            if constexpr(Broadcast)
            {
                if(type == LUA_TNUMBER)
                {
                    auto val = Stack<typename T::value_type>::get(L, index);
                    if(!val)
                    {
                        return val.error();
                    }
                    return Arg{T(*val)};
                }
            }
            if(auto alt = darmok::luaGetTableAlternatives<T>(L, index))
            {
                return Arg{std::move(*alt)};
            }
            auto val = Stack<T>::get(L, index);
            if(!val)
            {
                return val.error();
            }
            return Arg{std::move(*val)};
        }

        [[nodiscard]] static bool isInstance(lua_State* L, int index)
        {
            if(Stack<T>::isInstance(L, index) || darmok::luaCheckTableAlternatives<T>(L, index))
            {
                return true;
            }
            auto const type = lua_type(L, index);
            return type == LUA_TTABLE || (Broadcast && type == LUA_TNUMBER);
        }
    };
} // namespace luabridge
