#pragma once

#include <darmok-editor/app.hpp>
#include <darmok-editor/editor.hpp>
#include <darmok-editor/scene_view.hpp>
#include <darmok/light.hpp>

namespace darmok::editor
{
    class LightEditorAppComponent final : public IEditorAppComponent
    {
      public:
        expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept override;
        expected<void, std::string> init(EditorApp& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;

      private:
        OptionalRef<EditorApp> _app;
    };

    class PointLightInspectorEditor final : public EntityComponentObjectEditor<PointLight>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(PointLight::Definition& light) noexcept override;
    };

    class DirectionalLightInspectorEditor final : public EntityComponentObjectEditor<DirectionalLight>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(DirectionalLight::Definition& light) noexcept override;
    };

    class SpotLightInspectorEditor final : public EntityComponentObjectEditor<SpotLight>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(SpotLight::Definition& light) noexcept override;
    };

    class AmbientLightInspectorEditor final : public EntityComponentObjectEditor<AmbientLight>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(AmbientLight::Definition& light) noexcept override;
    };

    class LightGizmo final : public ISceneGizmo
    {
    public:
        expected<void, std::string> init(Camera& cam, Scene& scene, ISceneGizmoDelegate& delegate) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> render(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept override;
    private:
        OptionalRef<ISceneGizmoDelegate> _delegate;
        OptionalRef<Scene> _scene;

        expected<void, std::string> renderMeshData(Entity entity, const MeshData& data, const Color& color, const glm::mat4& transform) noexcept;
    };
}
