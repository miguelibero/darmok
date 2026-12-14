#include "lua/window.hpp"
#include "lua/glm.hpp"
#include "lua/utils.hpp"
#include <darmok/expected.hpp>
#include <darmok/window.hpp>
#include <darmok/window_fwd.hpp>
#include <entt/core/type_info.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <memory>
#include <string>

namespace darmok
{
    LuaWindowListener::LuaWindowListener(const LuaRef& table) noexcept
        : _table(LuaUtils::mainRef(table))
    {
    }

    const LuaRef& LuaWindowListener::getReal() const noexcept
    {
        return _table;
    }

    expected<void, std::string> LuaWindowListener::onWindowSize(const glm::uvec2& size) noexcept
    {
        return _sizeDelegate.tryRun(_table, size);
    }

    expected<void, std::string> LuaWindowListener::onWindowPixelSize(const glm::uvec2& size) noexcept
    {
        return _pixelSizeDelegate.tryRun(_table, size);
    }

    expected<void, std::string> LuaWindowListener::onWindowPhase(WindowPhase phase) noexcept
    {
        return _phaseDelegate.tryRun(_table, phase);
    }

    expected<void, std::string> LuaWindowListener::onWindowVideoMode(const VideoMode& mode) noexcept
    {
        return _videoModeDelegate.tryRun(_table, mode);
    }

    expected<void, std::string> LuaWindowListener::onWindowCursorMode(WindowCursorMode mode) noexcept
    {
        return _cursorModeDelegate.tryRun(_table, mode);
    }

    const LuaTableDelegateDefinition LuaWindowListener::_sizeDelegate{"on_window_size", "running window size listener"};
    const LuaTableDelegateDefinition LuaWindowListener::_pixelSizeDelegate{"on_window_pixel_size", "running window pixel size listener"};
    const LuaTableDelegateDefinition LuaWindowListener::_phaseDelegate{"on_window_phase", "running window phase listener"};
    const LuaTableDelegateDefinition LuaWindowListener::_videoModeDelegate{"on_window_video_mode", "running window video mode listener"};
    const LuaTableDelegateDefinition LuaWindowListener::_cursorModeDelegate{"on_window_cursor_mode", "running window cursor mode listener"};

    LuaWindowListenerFilter::LuaWindowListenerFilter(const LuaRef& table) noexcept
        : _table(LuaUtils::mainRef(table)), _type(entt::type_hash<LuaWindowListener>::value())
    {
    }

    bool LuaWindowListenerFilter::operator()(const IWindowListener& listener) const noexcept
    {
        return listener.getWindowListenerType() == _type && static_cast<const LuaWindowListener&>(listener).getReal() == _table;
    }

    glm::vec2 LuaWindow::screenToWindowPoint(const Window& win, const LuaTableArg<glm::vec2>& point)
    {
        return win.screenToWindowPoint(point);
    }

    glm::vec2 LuaWindow::windowToScreenPoint(const Window& win, const LuaTableArg<glm::vec2>& point)
    {
        return win.windowToScreenPoint(point);
    }

    void LuaWindow::addListener(Window& win, const LuaRef& table)
    {
        win.addListener(std::make_unique<LuaWindowListener>(table));
    }

    bool LuaWindow::removeListener(Window& win, const LuaRef& table)
    {
        return win.removeListeners(LuaWindowListenerFilter(table)) > 0;
    }

    void LuaWindow::bind(lua_State* L)
    {
        LuaUtils::newEnum<WindowScreenMode>(L, "WindowScreenMode");
        LuaUtils::newEnum<WindowCursorMode>(L, "WindowCursorMode");

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<VideoMode>("VideoMode", luaClassOptions);
            cls.addConstructor(
                luaFactory<VideoMode>([]
            {
                return VideoMode();
            }),
                luaFactory<VideoMode>([](const LuaTableArg<glm::uvec2>& size)
            {
                return VideoMode{.size = size};
            }),
                luaFactory<VideoMode>([](WindowScreenMode mode)
            {
                return VideoMode{.screenMode = mode};
            }),
                luaFactory<VideoMode>([](WindowScreenMode mode, const LuaTableArg<glm::uvec2>& size)
            {
                return VideoMode{.screenMode = mode, .size = size};
            }));
            cls.addProperty("size", &VideoMode::size, &VideoMode::size);
            cls.addProperty("depth", &VideoMode::depth, &VideoMode::depth);
            cls.addProperty("refreshRate", &VideoMode::refreshRate, &VideoMode::refreshRate);
            cls.addProperty("monitor", &VideoMode::monitor, &VideoMode::monitor);
        }

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<MonitorInfo>("MonitorInfo", luaClassOptions);
            cls.addConstructor<void()>();
            cls.addProperty("name", &MonitorInfo::name, &MonitorInfo::name);
            cls.addProperty("workarea", &MonitorInfo::workarea, &MonitorInfo::workarea);
        }

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<VideoModeInfo>("VideoModeInfo", luaClassOptions);
            cls.addConstructor<void()>();
            cls.addProperty("modes", &VideoModeInfo::modes, &VideoModeInfo::modes);
            cls.addProperty("monitors", &VideoModeInfo::monitors, &VideoModeInfo::monitors);
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Window>("Window", luaClassOptions);
        cls.addProperty("size", &Window::getSize);
        cls.addProperty("pixel_size", &Window::getPixelSize);
        cls.addProperty("framebuffer_scale", &Window::getFramebufferScale);
        cls.addProperty("video_mode", &Window::getVideoMode, &Window::requestVideoMode);
        cls.addProperty("video_mode_info", &Window::getVideoModeInfo);
        cls.addProperty("cursor_mode", &Window::getCursorMode, &Window::requestCursorMode);
        luaAdd(cls, "screen_to_window_point", &LuaWindow::screenToWindowPoint);
        luaAdd(cls, "window_to_screen_point", &LuaWindow::windowToScreenPoint);
        luaAdd(cls, "add_listener", &LuaWindow::addListener);
        luaAdd(cls, "remove_listener", &LuaWindow::removeListener);
    }

} // namespace darmok
