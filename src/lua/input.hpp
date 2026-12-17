#pragma once

#include "lua/lua.hpp"
#include "lua/utils.hpp"

#include <darmok/glm.hpp>
#include <darmok/input.hpp>
#include <darmok/optional_ref.hpp>

#include <LuaBridge/UnorderedMap.h>
#include <LuaBridge/UnorderedSet.h>

#include <array>
#include <optional>
#include <vector>

namespace luabridge
{
    template <>
    struct Stack<darmok::KeyboardKey> : Enum<darmok::KeyboardKey>
    {
    };

    template <>
    struct Stack<darmok::KeyboardModifier> : Enum<darmok::KeyboardModifier>
    {
    };

    template <>
    struct Stack<darmok::MouseButton> : Enum<darmok::MouseButton>
    {
    };

    template <>
    struct Stack<darmok::GamepadButton> : Enum<darmok::GamepadButton>
    {
    };

    template <>
    struct Stack<darmok::GamepadStick> : Enum<darmok::GamepadStick>
    {
    };
} // namespace luabridge

namespace darmok
{
    class LuaKeyboardListener final : public ITypeKeyboardListener<LuaKeyboardListener>
    {
      public:
        LuaKeyboardListener(const LuaRef& table) noexcept;
        [[nodiscard]] const LuaRef& getReal() const noexcept;

        expected<void, std::string> onKeyboardKey(KeyboardKey key, const KeyboardModifiers& modifiers, bool down) noexcept override;
        expected<void, std::string> onKeyboardChar(char32_t chr) noexcept override;

      private:
        LuaRef _table;
        static const LuaTableDelegateDefinition _keyDelegate;
        static const LuaTableDelegateDefinition _charDelegate;
    };

    class LuaKeyboardListenerFilter final : public IKeyboardListenerFilter
    {
      public:
        LuaKeyboardListenerFilter(const LuaRef& table) noexcept;
        bool operator()(const IKeyboardListener& listener) const noexcept override;

      private:
        LuaRef _table;
        entt::id_type _type;
    };

    class LuaKeyboard final
    {
      public:
        static void bind(lua_State* L);

        static std::optional<KeyboardKey> readKey(const LuaRef& val);
        static std::optional<KeyboardModifier> readModifier(const LuaRef& val);
        static std::optional<KeyboardInputEvent> readEvent(const LuaRef& val);

      private:
        static void addListener(Keyboard& kb, const LuaRef& table);
        static bool removeListener(Keyboard& kb, const LuaRef& table);

        static bool getKey(const Keyboard& kb, const LuaRef& key);
        static expected<std::string, std::string> getUpdateChars(const Keyboard& kb);
    };

    class LuaMouseListener final : public ITypeMouseListener<LuaMouseListener>
    {
      public:
        LuaMouseListener(const LuaRef& table) noexcept;
        [[nodiscard]] const LuaRef& getReal() const noexcept;

        expected<void, std::string> onMousePositionChange(const glm::vec2& delta, const glm::vec2& absolute) noexcept override;
        expected<void, std::string> onMouseScrollChange(const glm::vec2& delta, const glm::vec2& absolute) noexcept override;
        expected<void, std::string> onMouseButton(MouseButton button, bool down) noexcept override;

      private:
        LuaRef _table;
        static const LuaTableDelegateDefinition _posDelegate;
        static const LuaTableDelegateDefinition _scrollDelegate;
        static const LuaTableDelegateDefinition _buttonDelegate;
    };

    class LuaMouseListenerFilter final : public IMouseListenerFilter
    {
      public:
        LuaMouseListenerFilter(const LuaRef& table) noexcept;
        bool operator()(const IMouseListener& listener) const noexcept override;

      private:
        LuaRef _table;
        entt::id_type _type;
    };

    class LuaMouse final
    {
      public:
        static void bind(lua_State* L);

        static std::optional<MouseButton> readButton(const LuaRef& val);
        static std::optional<MouseInputEvent> readEvent(const LuaRef& val);
        static std::optional<MouseInputDir> readDir(const LuaRef& val);
        static std::optional<MouseAnalog> readAnalog(const LuaRef& val);

      private:
        static bool getButton(const Mouse& mouse, const LuaRef& button);
        static bool getButtonClick(const Mouse& mouse, const LuaRef& button);
        static bool getLeftButton(const Mouse& mouse);
        static bool getMiddleButton(const Mouse& mouse);
        static bool getRightButton(const Mouse& mouse);
        static bool getLeftClick(const Mouse& mouse);
        static bool getMiddleClick(const Mouse& mouse);
        static bool getRightClick(const Mouse& mouse);

        static void addListener(Mouse& mouse, const LuaRef& table);
        static bool removeListener(Mouse& mouse, const LuaRef& table);
    };

    class LuaGamepadListener final : public ITypeGamepadListener<LuaGamepadListener>
    {
      public:
        LuaGamepadListener(const LuaRef& table) noexcept;
        [[nodiscard]] const LuaRef& getReal() const noexcept;

        expected<void, std::string> onGamepadStickChange(uint8_t num, GamepadStick stick, const glm::vec3& delta, const glm::vec3& absolute) noexcept override;
        expected<void, std::string> onGamepadButton(uint8_t num, GamepadButton button, bool down) noexcept override;
        expected<void, std::string> onGamepadConnect(uint8_t num, bool connected) noexcept override;

      private:
        LuaRef _table;
        static const LuaTableDelegateDefinition _stickDelegate;
        static const LuaTableDelegateDefinition _buttonDelegate;
        static const LuaTableDelegateDefinition _connectDelegate;
    };

    class LuaGamepadListenerFilter final : public IGamepadListenerFilter
    {
      public:
        LuaGamepadListenerFilter(const LuaRef& table) noexcept;
        bool operator()(const IGamepadListener& listener) const noexcept override;

      private:
        LuaRef _table;
        entt::id_type _type;
    };

    class LuaGamepad final : IGamepadListener
    {
      public:
        static void bind(lua_State* L);

        static std::optional<GamepadInputEvent> readButtonEvent(const LuaRef& val);
        static std::optional<GamepadStickInputEvent> readStickEvent(const LuaRef& val);
        static std::optional<GamepadButton> readButton(const LuaRef& val);
        static std::optional<GamepadStick> readStick(const LuaRef& val);
        static std::optional<GamepadInputDir> readDir(const LuaRef& val);

      private:
        static void addListener(Gamepad& gamepad, const LuaRef& table);
        static bool removeListener(Gamepad& gamepad, const LuaRef& table);

        static bool getButton(const Gamepad& gamepad, const LuaRef& button);
        static const glm::vec3& getLeftStick(const Gamepad& gamepad);
        static const glm::vec3& getRightStick(const Gamepad& gamepad);
    };

    class LuaInputEventListener final : public ITypeInputEventListener<LuaInputEventListener>
    {
      public:
        LuaInputEventListener(const LuaRef& dlg) noexcept;
        [[nodiscard]] const LuaDelegate& getDelegate() const;

        expected<void, std::string> onInputEvent(const std::string& tag) noexcept override;

      private:
        LuaDelegate _delegate;
    };

    class LuaInputEventListenerFilter final : public IInputEventListenerFilter
    {
      public:
        LuaInputEventListenerFilter(const LuaRef& obj, std::optional<std::string> tag = std::nullopt) noexcept;
        bool operator()(const std::string& tag, const IInputEventListener& listener) const noexcept override;

      private:
        LuaRef _obj;
        entt::id_type _type;
        std::optional<std::string> _tag;
    };

    class LuaInput final
    {
      public:
        static void bind(lua_State* L);

        static std::optional<InputDirType> readDirType(const LuaRef& val);

      private:
        static void addListener(Input& input, const std::string& tag, const LuaRef& ev, const LuaRef& listener);
        static bool removeListener1(Input& input, const std::string& tag, const LuaAnyArg& listener);
        static bool removeListener2(Input& input, const LuaAnyArg& listener);
        static OptionalRef<Gamepad>::std_t getGamepad(Input& input, uint8_t num = 0);

        static bool checkEvent(const Input& input, const LuaRef& val);
        static bool checkEvents(const Input& input, const LuaTableRefArg& evs);
        static float getAxis(const Input& input, const LuaRef& negObj, const LuaRef& posObj);

        static std::optional<InputEvent> readEvent(const LuaRef& val);
        static InputEvents readEvents(const LuaRef& val);
        static std::optional<InputDir> readDir(const LuaRef& val);
        static InputDirs readDirs(const LuaRef& val);
    };
} // namespace darmok