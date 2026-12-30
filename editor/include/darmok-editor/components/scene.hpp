#pragma once

#include <darmok-editor/app.hpp>
#include <darmok-editor/editor.hpp>
#include <darmok-editor/components/camera.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/scene.hpp>
#include <darmok/freelook.hpp>
#include <darmok/anim.hpp>

struct aiScene;

namespace darmok::editor
{
    class SceneEditorAppComponent final : public IEditorAppComponent
    {
      public:
        expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept override;
        expected<void, std::string> init(EditorApp& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;

      private:
        OptionalRef<EditorApp> _app;
    };

    struct SceneFileInput
    {
        std::filesystem::path path;
        std::shared_ptr<aiScene> scene;

        SceneFileInput(const std::string& label = "Load Scene from file") noexcept;
        expected<bool, std::string> draw(IObjectEditorDelegate& app) noexcept;

      private:
        std::string _label;
    };

    class SceneInspectorEditor final : public ObjectEditor<Scene::Definition>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Scene::Definition& scene) noexcept override;
    protected:
        RenderResult afterRender(Scene::Definition& scene, const RenderOptions& options, bool changed) noexcept override;
    private:
        bool _reload = false;
        SceneFileInput _fileInput;
        CameraInspectorEditor _cameraEditor;

        RenderResult renderEditorCamera() noexcept;
        RenderResult renderEditorCameraTransform(Camera& cam) noexcept;
        RenderResult renderEditorCameraComponents() noexcept;
    };

    class FreelookControllerInspectorEditor final : public SceneComponentObjectEditor<FreelookController>
    {
      public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(FreelookController::Definition& def) noexcept override;
    };

    class FrameAnimationUpdaterInspectorEditor final : public SceneComponentObjectEditor<FrameAnimationUpdater>
    {
      public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(FrameAnimationUpdater::Definition& def) noexcept override;
    };
}
