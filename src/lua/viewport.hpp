#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include "lua/utils.hpp"

#include <darmok/glm.hpp>
#include <darmok/viewport.hpp>

namespace darmok
{
    struct LuaViewportStack
    {
        using IsUserdata = void;
        using ReturnType = luabridge::TypeResult<Viewport>;

        [[nodiscard]] static luabridge::Result push(lua_State* L, const Viewport& value);
        [[nodiscard]] static ReturnType get(lua_State* L, int index);
        [[nodiscard]] static bool isInstance(lua_State* L, int index);
    };

    class LuaViewport final
    {
      public:
        static void bind(lua_State* L);
    };
} // namespace darmok

namespace luabridge
{
    template <>
    struct Stack<darmok::Viewport> : darmok::LuaViewportStack
    {
    };

    template <>
    struct Stack<const darmok::Viewport&, std::enable_if_t<!StackConversion<darmok::Viewport>::enabled>> : darmok::LuaViewportStack
    {
    };
} // namespace luabridge
