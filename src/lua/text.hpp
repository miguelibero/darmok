#pragma once

#include "lua/lua.hpp"

namespace darmok
{
    class Font;
    class Text;

    class LuaText final
    {
      public:
        static void bind(lua_State* L);
    };
} // namespace darmok