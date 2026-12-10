#pragma once

#include <darmok/export.h>
#include <darmok/optional_ref.hpp>
#include <darmok/program_core.hpp>
#include <darmok/protobuf/camera.pb.h>
#include <darmok/render_chain.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/texture.hpp>
#include <darmok/uniform.hpp>

#include <bgfx/bgfx.h>
#include <memory>
#include <optional>
#include <vector>

namespace darmok
{
    class Camera;
    class Scene;
    class App;
    class Program;
    class Mesh;
    class DeferredRenderer;

    struct DARMOK_EXPORT DeferredGeoBuffer final
    {
        DeferredGeoBuffer(
            Texture albedoMetallicTex,
            Texture normalRoughnessOcclusionTex,
            Texture emissiveTex,
            Texture depthTex) noexcept;

        static expected<DeferredGeoBuffer, std::string> load(const glm::uvec2& size) noexcept;
        void configureGeoView(bgfx::ViewId viewId) const noexcept;
        expected<void, std::string> beforeRenderLight(bgfx::Encoder& encoder) const noexcept;
        void beforeRenderTransparent(bgfx::Encoder& encoder) const noexcept;
        glm::uvec2 getSize() const noexcept;

      private:
        Texture _albedoMetallicTex;
        Texture _normalRoughnessOcclusionTex;
        Texture _emissiveTex;
        Texture _depthTex;
        FrameBufferOwnedHandle _handle;

        UniformHandle _albedoMetallicUniform;
        UniformHandle _normalRoughnessOcclusionUniform;
        UniformHandle _emissiveUniform;
        UniformHandle _depthUniform;
        UniformHandle _sceneDepthUniform;
    };

    class DARMOK_EXPORT DeferredRenderer final : public ITypeCameraComponent<DeferredRenderer>
    {
      public:
        using Definition = protobuf::DeferredRenderer;

        DeferredRenderer(bool pbr = true) noexcept;

        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept override;
        expected<void, std::string> load(const Definition& def) noexcept;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept override;
        expected<void, std::string> render() noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;

        static Definition createDefinition() noexcept;

        bgfx::VertexLayout getVertexLayout() const noexcept;

      private:
        OptionalRef<Camera> _cam;
        OptionalRef<Scene> _scene;
        OptionalRef<App> _app;
        OptionalRef<MaterialAppComponent> _materials;
        ForwardRenderer _transparentRenderer;

        bool _pbr = true;
        std::optional<Program> _geoProg;
        std::optional<Program> _lightProg;

        std::optional<bgfx::ViewId> _viewId;
        std::optional<DeferredGeoBuffer> _gbuffer;

        std::optional<Mesh> _screenMesh;
        bool _inTransparentPass = false;

        struct GeoPassOutput final
        {
            std::vector<Entity> transparentEntities;
        };

        expected<void, std::string> recreateGeoBuffer() noexcept;
        expected<GeoPassOutput, std::string> renderGeometry(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept;
        expected<void, std::string> renderLight(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept;
        expected<void, std::string> renderTransparent(bgfx::ViewId viewId, bgfx::Encoder& encoder,
                                                      const std::vector<Entity>& entities) noexcept;

        void beforeRenderSubmit(const RenderContext& ctx) noexcept override;
    };
} // namespace darmok
