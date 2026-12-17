#pragma once

#include "lua/lua.hpp"
#include "lua/utils.hpp"
#include <darmok/stream.hpp>

#include <darmok/color_fwd.hpp>
#include <darmok/glm.hpp>
#include <darmok/math.hpp>

#include <glm/gtx/component_wise.hpp>
#include <glm/gtx/string_cast.hpp>

#include <optional>
#include <utility>
#include <variant>

namespace darmok
{
    struct LuaGlm final
    {
        template <typename V, IsLuaClass C>
        static void configVec(C& cls) noexcept
        {
            tryLog([&]
            {
                using vec = V;
                using val = typename V::value_type;
                configUsertype<vec>(cls);
                cls.addStaticProperty("zero", []()
                {
                    return vec(0);
                });
                cls.addStaticProperty("one", []()
                {
                    return vec(1);
                });
                cls.addFunction("max", luaResolve<val(const vec&)>(&glm::compMax));
                cls.addFunction("min", luaResolve<val(const vec&)>(&glm::compMin));
            });
        }

        template <typename T, IsLuaClass C>
        static void configUsertype(C& cls) noexcept
        {
            tryLog([&]
            {
                using val = typename T::value_type;
                cls.addFunction("__eq", luaResolve<bool(const T&, const T&)>(glm::operator==));
                cls.addFunction("__add", luaResolve<T(const T&, const T&)>(glm::operator+), luaResolve<T(const T&, val)>(glm::operator+));
                cls.addFunction("__sub", luaResolve<T(const T&, const T&)>(glm::operator-), luaResolve<T(const T&, val)>(glm::operator-));
                cls.addFunction("__unm", luaResolve<T(const T&)>(glm::operator-));
                cls.addFunction("__mul", luaResolve<T(const T&, const T&)>(glm::operator*), luaResolve<T(const T&, val)>(glm::operator*));
                cls.addFunction("__div", luaResolve<T(const T&, const T&)>(glm::operator/), luaResolve<T(const T&, val)>(glm::operator/));
                cls.addFunction("__tostring", luaResolve<std::string(const T&)>(glm::to_string));
            });
        }

        static bool isEmpty(const LuaRef& table) noexcept
        {
            auto* L = table.state();
            table.push();
            lua_pushnil(L);
            bool const empty = lua_next(L, -2) == 0;
            lua_pop(L, empty ? 1 : 3);
            return empty;
        }

        template <typename T>
        static void tableInit(std::optional<T>& opt, const LuaRef& table)
        {
            if(isEmpty(table))
            {
                opt.reset();
                return;
            }
            if(opt)
            {
                tableInit(opt.value(), table);
            }
            else
            {
                T val;
                tableInit(val, table);
                opt = val;
            }
        }

        template <glm::length_t L, typename T, glm::qualifier Q = glm::defaultp>
        static void tableInit(glm::vec<L, T, Q>& vec, const LuaRef& table)
        {
            auto const count = table.length();
            for(glm::length_t i = 0; std::cmp_less(i, count) && i < L; ++i)
            {
                vec[i] = table[i + 1].template unsafe_cast<T>();
            }
        }

        template <typename T, glm::qualifier Q = glm::defaultp>
        static void tableInit(glm::qua<T, Q>& qua, const LuaRef& table)
        {
            auto const count = table.length();
            for(glm::length_t i = 0; std::cmp_less(i, count) && i < qua.length(); ++i)
            {
                qua[i] = table[i + 1].template unsafe_cast<T>();
            }
        }

        template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q = glm::defaultp>
        static void tableInit(glm::mat<L1, L2, T, Q>& mat, const LuaRef& table)
        {
            auto const count = table.length();
            for(glm::length_t i = 0; std::cmp_less(i, count) && i < L1; ++i)
            {
                tableInit(mat[i], LuaRef{table[i + 1]});
            }
        }

        template <typename T>
        static T tableGet(const LuaRef& table) noexcept
        {
            T val{};
            tableInit(val, table);
            return val;
        }
    };

    template <typename T>
    struct LuaGlmStack
    {
        using IsUserdata = void;
        using ReturnType = luabridge::TypeResult<T>;

        [[nodiscard]] static luabridge::Result push(lua_State* L, const T& value)
        {
            return luabridge::detail::UserdataValue<T>::push(L, value);
        }

        [[nodiscard]] static ReturnType get(lua_State* L, int index)
        {
            if(lua_istable(L, index))
            {
                return LuaGlm::tableGet<T>(LuaRef::fromStack(L, index));
            }
            auto result = luabridge::detail::Userdata::get<T>(L, index, true);
            if(!result)
            {
                return result.error();
            }
            if(*result == nullptr)
            {
                return luabridge::makeErrorCode(luabridge::ErrorCode::InvalidTypeCast);
            }
            return **result;
        }

        [[nodiscard]] static bool isInstance(lua_State* L, int index)
        {
            return lua_istable(L, index) || luabridge::detail::Userdata::isInstance<T>(L, index);
        }
    };
} // namespace darmok

namespace luabridge
{
    template <typename T>
    inline constexpr bool isLuaGlmType = false;

    template <glm::length_t L, typename T, glm::qualifier Q>
    inline constexpr bool isLuaGlmType<glm::vec<L, T, Q>> = true;

    template <typename T, glm::qualifier Q>
    inline constexpr bool isLuaGlmType<glm::qua<T, Q>> = true;

    template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q>
    inline constexpr bool isLuaGlmType<glm::mat<L1, L2, T, Q>> = true;

    template <glm::length_t L, typename T, glm::qualifier Q>
    struct Stack<glm::vec<L, T, Q>> : darmok::LuaGlmStack<glm::vec<L, T, Q>>
    {
    };

    template <typename T, glm::qualifier Q>
    struct Stack<glm::qua<T, Q>> : darmok::LuaGlmStack<glm::qua<T, Q>>
    {
    };

    template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q>
    struct Stack<glm::mat<L1, L2, T, Q>> : darmok::LuaGlmStack<glm::mat<L1, L2, T, Q>>
    {
    };

    template <glm::length_t L, typename T, glm::qualifier Q>
    struct Stack<const glm::vec<L, T, Q>&, std::enable_if_t<!std::is_array_v<const glm::vec<L, T, Q>&> && !StackConversion<glm::vec<L, T, Q>>::enabled>>
        : darmok::LuaGlmStack<glm::vec<L, T, Q>>
    {
    };

    template <typename T, glm::qualifier Q>
    struct Stack<const glm::qua<T, Q>&, std::enable_if_t<!std::is_array_v<const glm::qua<T, Q>&> && !StackConversion<glm::qua<T, Q>>::enabled>>
        : darmok::LuaGlmStack<glm::qua<T, Q>>
    {
    };

    template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q>
    struct Stack<const glm::mat<L1, L2, T, Q>&, std::enable_if_t<!std::is_array_v<const glm::mat<L1, L2, T, Q>&> && !StackConversion<glm::mat<L1, L2, T, Q>>::enabled>>
        : darmok::LuaGlmStack<glm::mat<L1, L2, T, Q>>
    {
    };
} // namespace luabridge
