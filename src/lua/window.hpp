#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include "lua/utils.hpp"

#include <darmok/glm.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/window.hpp>
#include <darmok/window_fwd.hpp>

#include <LuaBridge/Vector.h>

namespace luabridge
{
    // window enums are exposed as integers (see the lua tables with the same name)
    template <>
    struct Stack<darmok::WindowScreenMode> : Enum<darmok::WindowScreenMode>
    {
    };

    template <>
    struct Stack<darmok::WindowCursorMode> : Enum<darmok::WindowCursorMode>
    {
    };

    template <>
    struct Stack<darmok::WindowPhase> : Enum<darmok::WindowPhase>
    {
    };
} // namespace luabridge

namespace darmok
{
    class LuaWindowListener : public ITypeWindowListener<LuaWindowListener>
    {
      public:
        LuaWindowListener(const LuaRef& table) noexcept;
        expected<void, std::string> onWindowSize(const glm::uvec2& size) noexcept override;
        expected<void, std::string> onWindowPixelSize(const glm::uvec2& size) noexcept override;
        expected<void, std::string> onWindowPhase(WindowPhase phase) noexcept override;
        expected<void, std::string> onWindowVideoMode(const VideoMode& mode) noexcept override;
        expected<void, std::string> onWindowCursorMode(WindowCursorMode mode) noexcept override;
        [[nodiscard]] const LuaRef& getReal() const noexcept;

      private:
        LuaRef _table;
        static const LuaTableDelegateDefinition _sizeDelegate;
        static const LuaTableDelegateDefinition _pixelSizeDelegate;
        static const LuaTableDelegateDefinition _phaseDelegate;
        static const LuaTableDelegateDefinition _videoModeDelegate;
        static const LuaTableDelegateDefinition _cursorModeDelegate;
    };

    class LuaWindowListenerFilter final : public IWindowListenerFilter
    {
      public:
        LuaWindowListenerFilter(const LuaRef& table) noexcept;
        bool operator()(const IWindowListener& listener) const noexcept override;

      private:
        LuaRef _table;
        entt::id_type _type;
    };

    class LuaWindow final
    {
      public:
        static void bind(lua_State* L);

      private:
        static void addListener(Window& win, const LuaRef& table);
        static bool removeListener(Window& win, const LuaRef& table);

        static glm::vec2 screenToWindowPoint(const Window& win, const LuaTableArg<glm::vec2>& point);
        static glm::vec2 windowToScreenPoint(const Window& win, const LuaTableArg<glm::vec2>& point);
    };
} // namespace darmok