#include "lua/input.hpp"
#include "lua/protobuf.hpp"
#include "lua/utils.hpp"
#include "lua/window.hpp"
#include <darmok/input.hpp>
#include <darmok/string.hpp>

#include <sstream>

#include <cstddef>
#include <cstdint>
#include <darmok/expected.hpp>
#include <entt/core/type_info.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/gtx/string_cast.hpp>
#include <memory>
#include <optional>

namespace darmok
{
    LuaKeyboardListener::LuaKeyboardListener(const LuaRef& table) noexcept
        : _table(LuaUtils::mainRef(table))
    {
    }

    const LuaRef& LuaKeyboardListener::getReal() const noexcept
    {
        return _table;
    }

    const LuaTableDelegateDefinition LuaKeyboardListener::_keyDelegate{"on_keyboard_key", "running keyboard key listener"};
    const LuaTableDelegateDefinition LuaKeyboardListener::_charDelegate{"on_keyboard_char", "running keyboard on_keyboard_char listener"};

    expected<void, std::string> LuaKeyboardListener::onKeyboardKey(KeyboardKey key, const KeyboardModifiers& modifiers, bool down) noexcept
    {
        return _keyDelegate.tryRun(_table, key, modifiers, down);
    }

    expected<void, std::string> LuaKeyboardListener::onKeyboardChar(char32_t chr) noexcept
    {
        return _charDelegate.tryRun(_table, StringUtils::toUtf8(chr));
    }

    LuaKeyboardListenerFilter::LuaKeyboardListenerFilter(const LuaRef& table) noexcept
        : _table(LuaUtils::mainRef(table)), _type(entt::type_hash<LuaKeyboardListener>::value())
    {
    }

    bool LuaKeyboardListenerFilter::operator()(const IKeyboardListener& listener) const noexcept
    {
        return listener.getKeyboardListenerType() == _type && static_cast<const LuaKeyboardListener&>(listener).getReal() == _table;
    }

    std::optional<KeyboardKey> LuaKeyboard::readKey(const LuaRef& val)
    {
        if(val.isString())
        {
            return Keyboard::readKey(val.unsafe_cast<std::string>());
        }
        return std::nullopt;
    }

    std::optional<KeyboardModifier> LuaKeyboard::readModifier(const LuaRef& val)
    {
        if(val.isString())
        {
            return Keyboard::readModifier(val.unsafe_cast<std::string>());
        }
        return std::nullopt;
    }

    std::optional<KeyboardInputEvent> LuaKeyboard::readEvent(const LuaRef& val)
    {
        if(val.isInstance<KeyboardInputEvent>())
        {
            return val.unsafe_cast<KeyboardInputEvent>();
        }
        if(auto key = readKey(val))
        {
            KeyboardInputEvent ev;
            ev.set_key(*key);
            return ev;
        }
        if(!val.isTable())
        {
            return std::nullopt;
        }
        auto const& tab = val;
        auto const size = tab.length();
        if(size == 0)
        {
            return std::nullopt;
        }
        auto key = readKey(LuaRef{tab[1]});
        if(!key)
        {
            return std::nullopt;
        }
        KeyboardInputEvent ev;
        ev.set_key(*key);
        for(int i = 2; i <= size; i++)
        {
            if(auto mod = readModifier(LuaRef{tab[i]}))
            {
                ev.mutable_modifiers()->Add(mod.value());
            }
        }
        return ev;
    }

    bool LuaKeyboard::getKey(const Keyboard& kb, const LuaRef& key)
    {
        if(auto const val = readKey(key))
        {
            return kb.getKey(*val);
        }
        if(key.isNumber())
        {
            return kb.getKey(static_cast<KeyboardKey>(key.unsafe_cast<int>()));
        }
        return false;
    }

    expected<std::string, std::string> LuaKeyboard::getUpdateChars(const Keyboard& kb)
    {
        return StringUtils::toUtf8(kb.getUpdateChars());
    }

    void LuaKeyboard::addListener(Keyboard& kb, const LuaRef& table)
    {
        kb.addListener(std::make_unique<LuaKeyboardListener>(table));
    }

    bool LuaKeyboard::removeListener(Keyboard& kb, const LuaRef& table)
    {
        return kb.removeListeners(LuaKeyboardListenerFilter(table)) > 0;
    }

    void LuaKeyboard::bind(lua_State* L)
    {
        LuaUtils::newEnum<KeyboardKey>(L, "KeyboardKey", true, "Key");
        LuaUtils::newEnum<KeyboardModifier>(L, "KeyboardModifier", true, "Modifier");

        LuaProtobufUtils::beginClass<KeyboardInputEvent>(L, "KeyboardInputEvent");

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Keyboard>("Keyboard", luaClassOptions);
        cls.addFunction("get_key", &LuaKeyboard::getKey);
        cls.addProperty("chars", &LuaKeyboard::getUpdateChars);
        cls.addFunction("add_listener", &LuaKeyboard::addListener);
        cls.addFunction("remove_listener", &LuaKeyboard::removeListener);
    }

    LuaMouseListener::LuaMouseListener(const LuaRef& table) noexcept
        : _table(LuaUtils::mainRef(table))
    {
    }

    const LuaRef& LuaMouseListener::getReal() const noexcept
    {
        return _table;
    }

    const LuaTableDelegateDefinition LuaMouseListener::_posDelegate{"on_mouse_position_change", "running mouse position change listener"};
    const LuaTableDelegateDefinition LuaMouseListener::_scrollDelegate{"on_mouse_scroll_change", "running mouse scroll change listener"};
    const LuaTableDelegateDefinition LuaMouseListener::_buttonDelegate{"on_mouse_button", "running mouse button listener"};

    expected<void, std::string> LuaMouseListener::onMousePositionChange(const glm::vec2& delta, const glm::vec2& absolute) noexcept
    {
        return _posDelegate.tryRun(_table, delta, absolute);
    }

    expected<void, std::string> LuaMouseListener::onMouseScrollChange(const glm::vec2& delta, const glm::vec2& absolute) noexcept
    {
        return _scrollDelegate.tryRun(_table, delta, absolute);
    }

    expected<void, std::string> LuaMouseListener::onMouseButton(MouseButton button, bool down) noexcept
    {
        return _buttonDelegate.tryRun(_table, button, down);
    }

    LuaMouseListenerFilter::LuaMouseListenerFilter(const LuaRef& table) noexcept
        : _table(LuaUtils::mainRef(table)), _type(entt::type_hash<LuaMouseListener>::value())
    {
    }

    bool LuaMouseListenerFilter::operator()(const IMouseListener& listener) const noexcept
    {
        return listener.getMouseListenerType() == _type && static_cast<const LuaMouseListener&>(listener).getReal() == _table;
    }

    bool LuaMouse::getButton(const Mouse& mouse, const LuaRef& button)
    {
        if(auto const val = readButton(button))
        {
            return mouse.getButton(*val);
        }
        if(button.isNumber())
        {
            return mouse.getButton(static_cast<MouseButton>(button.unsafe_cast<int>()));
        }
        return false;
    }

    bool LuaMouse::getButtonClick(const Mouse& mouse, const LuaRef& button)
    {
        if(auto const val = readButton(button))
        {
            return mouse.getButtonClick(*val);
        }
        if(button.isNumber())
        {
            return mouse.getButtonClick(static_cast<MouseButton>(button.unsafe_cast<int>()));
        }
        return false;
    }

    bool LuaMouse::getLeftClick(const Mouse& mouse)
    {
        return mouse.getButtonClick(Mouse::Definition::ButtonLeft);
    }

    bool LuaMouse::getMiddleClick(const Mouse& mouse)
    {
        return mouse.getButtonClick(Mouse::Definition::ButtonMiddle);
    }

    bool LuaMouse::getRightClick(const Mouse& mouse)
    {
        return mouse.getButtonClick(Mouse::Definition::ButtonRight);
    }

    bool LuaMouse::getLeftButton(const Mouse& mouse)
    {
        return mouse.getButton(Mouse::Definition::ButtonLeft);
    }

    bool LuaMouse::getMiddleButton(const Mouse& mouse)
    {
        return mouse.getButton(Mouse::Definition::ButtonMiddle);
    }

    bool LuaMouse::getRightButton(const Mouse& mouse)
    {
        return mouse.getButton(Mouse::Definition::ButtonRight);
    }

    bool LuaMouse::removeListener(Mouse& mouse, const LuaRef& table)
    {
        return mouse.removeListeners(LuaMouseListenerFilter(table)) > 0;
    }

    void LuaMouse::addListener(Mouse& mouse, const LuaRef& table)
    {
        mouse.addListener(std::make_unique<LuaMouseListener>(table));
    }

    std::optional<MouseButton> LuaMouse::readButton(const LuaRef& val)
    {
        if(val.isString())
        {
            return Mouse::readButton(val.unsafe_cast<std::string>());
        }
        return std::nullopt;
    }

    std::optional<MouseInputEvent> LuaMouse::readEvent(const LuaRef& val)
    {
        if(val.isInstance<MouseInputEvent>())
        {
            return val.unsafe_cast<MouseInputEvent>();
        }
        auto button = readButton(val);
        if(button)
        {
            MouseInputEvent ev;
            ev.set_button(*button);
            return ev;
        }
        return std::nullopt;
    }

    std::optional<MouseInputDir> LuaMouse::readDir(const LuaRef& val)
    {
        if(val.isInstance<MouseInputDir>())
        {
            return val.unsafe_cast<MouseInputDir>();
        }
        if(!val.isTable())
        {
            return std::nullopt;
        }
        auto const& tab = val;
        auto const size = tab.length();
        if(size < 2)
        {
            return std::nullopt;
        }
        auto analog = readAnalog(LuaRef{tab[1]});
        if(!analog)
        {
            return std::nullopt;
        }
        auto dirType = LuaInput::readDirType(LuaRef{tab[2]});
        if(!dirType)
        {
            return std::nullopt;
        }
        MouseInputDir dir;
        dir.set_analog(*analog);
        dir.set_type(*dirType);
        return dir;
    }

    std::optional<MouseAnalog> LuaMouse::readAnalog(const LuaRef& val)
    {
        if(val.isString())
        {
            return Mouse::readAnalog(val.unsafe_cast<std::string>());
        }
        return std::nullopt;
    }

    void LuaMouse::bind(lua_State* L)
    {
        LuaUtils::newEnum<MouseAnalog>(L, "MouseAnalog", true, "Analog");
        LuaUtils::newEnum<MouseButton>(L, "MouseButton", true, "Button");

        LuaProtobufUtils::beginClass<MouseInputEvent>(L, "MouseInputEvent");
        LuaProtobufUtils::beginClass<MouseInputDir>(L, "MouseInputDir");

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Mouse>("Mouse", luaClassOptions);
        cls.addProperty("active", &Mouse::getActive);
        cls.addProperty("position", &Mouse::getPosition);
        cls.addProperty("velocity", &Mouse::getVelocity);
        cls.addProperty("scroll", &Mouse::getScroll);
        cls.addProperty("left_button", &LuaMouse::getLeftButton);
        cls.addProperty("middle_button", &LuaMouse::getMiddleButton);
        cls.addProperty("right_button", &LuaMouse::getRightButton);
        cls.addProperty("left_click", &LuaMouse::getLeftClick);
        cls.addProperty("middle_click", &LuaMouse::getMiddleClick);
        cls.addProperty("right_click", &LuaMouse::getRightClick);
        cls.addFunction("get_button", &LuaMouse::getButton);
        cls.addFunction("get_button_click", &LuaMouse::getButtonClick);
        cls.addFunction("add_listener", &LuaMouse::addListener);
        cls.addFunction("remove_listener", &LuaMouse::removeListener);
    }

    LuaGamepadListener::LuaGamepadListener(const LuaRef& table) noexcept
        : _table(LuaUtils::mainRef(table))
    {
    }

    const LuaRef& LuaGamepadListener::getReal() const noexcept
    {
        return _table;
    }

    const LuaTableDelegateDefinition LuaGamepadListener::_stickDelegate("on_gamepad_stick_change", "running gamepad stick change listener");
    const LuaTableDelegateDefinition LuaGamepadListener::_buttonDelegate("on_gamepad_button", "running gamepad button listener");
    const LuaTableDelegateDefinition LuaGamepadListener::_connectDelegate("on_gamepad_connect", "running gamepad connect listener");

    expected<void, std::string> LuaGamepadListener::onGamepadStickChange(uint8_t num, GamepadStick stick, const glm::vec3& delta, const glm::vec3& absolute) noexcept
    {
        return _stickDelegate.tryRun(_table, num, stick, delta, absolute);
    }

    expected<void, std::string> LuaGamepadListener::onGamepadButton(uint8_t num, GamepadButton button, bool down) noexcept
    {
        return _buttonDelegate.tryRun(_table, num, button, down);
    }

    expected<void, std::string> LuaGamepadListener::onGamepadConnect(uint8_t num, bool connected) noexcept
    {
        return _connectDelegate.tryRun(_table, num, connected);
    }

    LuaGamepadListenerFilter::LuaGamepadListenerFilter(const LuaRef& table) noexcept
        : _table(LuaUtils::mainRef(table)), _type(entt::type_hash<LuaGamepadListener>::value())
    {
    }

    bool LuaGamepadListenerFilter::operator()(const IGamepadListener& listener) const noexcept
    {
        return listener.getGamepadListenerType() == _type && static_cast<const LuaGamepadListener&>(listener).getReal() == _table;
    }

    void LuaGamepad::addListener(Gamepad& gamepad, const LuaRef& table)
    {
        gamepad.addListener(std::make_unique<LuaGamepadListener>(table));
    }

    bool LuaGamepad::removeListener(Gamepad& gamepad, const LuaRef& table)
    {
        return gamepad.removeListeners(LuaGamepadListenerFilter(table)) > 0;
    }

    bool LuaGamepad::getButton(const Gamepad& gamepad, const LuaRef& button)
    {
        if(auto const val = readButton(button))
        {
            return gamepad.getButton(*val);
        }
        if(button.isNumber())
        {
            return gamepad.getButton(static_cast<GamepadButton>(button.unsafe_cast<int>()));
        }
        return false;
    }

    const glm::vec3& LuaGamepad::getLeftStick(const Gamepad& gamepad)
    {
        return gamepad.getStick(Gamepad::Definition::StickLeft);
    }

    const glm::vec3& LuaGamepad::getRightStick(const Gamepad& gamepad)
    {
        return gamepad.getStick(Gamepad::Definition::StickRight);
    }

    std::optional<GamepadButton> LuaGamepad::readButton(const LuaRef& val)
    {
        if(val.isString())
        {
            return Gamepad::readButton(val.unsafe_cast<std::string>());
        }
        return std::nullopt;
    }

    std::optional<GamepadInputEvent> LuaGamepad::readButtonEvent(const LuaRef& val)
    {
        if(val.isInstance<GamepadInputEvent>())
        {
            return val.unsafe_cast<GamepadInputEvent>();
        }
        if(auto button = readButton(val))
        {
            GamepadInputEvent ev;
            ev.set_button(*button);
            return ev;
        }
        if(!val.isTable())
        {
            return std::nullopt;
        }
        auto const& tab = val;
        auto const size = tab.length();
        if(size == 0)
        {
            return std::nullopt;
        }
        auto button = readButton(LuaRef{tab[1]});
        if(!button)
        {
            return std::nullopt;
        }
        uint32_t gamepad = Gamepad::Any;
        if(size > 1 && LuaRef{tab[2]}.isNumber())
        {
            gamepad = LuaRef{tab[2]}.unsafe_cast<uint32_t>();
        }
        GamepadInputEvent ev;
        ev.set_button(*button);
        ev.set_gamepad(gamepad);
        return ev;
    }

    std::optional<GamepadStickInputEvent> LuaGamepad::readStickEvent(const LuaRef& val)
    {
        if(val.isInstance<GamepadStickInputEvent>())
        {
            return val.unsafe_cast<GamepadStickInputEvent>();
        }
        if(!val.isTable())
        {
            return std::nullopt;
        }
        auto const& tab = val;
        auto const size = tab.length();
        if(size == 0)
        {
            return std::nullopt;
        }
        auto stick = readStick(LuaRef{tab[1]});
        if(!stick)
        {
            return std::nullopt;
        }
        auto dirType = LuaInput::readDirType(LuaRef{tab[2]});
        if(!dirType)
        {
            return std::nullopt;
        }
        uint32_t gamepad = Gamepad::Any;
        if(size > 2 && LuaRef{tab[3]}.isNumber())
        {
            gamepad = LuaRef{tab[3]}.unsafe_cast<uint32_t>();
        }
        GamepadStickInputEvent ev;
        ev.set_stick(*stick);
        ev.set_dir(*dirType);
        ev.set_gamepad(gamepad);
        return ev;
    }

    std::optional<GamepadStick> LuaGamepad::readStick(const LuaRef& val)
    {
        if(val.isString())
        {
            return Gamepad::readStick(val.unsafe_cast<std::string>());
        }
        return std::nullopt;
    }

    std::optional<GamepadInputDir> LuaGamepad::readDir(const LuaRef& val)
    {
        if(val.isInstance<GamepadInputDir>())
        {
            return val.unsafe_cast<GamepadInputDir>();
        }
        if(!val.isTable())
        {
            return std::nullopt;
        }
        auto const& tab = val;
        auto const size = tab.length();
        if(size < 2)
        {
            return std::nullopt;
        }
        auto stick = readStick(LuaRef{tab[1]});
        if(!stick)
        {
            return std::nullopt;
        }
        auto dirType = LuaInput::readDirType(LuaRef{tab[2]});
        if(!dirType)
        {
            return std::nullopt;
        }
        uint32_t gamepad = Gamepad::Any;
        if(size > 2 && LuaRef{tab[3]}.isNumber())
        {
            gamepad = LuaRef{tab[3]}.unsafe_cast<uint32_t>();
        }
        GamepadInputDir dir;
        dir.set_stick(*stick);
        dir.set_type(*dirType);
        dir.set_gamepad(gamepad);
        return dir;
    }

    void LuaGamepad::bind(lua_State* L)
    {
        LuaUtils::newEnum<GamepadButton>(L, "GamepadButton", true, "Button");
        LuaUtils::newEnum<GamepadStick>(L, "GamepadStick", true, "Stick");

        LuaProtobufUtils::beginClass<GamepadInputEvent>(L, "GamepadInputEvent");
        LuaProtobufUtils::beginClass<GamepadStickInputEvent>(L, "GamepadStickInputEvent");
        LuaProtobufUtils::beginClass<GamepadInputDir>(L, "GamepadInputDir");

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Gamepad>("Gamepad", luaClassOptions);
        cls.addFunction("get_button", &LuaGamepad::getButton);
        cls.addProperty("connected", &Gamepad::isConnected);
        cls.addProperty("left_stick", &LuaGamepad::getLeftStick);
        cls.addProperty("right_stick", &LuaGamepad::getRightStick);
        cls.addFunction("add_listener", &LuaGamepad::addListener);
        cls.addFunction("remove_listener", &LuaGamepad::removeListener);
    }
} // namespace darmok