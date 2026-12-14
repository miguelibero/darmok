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
        template <glm::length_t L, typename T, glm::qualifier Q = glm::defaultp>
        static void configVec(LuaClass<glm::vec<L, T, Q>>& cls) noexcept
        {
            StreamUtils::tryLog([&]
            {
                using vec = glm::vec<L, T, Q>;
                using val = T;
                configUsertype(cls);
                luaAddStaticValue(cls, "zero", vec(0));
                luaAddStaticValue(cls, "one", vec(1));
                luaAddFunction(cls, "max", luaResolve<val(const vec&)>(&glm::compMax));
                luaAddFunction(cls, "min", luaResolve<val(const vec&)>(&glm::compMin));
            });
        }

        template <typename T>
        static void configUsertype(LuaClass<T>& cls) noexcept
        {
            StreamUtils::tryLog([&]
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

    template <glm::length_t L, typename T, glm::qualifier Q>
    struct LuaTableInit<glm::vec<L, T, Q>>
    {
        static void run(glm::vec<L, T, Q>& val, const LuaRef& table)
        {
            LuaGlm::tableInit(val, table);
        }
    };

    template <typename T, glm::qualifier Q>
    struct LuaTableInit<glm::qua<T, Q>>
    {
        static void run(glm::qua<T, Q>& val, const LuaRef& table)
        {
            LuaGlm::tableInit(val, table);
        }
    };

    template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q>
    struct LuaTableInit<glm::mat<L1, L2, T, Q>>
    {
        static void run(glm::mat<L1, L2, T, Q>& val, const LuaRef& table)
        {
            LuaGlm::tableInit(val, table);
        }
    };
} // namespace darmok
