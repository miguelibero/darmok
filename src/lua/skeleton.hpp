#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"

#include <memory>
#include <string>
#include <unordered_map>

#include <darmok/optional_ref.hpp>

namespace darmok
{
    class Skeleton;
    class Skinnable;
    class Armature;
    class SkeletalAnimation;
    class SkeletalAnimator;
    class ISkeletalAnimatorState;
    class ISkeletalAnimatorTransition;

    namespace protobuf
    {
        class SkeletalAnimator;
    }

    class LuaEntity;
    class Scene;

    struct LuaSkeleton final
    {
        static void bind(sol::state_view& lua);
    };

    struct LuaSkinnable final
    {
        static void bind(sol::state_view& lua);

      private:
        static Skinnable& addEntityComponent(LuaEntity& entity, const std::shared_ptr<Armature>& armature);
        static OptionalRef<Skinnable>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const Skinnable& skinnable, const std::shared_ptr<Scene>& scene);
    };

    class LuaSkeletalAnimator final
    {
      public:
        static void bind(sol::state_view& lua);

      private:
        using Definition = protobuf::SkeletalAnimator;

        static void setBlendPosition(SkeletalAnimator& animator, const LuaTableBroadcastArg<glm::vec2>& pos);

        static SkeletalAnimator& addEntityComponent(LuaEntity& entity, const std::shared_ptr<Skeleton>& skel, const sol::table& anims, const Definition& def);
        static OptionalRef<SkeletalAnimator>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const SkeletalAnimator& animator, std::shared_ptr<Scene>& scene);
        static bool play1(SkeletalAnimator& animator, const std::string& name);
        static bool play2(SkeletalAnimator& animator, const std::string& name, float stateSpeed);

        static OptionalRef<const ISkeletalAnimatorState>::std_t getCurrentState(const SkeletalAnimator& animator);
        static std::string getCurrentStateName(const SkeletalAnimator& animator);
        static OptionalRef<const ISkeletalAnimatorTransition>::std_t getCurrentTransition(const SkeletalAnimator& animator);
    };

    class RenderableSkeleton;
    struct Material;
    class Mesh;

    class LuaRenderableSkeleton final
    {
      public:
        static RenderableSkeleton& addEntityComponent1(LuaEntity& entity);
        static RenderableSkeleton& addEntityComponent2(LuaEntity& entity, const std::shared_ptr<Material>& mat);
        static RenderableSkeleton& addEntityComponent3(LuaEntity& entity, const std::shared_ptr<Mesh>& boneMesh, const std::shared_ptr<Material>& mat);
        static OptionalRef<RenderableSkeleton>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const RenderableSkeleton& skel, std::shared_ptr<Scene>& scene);

        static void bind(sol::state_view& lua);

      private:
    };

    class SkeletalAnimationSceneComponent;

    class LuaSkeletalAnimationSceneComponent final
    {
      public:
        static void bind(sol::state_view& lua);

      private:
        static std::reference_wrapper<SkeletalAnimationSceneComponent> addSceneComponent(Scene& scene);
        static OptionalRef<SkeletalAnimationSceneComponent>::std_t getSceneComponent(Scene& scene);
    };

    class SkeletalAnimationRenderComponent;
    class Camera;

    class LuaSkeletalAnimationRenderComponent final
    {
      public:
        static void bind(sol::state_view& lua);

      private:
        static std::reference_wrapper<SkeletalAnimationRenderComponent> addCameraComponent(Camera& cam);
        static OptionalRef<SkeletalAnimationRenderComponent>::std_t getCameraComponent(Camera& cam);
    };
} // namespace darmok