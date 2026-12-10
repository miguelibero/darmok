#pragma once

#ifdef _DEBUG

#include <memory>
#include <optional>
#include <unordered_set>

#include <darmok/export.h>
#include <darmok/input.hpp>
#include <darmok/protobuf/physics3d.pb.h>
#include <darmok/render_scene.hpp>

namespace darmok
{
    class Camera;
    class IFont;
    class Program;
    using ProgramDefines = std::unordered_set<std::string>;
} // namespace darmok

namespace darmok::physics3d
{
    class PhysicsDebugRendererImpl;
    class PhysicsSystem;

    class DARMOK_EXPORT PhysicsDebugRenderer : public ITypeCameraComponent<PhysicsDebugRenderer>
    {
      public:
        using Definition = protobuf::PhysicsDebugRenderer;
        PhysicsDebugRenderer(const Definition& def = createDefinition()) noexcept;
        ~PhysicsDebugRenderer() noexcept override;
        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> afterRender(const RenderContext& ctx) noexcept override;

        [[nodiscard]] bool isEnabled() const noexcept;
        PhysicsDebugRenderer& setEnabled(bool enabled) noexcept;

        static Definition createDefinition() noexcept;
        expected<void, std::string> load(const Definition& def, IComponentLoadContext& context) noexcept;

      private:
        std::unique_ptr<PhysicsDebugRendererImpl> _impl;
    };
} // namespace darmok::physics3d

#endif
