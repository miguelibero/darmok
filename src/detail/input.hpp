#pragma once

#include <darmok/collection.hpp>
#include <darmok/input.hpp>

#include <array>
#include <string>

namespace darmok
{
#pragma region Keyboard

    class KeyboardImpl final
    {
      public:
        KeyboardImpl() noexcept;
        KeyboardImpl(const KeyboardImpl& other) = delete;
        KeyboardImpl(KeyboardImpl&& other) = delete;

        void shutdown() noexcept;
        void afterUpdate() noexcept;

        [[nodiscard]] bool getKey(KeyboardKey key) const noexcept;
        [[nodiscard]] bool getModifier(KeyboardModifier mod) const noexcept;
        [[nodiscard]] const KeyboardKeys& getKeys() const noexcept;
        [[nodiscard]] const KeyboardModifiers& getModifiers() const noexcept;
        [[nodiscard]] std::u32string_view getUpdateChars() const noexcept;

        void addListener(IKeyboardListener& listener) noexcept;
        void addListener(std::unique_ptr<IKeyboardListener> listener) noexcept;
        bool removeListener(const IKeyboardListener& listener) noexcept;
        size_t removeListeners(const IKeyboardListenerFilter& filter) noexcept;

        void flush() noexcept;
        void reset() noexcept;
        expected<void, std::string> setKey(KeyboardKey key, const KeyboardModifiers& modifiers, bool down) noexcept;
        expected<void, std::string> pushChar(char32_t data) noexcept;

        static char keyToAscii(KeyboardKey key, bool upper = false) noexcept;

        static std::string_view getKeyName(KeyboardKey key) noexcept;
        static std::string_view getModifierName(KeyboardModifier mod) noexcept;

        static std::optional<KeyboardKey> readKey(std::string_view name) noexcept;
        static std::optional<KeyboardModifier> readModifier(std::string_view name) noexcept;
        static expected<KeyboardInputEvent, std::string> readEvent(std::string_view name) noexcept;

        static KeyboardModifiers convertModifiers(const google::protobuf::RepeatedField<int>& field) noexcept;

      private:
        char32_t popChar() noexcept;

        KeyboardKeys _keys;
        std::u32string _updateChars;
        KeyboardModifiers _modifiers;
        std::array<char32_t, 256> _chars{};
        size_t _charsRead{0};
        size_t _charsWrite{0};
        OwnRefCollection<IKeyboardListener> _listeners;

        static const std::string _keyPrefix;
        static const std::string _modPrefix;
    };

#pragma endregion Keyboard

#pragma region Mouse

    class MouseImpl final
    {
      public:
        MouseImpl() noexcept;
        MouseImpl(const MouseImpl& other) = delete;
        MouseImpl(MouseImpl&& other) = delete;

        void shutdown() noexcept;
        void afterUpdate(float deltaTime) noexcept;

        [[nodiscard]] bool getButton(MouseButton button) const noexcept;
        [[nodiscard]] bool getButtonClick(MouseButton button) const noexcept;
        [[nodiscard]] bool getActive() const noexcept;
        [[nodiscard]] const glm::vec2& getPosition() const noexcept;
        [[nodiscard]] const glm::vec2& getVelocity() const noexcept;
        [[nodiscard]] const glm::vec2& getScroll() const noexcept;
        [[nodiscard]] const MouseButtons& getButtons() const noexcept;

        void addListener(IMouseListener& listener) noexcept;
        void addListener(std::unique_ptr<IMouseListener> listener) noexcept;
        bool removeListener(const IMouseListener& listener) noexcept;
        size_t removeListeners(const IMouseListenerFilter& filter) noexcept;

        expected<void, std::string> setActive(bool active) noexcept;
        expected<void, std::string> setPosition(const glm::vec2& pos) noexcept;
        expected<void, std::string> setScroll(const glm::vec2& scroll) noexcept;
        expected<void, std::string> setButton(MouseButton button, bool down) noexcept;

        static std::string_view getButtonName(MouseButton button) noexcept;
        static std::optional<MouseButton> readButton(std::string_view name) noexcept;
        static std::string_view getAnalogName(MouseAnalog analog) noexcept;
        static std::optional<MouseAnalog> readAnalog(std::string_view name) noexcept;
        static expected<MouseInputEvent, std::string> readEvent(std::string_view name) noexcept;
        static expected<MouseInputDir, std::string> readDir(std::string_view name) noexcept;

      private:
        glm::vec2 _position;
        glm::vec2 _lastPosition;
        float _lastPositionTimePassed{0};
        glm::vec2 _velocity;
        glm::vec2 _scroll;

        MouseButtons _buttons;
        std::unordered_map<MouseButton, glm::vec2> _pressPositions;
        std::unordered_set<MouseButton> _clicks;
        static constexpr float _clickMaxDistance = 4.F;
        bool _active{false};
        bool _hasBeenInactive{true};
        OwnRefCollection<IMouseListener> _listeners;

        static const std::string _buttonPrefix;
        static const std::string _analogPrefix;
    };

#pragma endregion Mouse

#pragma region Gamepad

    class GamepadImpl final
    {
      public:
        GamepadImpl(uint32_t num) noexcept;
        GamepadImpl(const GamepadImpl& other) = delete;
        GamepadImpl(GamepadImpl&& other) = delete;

        void shutdown() noexcept;

        [[nodiscard]] const glm::vec3& getStick(GamepadStick stick) const noexcept;
        [[nodiscard]] const GamepadSticks& getSticks() const noexcept;
        [[nodiscard]] bool getStickDir(GamepadStick stick, InputDirType dir) const noexcept;
        [[nodiscard]] bool getButton(GamepadButton button) const noexcept;
        [[nodiscard]] const GamepadButtons& getButtons() const noexcept;
        [[nodiscard]] bool isConnected() const noexcept;

        void addListener(IGamepadListener& listener) noexcept;
        void addListener(std::unique_ptr<IGamepadListener> listener) noexcept;
        bool removeListener(const IGamepadListener& listener) noexcept;
        size_t removeListeners(const IGamepadListenerFilter& filter) noexcept;

        expected<void, std::string> setConnected(bool value) noexcept;
        expected<void, std::string> setStick(GamepadStick stick, const glm::vec3& value) noexcept;
        expected<void, std::string> setButton(GamepadButton button, bool down) noexcept;

        static std::optional<GamepadButton> readButton(std::string_view name) noexcept;
        static std::string_view getButtonName(GamepadButton button) noexcept;
        static std::optional<GamepadStick> readStick(std::string_view name) noexcept;
        static std::string_view getStickName(GamepadStick stick) noexcept;

        static std::optional<uint32_t> readNum(std::string_view name) noexcept;
        static expected<GamepadInputEvent, std::string> readEvent(std::string_view name) noexcept;
        static expected<GamepadStickInputEvent, std::string> readStickEvent(std::string_view name) noexcept;
        static expected<GamepadInputDir, std::string> readDir(std::string_view name) noexcept;

      private:
        uint32_t _num;
        bool _connected{false};
        GamepadButtons _buttons;
        GamepadSticks _sticks;
        OwnRefCollection<IGamepadListener> _listeners;
        std::unordered_map<GamepadStick, std::unordered_map<InputDirType, bool>> _stickDirs;
        static const float _stickThreshold;

        static const std::string _buttonPrefix;
        static const std::string _stickPrefix;

        void clear() noexcept;
    };

#pragma endregion Gamepad

#pragma region Input

    class InputImpl final : public ITypeKeyboardListener<InputImpl>, public ITypeMouseListener<InputImpl>, public ITypeGamepadListener<InputImpl>
    {
      public:
        InputImpl(Input& input) noexcept;
        InputImpl(const InputImpl& other) = delete;
        InputImpl(InputImpl&& other) = delete;

        void shutdown() noexcept;

        Keyboard& getKeyboard() noexcept;
        Mouse& getMouse() noexcept;
        [[nodiscard]] const Keyboard& getKeyboard() const noexcept;
        [[nodiscard]] const Mouse& getMouse() const noexcept;

        [[nodiscard]] std::vector<uint32_t> getGamepadNums() const noexcept;
        Gamepad& getGamepad(uint32_t num) noexcept;
        OptionalRef<Gamepad> getConnectedGamepad() noexcept;
        [[nodiscard]] OptionalRef<const Gamepad> getGamepad(uint32_t num) const noexcept;
        [[nodiscard]] OptionalRef<const Gamepad> getConnectedGamepad() const noexcept;

        void addListener(const std::string& tag, const InputEvents& evs, IInputEventListener& listener) noexcept;
        void addListener(const std::string& tag, const InputEvents& evs, std::unique_ptr<IInputEventListener>&& listener) noexcept;
        bool removeListener(const std::string& tag, const IInputEventListener& listener) noexcept;
        bool removeListener(const IInputEventListener& listener) noexcept;
        size_t removeListeners(const IInputEventListenerFilter& filter) noexcept;

        [[nodiscard]] bool checkEvent(const InputEvent& ev) const noexcept;
        [[nodiscard]] bool checkEvents(const InputEvents& evs) const noexcept;

        using Sensitivity = InputSensitivity;
        using Dirs = InputDirs;
        using Dir = InputDir;
        [[nodiscard]] float getAxis(const Dirs& neg, const Dirs& pos, const Sensitivity& sensi) const noexcept;

        void afterUpdate(float deltaTime) noexcept;

        expected<void, std::string> onKeyboardKey(KeyboardKey key, const KeyboardModifiers& modifiers, bool down) noexcept override;
        expected<void, std::string> onMouseButton(MouseButton button, bool down) noexcept override;
        expected<void, std::string> onGamepadButton(uint8_t num, GamepadButton button, bool down) noexcept override;
        expected<void, std::string> onGamepadStickDir(uint8_t num, GamepadStick stick, InputDirType dir, bool active) noexcept override;

        static std::optional<InputDirType> readDirType(std::string_view name) noexcept;
        static std::string_view getDirTypeName(InputDirType type) noexcept;
        static expected<InputEvent, std::string> readEvent(std::string_view name) noexcept;
        static expected<InputDir, std::string> readDir(std::string_view name) noexcept;
        static float getDir(const glm::vec2& vec, InputDirType dir) noexcept;

      private:
        Input& _input;
        Keyboard _keyboard;
        Mouse _mouse;
        Gamepads _gamepads;
        static const std::string _keyboardPrefix;
        static const std::string _mousePrefix;
        static const std::string _gamepadPrefix;
        static const std::string _gamepadStickPrefix;
        static const float _mouseVelocityDirFactor;
        static const float _mouseScrollDirFactor;

        struct ListenerData final
        {
            std::string tag;
            InputEvents events;
            std::reference_wrapper<IInputEventListener> listener;
            std::unique_ptr<IInputEventListener> listenerPointer;
        };

        std::vector<ListenerData> _listeners;

        static const std::string _dirTypePrefix;

        [[nodiscard]] float getDir(const Dir& dir, const Sensitivity& sensi) const noexcept;
    };

#pragma endregion Input

} // namespace darmok
