#pragma once

#include "lua/lua.hpp"

namespace darmok
{
    struct LuaShape final
    {
        static void bind(lua_State* L);
        static void bindRectangle(lua_State* L);
        static void bindCube(lua_State* L);
        static void bindSphere(lua_State* L);
        static void bindTriangle(lua_State* L);
        static void bindPolygon(lua_State* L);
        static void bindPlane(lua_State* L);
        static void bindCapsule(lua_State* L);
        static void bindRay(lua_State* L);
        static void bindLine(lua_State* L);
        static void bindBoundingBox(lua_State* L);
        static void bindFrustum(lua_State* L);
        static void bindGrid(lua_State* L);
    };
} // namespace darmok