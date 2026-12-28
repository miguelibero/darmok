#pragma once

#include <darmok-editor/app.hpp>
#include <darmok-editor/editor.hpp>

#include <darmok/camera.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/render_deferred.hpp>
#include <darmok/environment.hpp>
#include <darmok/shadow.hpp>
#include <darmok/culling.hpp>
#include <darmok/light.hpp>

namespace darmok::editor
{
    class CameraEditorAppComponent final : public IEditorAppComponent
    {
    public:
        expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept override;
        expected<void, std::string> renderContextMenu(EntityId entityId) noexcept override;
        expected<void, std::string> init(EditorApp& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;

    private:
        OptionalRef<EditorApp> _app;
    };

    class CameraInspectorEditor final : public EntityComponentObjectEditor<Camera>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Camera::Definition& cam) noexcept override;
        RenderResult renderCamera(Camera::Definition& cam, bool withComponents = true) noexcept;
    };

    class ForwardRendererInspectorEditor final : public CameraComponentObjectEditor<ForwardRenderer>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(ForwardRenderer::Definition& def) noexcept override;
    };

    class DeferredRendererInspectorEditor final : public CameraComponentObjectEditor<DeferredRenderer>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(DeferredRenderer::Definition& def) noexcept override;
    };

    class SkyboxRendererInspectorEditor final : public CameraComponentObjectEditor<SkyboxRenderer>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(SkyboxRenderer::Definition& def) noexcept override;
    };

    class GridRendererInspectorEditor final : public CameraComponentObjectEditor<GridRenderer>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(GridRenderer::Definition& def) noexcept override;
    };

    class ShadowRendererInspectorEditor final : public CameraComponentObjectEditor<ShadowRenderer>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(ShadowRenderer::Definition& def) noexcept override;
    };

    class ShadowDebugRendererInspectorEditor final : public CameraComponentObjectEditor<ShadowDebugRenderer>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(ShadowDebugRenderer::Definition& def) noexcept override;
    };

    class FrustumCullerInspectorEditor final : public CameraComponentObjectEditor<FrustumCuller>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(FrustumCuller::Definition& def) noexcept override;
    };

    class OcclusionCullerInspectorEditor final : public CameraComponentObjectEditor<OcclusionCuller>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(OcclusionCuller::Definition& def) noexcept override;
    };

    class CullingDebugRendererInspectorEditor final : public CameraComponentObjectEditor<CullingDebugRenderer>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(CullingDebugRenderer::Definition& def) noexcept override;
    };

    class LightingRenderComponentInspectorEditor final : public CameraComponentObjectEditor<LightingRenderComponent>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(LightingRenderComponent::Definition& def) noexcept override;
    };
}
