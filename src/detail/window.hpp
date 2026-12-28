#pragma once

#include <darmok/collection.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/task.hpp>
#include <darmok/window.hpp>
#include <unordered_set>

namespace darmok
{
    class Platform;

    class WindowImpl final
    {
      public:
        WindowImpl(Platform& plat) noexcept;
        WindowImpl(const WindowImpl& other) = delete;
        WindowImpl(WindowImpl&& other) = delete;

        void shutdown() noexcept;

        expected<void, std::string> setSize(const glm::uvec2& size) noexcept;
        expected<void, std::string> setPixelSize(const glm::uvec2& size) noexcept;
        expected<void, std::string> setPhase(WindowPhase phase) noexcept;
        expected<void, std::string> setVideoMode(const VideoMode& mode) noexcept;
        expected<void, std::string> setCursorMode(WindowCursorMode mode) noexcept;
        expected<void, std::string> setVideoModeInfo(const VideoModeInfo& info) noexcept;
        expected<void, std::string> setTitle(const std::string& title) noexcept;
        expected<void, std::string> onError(const std::string& error) noexcept;

        [[nodiscard]] const glm::uvec2& getSize() const noexcept;
        [[nodiscard]] const glm::uvec2& getPixelSize() const noexcept;
        [[nodiscard]] const VideoMode& getVideoMode() const noexcept;
        [[nodiscard]] const VideoModeInfo& getVideoModeInfo() const noexcept;
        [[nodiscard]] WindowCursorMode getCursorMode() const noexcept;
        [[nodiscard]] WindowPhase getPhase() const noexcept;
        [[nodiscard]] const std::string& getTitle() const noexcept;

        void requestTitle(const std::string& title) noexcept;
        void requestVideoModeInfo() noexcept;
        void requestVideoMode(const VideoMode& mode) noexcept;
        void requestCursorMode(WindowCursorMode mode) noexcept;
        void requestDestruction() noexcept;
        Task<expected<FileDialogResult, std::string>> openFileDialog(std::stop_token stop, FileDialogOptions options) noexcept;
        void openUrl(const std::string& title) noexcept;
        void setClipboardText(const std::string& text) noexcept;
        [[nodiscard]] std::string getClipboardText() noexcept;

        [[nodiscard]] glm::vec2 screenToWindowPoint(const glm::vec2& point) const noexcept;
        [[nodiscard]] glm::vec2 windowToScreenPoint(const glm::vec2& point) const noexcept;
        [[nodiscard]] glm::vec2 windowToScreenDelta(const glm::vec2& delta) const noexcept;
        [[nodiscard]] glm::vec2 screenToWindowDelta(const glm::vec2& delta) const noexcept;
        [[nodiscard]] glm::vec2 getFramebufferScale() const noexcept;

        void addListener(std::unique_ptr<IWindowListener> listener) noexcept;
        void addListener(IWindowListener& listener) noexcept;
        bool removeListener(const IWindowListener& listener) noexcept;
        size_t removeListeners(const IWindowListenerFilter& filter) noexcept;

      private:
        glm::uvec2 _size;
        glm::uvec2 _pixelSize;
        WindowPhase _phase{WindowPhase::Unknown};
        VideoMode _videoMode;
        VideoModeInfo _videoModeInfo;
        WindowCursorMode _cursorMode{WindowCursorMode::Normal};
        std::string _title;
        OwnRefCollection<IWindowListener> _listeners;
        Platform& _plat;
    };

} // namespace darmok
