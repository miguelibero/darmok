#pragma once

#include "lua/lua.hpp"

namespace darmok
{
    class LuaImage final
    {
      public:
        static void bind(lua_State* L);
    };
} // namespace darmok