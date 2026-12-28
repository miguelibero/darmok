#pragma once

#include <bgfx/bgfx.h>
#include <darmok/input.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/texture.hpp>
#include <darmok/uniform.hpp>
#include <imgui.h>
#include <memory>
#include <unordered_map>

namespace darmok
{
    class App;
    class IImguiRenderer;
    class Program;

    class ImguiRenderPass final
    {
      public:
        ImguiRenderPass(IImguiRenderer& renderer, ImGuiContext* imgui) noexcept;
        expected<void, std::string> init() noexcept;
        bgfx::ViewId renderReset(bgfx::ViewId viewId) noexcept;
        expected<void, std::string> render() noexcept;
        expected<void, std::string> updateFonts() noexcept;

      private:
        IImguiRenderer& _renderer;
        ImGuiContext* _imgui;
        std::optional<bgfx::ViewId> _viewId;
        std::unique_ptr<Texture> _fontsTexture;
        std::unique_ptr<Program> _program;
        UniformHandle _lodEnabledUniform;
        UniformHandle _textureUniform;

        void beginFrame() const noexcept;
        expected<void, std::string> render(bgfx::Encoder& encoder, ImDrawData* drawData) const noexcept;
        expected<void, std::string> endFrame(bgfx::Encoder& encoder) const noexcept;
    };

    class ImguiAppComponentImpl final
    {
      public:
        ImguiAppComponentImpl(IImguiRenderer& renderer, float fontSize = 18.0F);
        ~ImguiAppComponentImpl() noexcept;

        expected<void, std::string> init(App& app) noexcept;
        expected<void, std::string> shutdown() noexcept;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept;
        expected<void, std::string> render() noexcept;
        expected<void, std::string> update(float dt) noexcept;
        ImGuiContext* getContext() noexcept;

        [[nodiscard]] bool getInputEnabled() const noexcept;
        void setInputEnabled(bool enabled) noexcept;

        expected<void, std::string> updateFonts() noexcept;

      private:
        IImguiRenderer& _renderer;
        OptionalRef<App> _app;
        ImGuiContext* _imgui{nullptr};
        std::string _clipboardText;

        bool _inputEnabled{true};
        std::optional<ImguiRenderPass> _renderPass;

        using KeyboardMap = std::unordered_map<KeyboardKey, ImGuiKey>;
        using GamepadMap = std::unordered_map<GamepadButton, ImGuiKey>;

        static const KeyboardMap& getKeyboardMap() noexcept;
        static const GamepadMap& getGamepadMap() noexcept;

        static const char* getClipboardText(ImGuiContext* ctx) noexcept;
        static void setClipboardText(ImGuiContext* ctx, const char* text) noexcept;

        static void* memAlloc(size_t size, void* userData) noexcept;
        static void memFree(void* ptr, void* userData) noexcept;

        static inline bool checkAvailTransientBuffers(uint32_t numVertices, const bgfx::VertexLayout& layout, uint32_t numIndices) noexcept;

        void updateInput(float dt) noexcept;
    };

} // namespace darmok