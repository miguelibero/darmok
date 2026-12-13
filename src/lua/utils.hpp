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
        App& getApp(const sol::state_view& state);
        bool isArray(const sol::table& table) noexcept;
        void logError(std::string_view desc, const sol::error& err) noexcept;
        void setupErrorHandler(sol::state_view lua, sol::function& func) noexcept;
        std::optional<entt::id_type> getTypeId(const sol::object& type) noexcept;
        int deny(lua_State* L) noexcept;
        std::string prefixError(std::string_view error, std::string_view prefix) noexcept;

        template <typename T>
        T unwrapExpected(expected<T, std::string> v, std::string_view prefix = {})
        {
            if(v)
            {
                return std::move(*v);
            }
            throw sol::error{prefixError(v.error(), prefix)};
        }

        template <>
        void unwrapExpected(expected<void, std::string> v, std::string_view prefix);

        template <typename T = sol::object>
        expected<T, std::string> wrapObject(const sol::object& v, std::string_view prefix = {})
        {
            if(!v.is<T>())
            {
                return unexpected{prefixError("unexpected type", prefix)};
            }
            return v.as<T>();
        }

        template <>
        expected<void, std::string> wrapObject(const sol::object& v, std::string_view prefix);

        template <>
        expected<sol::object, std::string> wrapObject(const sol::object& v, std::string_view prefix);

        template <typename T = sol::object>
        expected<T, std::string> wrapResult(const sol::protected_function_result& v, std::string_view prefix = {})
        {
            if(!v.valid())
            {
                sol::error const err = v;
                return unexpected{prefixError(err.what(), prefix)};
            }
            return wrapObject<T>(v, prefix);
        }

        template <typename T = bool>
        T checkResult(const sol::protected_function_result& v, std::string_view prefix = {}, const T& def = {})
        {
            if(!v.valid())
            {
                sol::error const err = v;
                throw sol::error{prefixError(err.what(), prefix)};
            }
            sol::object const obj = v;
            if(obj.is<T>())
            {
                return obj.as<T>();
            }
            return def;
        }

        template <typename T>
        void newEnum(sol::state_view lua, std::string_view name = {}, bool stringValues = false, std::string_view replaceKeyPart = {})
        {
            if(name.empty())
            {
                name = magic_enum::enum_type_name<T>();
            }
            auto metatable = lua.create_table_with();
            auto const prefix = std::string{name} + ".";
            for(auto& [val, valueName] : StringUtils::getEnumValues<T>())
            {
                auto key = valueName;
                StringUtils::replace(key, replaceKeyPart, {});
                if(stringValues)
                {
                    metatable.set(key, prefix + key);
                }
                else
                {
                    metatable.set(key, val);
                }
            }
            auto table = lua.create_named_table(name);
            metatable[sol::meta_function::new_index] = deny;
            metatable[sol::meta_function::index] = metatable;
            table[sol::metatable_key] = metatable;
        }
    }; // namespace LuaUtils

    class LuaTableDelegateDefinition final
    {
      public:
        LuaTableDelegateDefinition(std::string key, std::string desc = {}) noexcept;

        template <typename... Args>
        sol::object operator()(const sol::table& table, Args&&... args) const
        {
            auto result = tryGet<sol::object>(table, std::forward<Args>(args)...);
            return LuaUtils::unwrapExpected(std::move(result));
        }

        [[nodiscard]] bool valid(const sol::table& table) const noexcept
        {
            auto const elm = table[_key];
            return elm.get_type() == sol::type::function;
        }

        template <typename... Args>
        [[nodiscard]] expected<void, std::string> tryRun(const sol::table& table, Args&&... args) const noexcept
        {
            if(!valid(table))
            {
                return {};
            }
            return tryGet<void>(table, std::forward<Args>(args)...);
        }

        template <typename T, typename... Args>
        [[nodiscard]] expected<T, std::string> tryGet(const sol::table& table, Args&&... args) const noexcept
        {
            return catchExceptions([&] -> expected<T, std::string>
            {
                auto const elm = table[_key];
                if(elm.get_type() != sol::type::function)
                {
                    return LuaUtils::wrapObject<T>(elm, _desc);
                }
                sol::protected_function const func = elm;
                auto const result = func(table, std::forward<Args>(args)...);
                return LuaUtils::wrapResult<T>(std::move(result), _desc);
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
        LuaDelegate(const sol::object& obj, std::string tableKey, std::string desc = {}) noexcept;
        operator bool() const noexcept;

        bool operator==(const sol::object& obj) const noexcept;
        bool operator!=(const sol::object& obj) const noexcept;
        bool operator==(const LuaDelegate& dlg) const noexcept;
        bool operator!=(const LuaDelegate& dlg) const noexcept;

        template <typename... Args>
        sol::object operator()(Args&&... args) const
        {
            auto result = tryGet<sol::object>(std::forward<Args>(args)...);
            return LuaUtils::unwrapExpected(std::move(result));
        }

        [[nodiscard]] bool valid() const noexcept
        {
            auto const type = _obj.get_type();
            if(type == sol::type::function)
            {
                return true;
            }
            if(type == sol::type::table)
            {
                auto table = _obj.as<sol::table>();
                if(sol::protected_function const func = table[_tableKey])
                {
                    return true;
                }
            }
            return false;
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
                auto const type = _obj.get_type();
                if(type == sol::type::function)
                {
                    auto const func = _obj.as<sol::protected_function>();
                    auto const result = func(std::forward<Args>(args)...);
                    return LuaUtils::wrapResult<T>(std::move(result), _desc);
                }
                if(type == sol::type::table)
                {
                    auto table = _obj.as<sol::table>();
                    if(sol::protected_function const func = table[_tableKey])
                    {
                        auto const result = func(table, std::forward<Args>(args)...);
                        return LuaUtils::wrapResult<T>(std::move(result), _desc);
                    }
                    return unexpected<std::string>{"function not found in table"};
                }

                return LuaUtils::wrapObject<T>(_obj, _desc);
            });
        }

      private:
        sol::main_object _obj;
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
                return (sol::stack::check<A>(L, index, sol::no_panic) || ...);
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
                    if(!result && sol::stack::check<V>(L, index, sol::no_panic))
                    {
                        result = T(sol::stack::get<V>(L, index));
                    }
                };
                (tryGet(std::type_identity<A>{}), ...);
            }(static_cast<typename LuaTableInit<T>::alternatives*>(nullptr), result, L, index);
        }
        return result;
    }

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

    template <typename T, bool Broadcast, typename Handler>
    bool sol_lua_check(sol::types<LuaTableArg<T, Broadcast>>, lua_State* L, int index, Handler&& handler, sol::stack::record& tracking)
    {
        tracking.use(1);
        if(sol::stack::check<T>(L, index, sol::no_panic) || luaCheckTableAlternatives<T>(L, index))
        {
            return true;
        }
        auto const type = sol::type_of(L, index);
        if(type == sol::type::table || (Broadcast && type == sol::type::number))
        {
            return true;
        }
        handler(L, index, sol::type::table, type, "expected a userdata of the matching type or a table");
        return false;
    }

    template <typename T, bool Broadcast>
    LuaTableArg<T, Broadcast> sol_lua_get(sol::types<LuaTableArg<T, Broadcast>>, lua_State* L, int index, sol::stack::record& tracking)
    {
        tracking.use(1);
        auto const type = sol::type_of(L, index);
        if(type == sol::type::table)
        {
            LuaTableArg<T, Broadcast> arg{};
            LuaTableInit<T>::run(arg.value, sol::stack::get<sol::table>(L, index));
            return arg;
        }
        if constexpr(Broadcast)
        {
            if(type == sol::type::number)
            {
                return {T(sol::stack::get<typename T::value_type>(L, index))};
            }
        }
        if(auto alt = luaGetTableAlternatives<T>(L, index))
        {
            return {std::move(*alt)};
        }
        return {sol::stack::get<T>(L, index)};
    }
} // namespace darmok
