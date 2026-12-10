#pragma once

#include <darmok/export.h>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/camera.pb.h>
#include <darmok/scene.hpp>
#include <memory>
#include <vector>

namespace darmok
{
    class Mesh;

    struct AnimationFrame final
    {
        std::shared_ptr<Mesh> mesh;
        float duration;
    };

    class Renderable;

    class DARMOK_EXPORT FrameAnimation final
    {
      public:
        FrameAnimation(std::vector<AnimationFrame> frames, OptionalRef<Renderable> renderable = nullptr) noexcept;
        void setFrames(const std::vector<AnimationFrame>& frames) noexcept;
        void setRenderable(Renderable& renderable) noexcept;

        [[nodiscard]] const std::vector<AnimationFrame>& getFrames() const noexcept;
        [[nodiscard]] OptionalRef<const AnimationFrame> getCurrentFrame() const noexcept;

        void update(float deltaTime) noexcept;

      private:
        std::vector<AnimationFrame> _frames;
        size_t _currentFrame{0};
        float _timeSinceLastFrame{0.F};
        OptionalRef<Renderable> _renderable;
    };

    class DARMOK_EXPORT FrameAnimationUpdater final : public ITypeSceneComponent<FrameAnimationUpdater>
    {
      public:
        using Definition = protobuf::FrameAnimationUpdater;

        FrameAnimationUpdater() = default;
        expected<void, std::string> init(Scene& scene, App& app) noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;

        static Definition createDefinition() noexcept;
        expected<void, std::string> load(const Definition& def) noexcept;

      private:
        OptionalRef<Scene> _scene;
    };
} // namespace darmok