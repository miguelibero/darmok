#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include "lua/utils.hpp"

#include <darmok/glm.hpp>
#include <darmok/viewport.hpp>

namespace darmok
{
    template <>
    struct LuaTableInit<Viewport>
    {
        using alternatives = std::tuple<glm::uvec4, glm::uvec2>;

        static void run(Viewport& val, const sol::table& table);
    };

    class LuaViewport final
    {
      public:
        static void bind(sol::state_view& lua);
    };
} // namespace darmok
