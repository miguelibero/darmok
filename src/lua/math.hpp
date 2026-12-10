#pragma once

#include "lua/lua.hpp"

namespace darmok
{
    struct LuaMath final
    {
        static void bind(sol::state_view& lua);

      private:
        static void bindGlmMat(sol::state_view& lua);
        static void bindGlmVec(sol::state_view& lua);
        static void bindGlmUvec(sol::state_view& lua);
        static void bindGlmIvec(sol::state_view& lua);
        static void bindGlmQuat(sol::state_view& lua);
        static void bindColor(sol::state_view& lua);
        static void bindProtobuf(sol::state_view& lua);
    };
} // namespace darmok