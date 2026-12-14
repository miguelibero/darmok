#pragma once

#include "lua/lua.hpp"

namespace darmok
{
    struct EntityFilter;

    class LuaEntityFilter final
    {
      public:
        static void bind(lua_State* L);
        static EntityFilter create(const LuaRef& value);

      private:
        static EntityFilter operatorOr(const EntityFilter& filter, const LuaRef& type) noexcept;
        static EntityFilter operatorAnd(const EntityFilter& filter, const LuaRef& type) noexcept;
        static EntityFilter operatorNot(const EntityFilter& filter) noexcept;
    };
} // namespace darmok