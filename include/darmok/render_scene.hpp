#pragma once

#include <bgfx/bgfx.h>
#include <bx/bx.h>
#include <darmok/asset.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/material.hpp>
#include <darmok/mesh.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/scene.pb.h>
#include <darmok/scene_fwd.hpp>
#include <darmok/viewport.hpp>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

namespace darmok
{
    class Camera;
    class App;
    class Scene;
    class IComponentLoadContext;
    struct CameraRenderContext;

    class DARMOK_EXPORT BX_NO_VTABLE ICameraComponent
    {
      public:
        using RenderContext = CameraRenderContext;
        virtual ~ICameraComponent() = default;
        [[nodiscard]] virtual std::optional<entt::type_info> getCameraComponentType() const noexcept
        {
            return std::nullopt;
        }
        virtual expected<void, std::string> init(Camera& /*cam*/, Scene& /*scene*/, App& /*app*/) noexcept
        {
            return {};
        }
        virtual expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept
        {
            return viewId;
        }
        virtual expected<void, std::string> render() noexcept
        {
            return {};
        }
        virtual expected<void, std::string> update(float /*deltaTime*/) noexcept
        {
            return {};
        }
        virtual expected<void, std::string> shutdown() noexcept
        {
            return {};
        }

        virtual bool shouldEntityBeCulled(Entity /*entity*/)
        {
            return false;
        }
        virtual expected<void, std::string> beforeRenderEntity(Entity /*entity*/, const RenderContext& /*ctx*/) noexcept
        {
            return {};
        }
        virtual expected<void, std::string> beforeRenderLight(const RenderContext& /*ctx*/) noexcept
        {
            return {};
        }
        virtual void beforeRenderSubmit(const RenderContext& ctx) noexcept
        {
        }
        virtual expected<void, std::string> afterRender(const RenderContext& /*ctx*/) noexcept
        {
            return {};
        }
        virtual void onCameraTransformChanged() noexcept
        {
        }
    };

    template <typename T>
    class DARMOK_EXPORT BX_NO_VTABLE ITypeCameraComponent : public ICameraComponent
    {
      public:
        [[nodiscard]] std::optional<entt::type_info> getCameraComponentType() const noexcept override
        {
            return entt::type_id<T>();
        }
    };

    struct Material;
    class Texture;
    class Mesh;
    class Program;

    class DARMOK_EXPORT Renderable final
    {
      public:
        Renderable(const std::shared_ptr<Mesh>& mesh = nullptr, const std::shared_ptr<Material>& material = nullptr) noexcept;
        Renderable(const std::shared_ptr<Mesh>& mesh, const std::shared_ptr<Texture>& texture) noexcept;
        Renderable(const std::shared_ptr<Mesh>& mesh, const Color& color) noexcept;
        Renderable(const std::shared_ptr<Material>& material) noexcept;
        [[nodiscard]] std::shared_ptr<Mesh> getMesh() const noexcept;
        Renderable& setMesh(const std::shared_ptr<Mesh>& mesh) noexcept;
        [[nodiscard]] std::shared_ptr<Material> getMaterial() const noexcept;
        Renderable& setMaterial(const std::shared_ptr<Material>& material) noexcept;
        [[nodiscard]] bool isEnabled() const noexcept;
        Renderable& setEnabled(bool enabled) noexcept;

        [[nodiscard]] bool valid() const noexcept;
        expected<void, std::string> render(bgfx::Encoder& encoder) const noexcept;

        using Definition = protobuf::Renderable;

        expected<void, std::string> load(const Definition& def, IComponentLoadContext& ctxt) noexcept;
        static Definition createDefinition() noexcept;

      private:
        bool _enabled;
        std::shared_ptr<Mesh> _mesh;
        std::shared_ptr<Material> _material;
    };
} // namespace darmok
