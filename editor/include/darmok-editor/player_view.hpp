#pragma once
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/render_chain.hpp>
#include <memory>
#include <string>

namespace darmok
{
    class App;
    class Scene;
    class Camera;
}

namespace darmok::editor
{
    class EditorApp;

    class IEditorPlayerDelegate
    {
      public:
        virtual ~IEditorPlayerDelegate() = default;
        virtual void requestRenderReset() noexcept = 0;
        virtual void onPlayerPlayed(Scene& scene) noexcept = 0;
        virtual void onPlayerStopped(Scene& scene) noexcept = 0;
    };

    class EditorPlayerView final
    {
    public:
        EditorPlayerView(IEditorPlayerDelegate& delegate) noexcept;
        expected<void, std::string> init(std::shared_ptr<Scene> scene) noexcept;
        expected<void, std::string> shutdown() noexcept;
        expected<void, std::string> beforeRender() noexcept;
        expected<void, std::string> render() noexcept;
        expected<void, std::string> update(float deltaTime) noexcept;

        static const std::string& getWindowName() noexcept;
        std::optional<bool> getPlaybackChange() const noexcept;
        expected<void, std::string> play() noexcept;
        expected<void, std::string> stop() noexcept;
        void pause() noexcept;
        bool isPlaying() const noexcept;
        bool isPaused() const noexcept;

    private:
        IEditorPlayerDelegate& _delegate;
        size_t _camIndex = 0;
        std::shared_ptr<Scene> _scene;
        OptionalRef<Camera> _cam;
        bool _playing;
        std::optional<bool> _playbackChange;

        static const std::string _windowName;

        expected<void, std::string> updateSize(const glm::uvec2& size) noexcept;
    };
}
