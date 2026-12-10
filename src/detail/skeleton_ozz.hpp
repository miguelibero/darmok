#pragma once

#include <darmok/collection.hpp>
#include <darmok/data.hpp>
#include <darmok/skeleton.hpp>
#include <memory>
#include <ozz/animation/runtime/animation.h>
#include <ozz/animation/runtime/blending_job.h>
#include <ozz/animation/runtime/sampling_job.h>
#include <ozz/animation/runtime/skeleton.h>
#include <ozz/base/containers/vector.h>
#include <ozz/base/io/stream.h>
#include <ozz/base/maths/soa_transform.h>
#include <ozz/base/maths/vec_float.h>
#include <vector>

namespace darmok
{
    class SkeletonImpl final
    {
      public:
        SkeletonImpl(ozz::animation::Skeleton skel) noexcept;
        ozz::animation::Skeleton& getOzz() noexcept;
        [[nodiscard]] const ozz::animation::Skeleton& getOzz() const noexcept;

      private:
        ozz::animation::Skeleton _skel;
    };

    class SkeletalAnimationImpl final
    {
      public:
        SkeletalAnimationImpl(ozz::animation::Animation anim) noexcept;
        ozz::animation::Animation& getOzz() noexcept;
        [[nodiscard]] const ozz::animation::Animation& getOzz() const noexcept;
        [[nodiscard]] float getDuration() const noexcept;

      private:
        ozz::animation::Animation _anim;
    };

    class DataOzzStream : public ozz::io::Stream
    {
      public:
        DataOzzStream(const DataView& data) noexcept;
        [[nodiscard]] bool opened() const noexcept override;
        size_t Read(void* buffer, size_t size) noexcept override;
        size_t Write(const void* buffer, size_t size) noexcept override;
        int Seek(int offset, Origin origin) noexcept override;
        [[nodiscard]] int Tell() const noexcept override;
        [[nodiscard]] size_t Size() const noexcept override;

      private:
        size_t _pos{0};
        DataView _data;
    };

    class BX_NO_VTABLE ISkeletalAnimationProvider
    {
      public:
        virtual ~ISkeletalAnimationProvider() = default;
        virtual std::shared_ptr<SkeletalAnimation> getAnimation(std::string_view name) = 0;
    };

    class OzzSkeletalAnimatorAnimationState final
    {
      public:
        using Definition = protobuf::SkeletalAnimatorAnimation;
        OzzSkeletalAnimatorAnimationState(const ozz::animation::Skeleton& skel, const Definition& def, const std::shared_ptr<SkeletalAnimation>& anim);
        OzzSkeletalAnimatorAnimationState(OzzSkeletalAnimatorAnimationState&& other) noexcept;

        static std::optional<OzzSkeletalAnimatorAnimationState> create(const ozz::animation::Skeleton& skel, const Definition& def, ISkeletalAnimationProvider& anims);

        expected<void, std::string> update(float deltaTime) noexcept;
        bool hasLooped() const noexcept;
        bool hasFinished() const noexcept;
        float getDuration() const noexcept;
        float getNormalizedTime() const noexcept;
        void setNormalizedTime(float normalizedTime) noexcept;
        const ozz::vector<ozz::math::SoaTransform>& getLocals() const noexcept;
        glm::vec2 getBlendPosition() const noexcept;

      private:
        Definition _def;
        std::shared_ptr<SkeletalAnimation> _animation;
        float _normalizedTime{0.F};
        bool _looped{false};
        ozz::animation::SamplingJob::Context _sampling;
        ozz::vector<ozz::math::SoaTransform> _locals;

        ozz::animation::Animation& getOzz() const noexcept;
    };

    class OzzSkeletalAnimatorState final : public ISkeletalAnimatorState
    {
      public:
        using AnimationState = OzzSkeletalAnimatorAnimationState;

        OzzSkeletalAnimatorState(const ozz::animation::Skeleton& skel, const Definition& def, std::vector<AnimationState> states) noexcept;

        static std::optional<OzzSkeletalAnimatorState> create(const ozz::animation::Skeleton& skel, const Definition& def, ISkeletalAnimationProvider& animations) noexcept;

        expected<void, std::string> update(float deltaTime, const glm::vec2& blendPosition) noexcept;
        std::string_view getName() const noexcept override;
        const ozz::vector<ozz::math::SoaTransform>& getLocals() const noexcept;
        float getNormalizedTime() const noexcept override;
        float getDuration() const noexcept override;
        bool hasLooped() const noexcept;
        bool hasFinished() const noexcept;
        const std::string& getNextState() const noexcept;
        void setSpeed(float speed) noexcept;
        void afterFinished() noexcept;

      private:
        glm::vec2 getBlendedPosition(float f) const noexcept;
        float calcDuration() const noexcept;

        Definition _def;
        std::vector<AnimationState> _animationStates;
        ozz::vector<ozz::math::SoaTransform> _locals;
        ozz::vector<ozz::animation::BlendingJob::Layer> _layers;
        glm::vec2 _blendPos;
        glm::vec2 _oldBlendPos;
        float _normalizedTweenTime{0.F};
        float _normalizedTime{0.F};
        bool _looped{false};
        float _duration{0};
        float _speed;
    };

    class OzzSkeletalAnimatorTransition final : public ISkeletalAnimatorTransition
    {
      public:
        using State = OzzSkeletalAnimatorState;

        OzzSkeletalAnimatorTransition(const Definition& def, State currentState, State previousState) noexcept;
        expected<void, std::string> update(float deltaTime, const glm::vec2& blendPosition) noexcept;
        float getDuration() const noexcept override;
        float getNormalizedTime() const noexcept override;
        void setNormalizedTime(float normalizedTime) noexcept;
        bool hasFinished() const noexcept;
        State finish() noexcept;

        const ozz::vector<ozz::math::SoaTransform>& getLocals() const noexcept;

        const State& getCurrentOzzState() const noexcept;
        const State& getPreviousOzzState() const noexcept;
        State& getCurrentOzzState() noexcept;
        State& getPreviousOzzState() noexcept;

        const ISkeletalAnimatorState& getCurrentState() const noexcept override;
        const ISkeletalAnimatorState& getPreviousState() const noexcept override;
        ISkeletalAnimatorState& getCurrentState() noexcept;
        ISkeletalAnimatorState& getPreviousState() noexcept;

      private:
        Definition _def;
        State _currentState;
        State _previousState;
        ozz::vector<ozz::math::SoaTransform> _locals;
        float _normalizedTime{0.F};
    };

    class SkeletalAnimatorImpl final : public ISkeletalAnimationProvider
    {
      public:
        using Definition = protobuf::SkeletalAnimator;
        using Transition = OzzSkeletalAnimatorTransition;
        using State = OzzSkeletalAnimatorState;
        using AnimationMap = SkeletalAnimationMap;
        using PlaybackState = SkeletalAnimatorPlaybackState;

        SkeletalAnimatorImpl(SkeletalAnimator& animator) noexcept;
        ~SkeletalAnimatorImpl() noexcept override;

        void addListener(std::unique_ptr<ISkeletalAnimatorListener> listener) noexcept;
        void addListener(ISkeletalAnimatorListener& listener) noexcept;
        bool removeListener(const ISkeletalAnimatorListener& listener) noexcept;
        size_t removeListeners(const ISkeletalAnimatorListenerFilter& filter) noexcept;

        void setPlaybackSpeed(float speed) noexcept;
        float getPlaybackSpeed() const noexcept;

        void setBlendPosition(const glm::vec2& value) noexcept;
        const glm::vec2& getBlendPosition() const noexcept;

        const Definition& getDefinition() const noexcept;
        OptionalRef<const ISkeletalAnimatorState> getCurrentState() const noexcept;
        OptionalRef<const ISkeletalAnimatorTransition> getCurrentTransition() const noexcept;
        float getStateDuration(const std::string& name) const noexcept;

        bool play(std::string_view name, float stateSpeed = 1.F) noexcept;
        void stop() noexcept;
        void pause() noexcept;
        void reset() noexcept;
        PlaybackState getPlaybackState() noexcept;

        expected<void, std::string> update(float deltaTime) noexcept;

        glm::mat4 getJointModelMatrix(const std::string& joint) const noexcept;
        std::unordered_map<std::string, glm::mat4> getJointModelMatrixes(const glm::vec3& dir = {1, 0, 0}) const noexcept;

        // ISkeletalAnimationProvider
        std::shared_ptr<SkeletalAnimation> getAnimation(std::string_view name) noexcept override;

        void load(std::shared_ptr<Skeleton> skeleton, AnimationMap animations, Definition def) noexcept;
        expected<void, std::string> load(const Definition& def, IComponentLoadContext& ctxt) noexcept;

      private:
        using TransitionKey = std::pair<std::string, std::string>;
        AnimationMap _animations;
        SkeletalAnimator& _animator;
        std::shared_ptr<Skeleton> _skeleton;
        Definition _def;
        float _speed{1.F};
        bool _paused{false};
        glm::vec2 _blendPosition;

        std::optional<Transition> _transition;
        std::optional<State> _state;
        ozz::vector<ozz::math::Float4x4> _models;

        OwnRefCollection<ISkeletalAnimatorListener> _listeners;

        ozz::animation::Skeleton& getOzz() noexcept;
        const ozz::animation::Skeleton& getOzz() const noexcept;
        void afterUpdate() noexcept;

        OptionalRef<State> getCurrentOzzState() noexcept;
        OptionalRef<Transition> getCurrentOzzTransition() noexcept;
    };
} // namespace darmok