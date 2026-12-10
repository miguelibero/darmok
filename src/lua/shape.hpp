#pragma once

#include "lua/lua.hpp"

namespace darmok
{
    struct LuaShape final
    {
        static void bind(sol::state_view& lua) noexcept;
        static void bindRectangle(sol::state_view& lua);
        static void bindCube(sol::state_view& lua);
        static void bindSphere(sol::state_view& lua);
        static void bindTriangle(sol::state_view& lua);
        static void bindPolygon(sol::state_view& lua);
        static void bindPlane(sol::state_view& lua);
        static void bindCapsule(sol::state_view& lua);
        static void bindRay(sol::state_view& lua);
        static void bindLine(sol::state_view& lua);
        static void bindBoundingBox(sol::state_view& lua);
        static void bindFrustum(sol::state_view& lua);
        static void bindGrid(sol::state_view& lua);
    };
} // namespace darmok