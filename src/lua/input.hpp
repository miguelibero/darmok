#pragma once

#include "lua/lua.hpp"
#include "lua/utils.hpp"

#include <darmok/glm.hpp>
#include <darmok/input.hpp>
#include <darmok/optional_ref.hpp>

#include <array>
#include <optional>
#include <vector>

namespace darmok
{
    class LuaKeyboardListener final : public ITypeKeyboardListener<LuaKeyboardListener>
    {
      public:
        LuaKeyboardListener(const sol::table& table) noexcept;
        [[nodiscard]] sol::object getReal() const;

        expected<void, std::string> onKeyboardKey(KeyboardKey key, const KeyboardModifiers& modifiers, bool down) noexcept override;
        expected<void, std::string> onKeyboardChar(char32_t chr) noexcept override;

      private:
        sol::main_table _table;
        static const LuaTableDelegateDefinition _keyDelegate;
        static const LuaTableDelegateDefinition _charDelegate;
    };

    class LuaKeyboardListenerFilter final : public IKeyboardListenerFilter
    {
      public:
        LuaKeyboardListenerFilter(const sol::table& table) noexcept;
        bool operator()(const IKeyboardListener& listener) const noexcept override;

      private:
        sol::main_table _table;
        entt::id_type _type;
    };

    class LuaKeyboard final
    {
      public:
        static void bind(sol::state_view& lua);

        static std::optional<KeyboardKey> readKey(const sol::object& val);
        static std::optional<KeyboardModifier> readModifier(const sol::object& val);
        static std::optional<KeyboardInputEvent> readEvent(const sol::object& val);

      private:
        static void addListener(Keyboard& kb, const sol::table& table);
        static bool removeListener(Keyboard& kb, const sol::table& table);

        static std::string getUpdateChars(const Keyboard& kb);
    };

    class LuaMouseListener final : public ITypeMouseListener<LuaMouseListener>
    {
      public:
        LuaMouseListener(const sol::table& table) noexcept;
        [[nodiscard]] sol::object getReal() const;

        expected<void, std::string> onMousePositionChange(const glm::vec2& delta, const glm::vec2& absolute) noexcept override;
        expected<void, std::string> onMouseScrollChange(const glm::vec2& delta, const glm::vec2& absolute) noexcept override;
        expected<void, std::string> onMouseButton(MouseButton button, bool down) noexcept override;

      private:
        sol::main_table _table;
        static const LuaTableDelegateDefinition _posDelegate;
        static const LuaTableDelegateDefinition _scrollDelegate;
        static const LuaTableDelegateDefinition _buttonDelegate;
    };

    class LuaMouseListenerFilter final : public IMouseListenerFilter
    {
      public:
        LuaMouseListenerFilter(const sol::table& table) noexcept;
        bool operator()(const IMouseListener& listener) const noexcept override;

      private:
        sol::main_table _table;
        entt::id_type _type;
    };

    class LuaMouse final
    {
      public:
        static void bind(sol::state_view& lua);

        static std::optional<MouseButton> readButton(const sol::object& val);
        static std::optional<MouseInputEvent> readEvent(const sol::object& val);
        static std::optional<MouseInputDir> readDir(const sol::object& val);
        static std::optional<MouseAnalog> readAnalog(const sol::object& val);

      private:
        static bool getLeftButton(const Mouse& mouse);
        static bool getMiddleButton(const Mouse& mouse);
        static bool getRightButton(const Mouse& mouse);

        static void addListener(Mouse& mouse, const sol::table& table);
        static bool removeListener(Mouse& mouse, const sol::table& table);
    };

    class LuaGamepadListener final : public ITypeGamepadListener<LuaGamepadListener>
    {
      public:
        LuaGamepadListener(const sol::table& table) noexcept;
        [[nodiscard]] sol::object getReal() const;

        expected<void, std::string> onGamepadStickChange(uint8_t num, GamepadStick stick, const glm::vec3& delta, const glm::vec3& absolute) noexcept override;
        expected<void, std::string> onGamepadButton(uint8_t num, GamepadButton button, bool down) noexcept override;
        expected<void, std::string> onGamepadConnect(uint8_t num, bool connected) noexcept override;

      private:
        sol::main_table _table;
        static const LuaTableDelegateDefinition _stickDelegate;
        static const LuaTableDelegateDefinition _buttonDelegate;
        static const LuaTableDelegateDefinition _connectDelegate;
    };

    class LuaGamepadListenerFilter final : public IGamepadListenerFilter
    {
      public:
        LuaGamepadListenerFilter(const sol::table& table) noexcept;
        bool operator()(const IGamepadListener& listener) const noexcept override;

      private:
        sol::main_table _table;
        entt::id_type _type;
    };

    class LuaGamepad final : IGamepadListener
    {
      public:
        static void bind(sol::state_view& lua);

        static std::optional<GamepadInputEvent> readButtonEvent(const sol::object& val);
        static std::optional<GamepadStickInputEvent> readStickEvent(const sol::object& val);
        static std::optional<GamepadButton> readButton(const sol::object& val);
        static std::optional<GamepadStick> readStick(const sol::object& val);
        static std::optional<GamepadInputDir> readDir(const sol::object& val);

      private:
        static void addListener(Gamepad& gamepad, const sol::table& table);
        static bool removeListener(Gamepad& gamepad, const sol::table& table);

        static const glm::vec3& getLeftStick(const Gamepad& gamepad);
        static const glm::vec3& getRightStick(const Gamepad& gamepad);
    };

    class LuaInputEventListener final : public ITypeInputEventListener<LuaInputEventListener>
    {
      public:
        LuaInputEventListener(const sol::object& dlg) noexcept;
        [[nodiscard]] const LuaDelegate& getDelegate() const;

        expected<void, std::string> onInputEvent(const std::string& tag) noexcept override;

      private:
        LuaDelegate _delegate;
    };

    class LuaInputEventListenerFilter final : public IInputEventListenerFilter
    {
      public:
        LuaInputEventListenerFilter(const sol::object& obj, std::optional<std::string> tag = std::nullopt) noexcept;
        bool operator()(const std::string& tag, const IInputEventListener& listener) const noexcept override;

      private:
        sol::main_object _obj;
        entt::id_type _type;
        std::optional<std::string> _tag;
    };

    class LuaInput final
    {
      public:
        static void bind(sol::state_view& lua);

        static std::optional<InputDirType> readDirType(const sol::object& val);

      private:
        static void addListener(Input& input, const std::string& tag, const sol::object& ev, const sol::object& listener);
        static bool removeListener1(Input& input, const std::string& tag, const sol::object& listener);
        static bool removeListener2(Input& input, const sol::object& listener);
        static OptionalRef<Gamepad>::std_t getGamepad(Input& input, uint8_t num = 0);

        static bool checkEvent(const Input& input, const sol::object& val);
        static bool checkEvents(const Input& input, const sol::table& evs);
        static float getAxis(const Input& input, const sol::object& negObj, const sol::object& posObj);

        static std::optional<InputEvent> readEvent(const sol::object& val);
        static InputEvents readEvents(const sol::object& val);
        static std::optional<InputDir> readDir(const sol::object& val);
        static InputDirs readDirs(const sol::object& val);
    };
} // namespace darmok