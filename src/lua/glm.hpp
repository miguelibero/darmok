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
        static void configVec(sol::usertype<glm::vec<L, T, Q>>& usertype) noexcept
        {
            StreamUtils::tryLog([&]
            {
                using vec = glm::vec<L, T, Q>;
                using val = T;
                configUsertype(usertype);
                usertype["zero"] = sol::var(vec(0));
                usertype["one"] = sol::var(vec(1));
                usertype["max"] = sol::resolve<val(const vec&)>(&glm::compMax);
                usertype["min"] = sol::resolve<val(const vec&)>(&glm::compMin);
            });
        }

        template <typename T>
        static void configUsertype(sol::usertype<T>& usertype) noexcept
        {
            StreamUtils::tryLog([&]
            {
                using cls = T;
                using val = T::value_type;
                usertype[sol::meta_function::equal_to] = sol::resolve<bool(const cls&, const cls&)>(glm::operator==);
                usertype[sol::meta_function::addition] = sol::overload(sol::resolve<cls(const cls&, const cls&)>(glm::operator+), sol::resolve<cls(const cls&, val)>(glm::operator+));
                usertype[sol::meta_function::subtraction] = sol::overload(sol::resolve<cls(const cls&, const cls&)>(glm::operator-), sol::resolve<cls(const cls&, val)>(glm::operator-));
                usertype[sol::meta_function::unary_minus] = sol::resolve<cls(const cls&)>(glm::operator-);
                usertype[sol::meta_function::multiplication] = sol::overload(sol::resolve<cls(const cls&, const cls&)>(glm::operator*), sol::resolve<cls(const cls&, val)>(glm::operator*));
                usertype[sol::meta_function::division] = sol::overload(sol::resolve<cls(const cls&, const cls&)>(glm::operator/), sol::resolve<cls(const cls&, val)>(glm::operator/));
                usertype[sol::meta_function::to_string] = sol::resolve<std::string(const cls&)>(glm::to_string);
            });
        }

        template <typename T>
        static void tableInit(std::optional<T>& opt, const sol::table& table)
        {
            if(table.empty())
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
        static void tableInit(glm::vec<L, T, Q>& vec, const sol::table& table)
        {
            size_t const count = table.size();
            for(glm::length_t i = 0; std::cmp_less(i, count) && i < L; ++i)
            {
                vec[i] = table[i + 1];
            }
        }

        template <typename T, glm::qualifier Q = glm::defaultp>
        static void tableInit(glm::qua<T, Q>& qua, const sol::table& table)
        {
            size_t const count = table.size();
            for(glm::length_t i = 0; std::cmp_less(i, count) && i < qua.length(); ++i)
            {
                qua[i] = table[i + 1];
            }
        }

        template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q = glm::defaultp>
        static void tableInit(glm::mat<L1, L2, T, Q>& mat, const sol::table& table)
        {
            size_t const count = table.size();
            for(glm::length_t i = 0; std::cmp_less(i, count) && i < L1; ++i)
            {
                tableInit(mat[i], table[i + 1]);
            }
        }

        template <typename T>
        static T tableGet(const sol::table& table) noexcept
        {
            T val{};
            tableInit(val, table);
            return val;
        }
    };

    template <glm::length_t L, typename T, glm::qualifier Q>
    struct LuaTableInit<glm::vec<L, T, Q>>
    {
        static void run(glm::vec<L, T, Q>& val, const sol::table& table)
        {
            LuaGlm::tableInit(val, table);
        }
    };

    template <typename T, glm::qualifier Q>
    struct LuaTableInit<glm::qua<T, Q>>
    {
        static void run(glm::qua<T, Q>& val, const sol::table& table)
        {
            LuaGlm::tableInit(val, table);
        }
    };

    template <glm::length_t L1, glm::length_t L2, typename T, glm::qualifier Q>
    struct LuaTableInit<glm::mat<L1, L2, T, Q>>
    {
        static void run(glm::mat<L1, L2, T, Q>& val, const sol::table& table)
        {
            LuaGlm::tableInit(val, table);
        }
    };
} // namespace darmok
