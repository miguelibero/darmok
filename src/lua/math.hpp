#pragma once

#include "lua/lua.hpp"

namespace darmok
{
    struct LuaMath final
    {
        static void bind(lua_State* L);

      private:
        static void bindGlmMat(lua_State* L);
        static void bindGlmVec(lua_State* L);
        static void bindGlmUvec(lua_State* L);
        static void bindGlmIvec(lua_State* L);
        static void bindGlmQuat(lua_State* L);
        static void bindColor(lua_State* L);
        static void bindProtobuf(lua_State* L);
    };
} // namespace darmok