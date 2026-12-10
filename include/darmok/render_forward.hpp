#pragma once

#include <darmok/export.h>
#include <darmok/protobuf/camera.pb.h>
#include <darmok/render_scene.hpp>
#include <memory>

namespace darmok
{
    class Program;
    class Scene;
    class App;
    class MaterialAppComponent;
    class EntityView;

    class DARMOK_EXPORT ForwardRenderer final : public ITypeCameraComponent<ForwardRenderer>
    {
      public:
        using Definition = protobuf::ForwardRenderer;

        static Definition createDefinition() noexcept;

        ForwardRenderer(bool pbr = true, const std::string& name = "Forward") noexcept;
        ~ForwardRenderer() noexcept override;
        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept override;
        expected<void, std::string> load(const Definition& def) noexcept;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept override;
        expected<void, std::string> render() noexcept override;
        expected<void, std::string> render(const std::vector<Entity>& entities, const RenderContext& ctx) noexcept;
        expected<void, std::string> shutdown() noexcept override;

        [[nodiscard]] bgfx::VertexLayout getVertexLayout() const noexcept;

      private:
        bool _pbr = true;
        OptionalRef<Camera> _cam;
        OptionalRef<Scene> _scene;
        OptionalRef<App> _app;
        OptionalRef<MaterialAppComponent> _materials;
        std::shared_ptr<Program> _prog;
        std::optional<bgfx::ViewId> _viewId;
        std::string _name;
    };
} // namespace darmok
