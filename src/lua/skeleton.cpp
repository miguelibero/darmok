#include "lua/skeleton.hpp"
#include "lua/asset.hpp"
#include "lua/camera.hpp"
#include "lua/glm.hpp"
#include "lua/material.hpp"
#include "lua/mesh.hpp"
#include "lua/protobuf.hpp"
#include "lua/render_scene.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"
#include <darmok/asset.hpp>
#include <darmok/camera.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/math.pb.h>
#include <darmok/protobuf/skeleton.pb.h>
#include <darmok/skeleton.hpp>
#include <entt/core/type_info.hpp>
#include <functional>
#include <glm/ext/vector_float2.hpp>
#include <memory>
#include <optional>
#include <string>

namespace luabridge
{
    // the playback state is exposed as an integer
    template <>
    struct Stack<darmok::SkeletalAnimatorPlaybackState> : Enum<darmok::SkeletalAnimatorPlaybackState>
    {
    };
} // namespace luabridge

namespace darmok
{
    void LuaSkeleton::bind(lua_State* L)
    {
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Skeleton>("Skeleton", luaClassOptions);
            cls.addFunction("__tostring", &Skeleton::toString);
        }
        auto cls = luabridge::getGlobalNamespace(L).beginClass<SkeletalAnimation>("SkeletalAnimation", luaClassOptions);
        cls.addProperty("name", &SkeletalAnimation::getName);
        cls.addProperty("duration", &SkeletalAnimation::getDuration);
        cls.addFunction("__tostring", &SkeletalAnimation::toString);
    }

    void LuaSkinnable::bind(lua_State* L)
    {
        // armatures are only created from c++, but they are referenced from lua
        luabridge::getGlobalNamespace(L).beginClass<Armature>("Armature", luaClassOptions);

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Skinnable>("Skinnable", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<Skinnable>::value();
        });
        cls.addProperty("type_id", [](const Skinnable& /*self*/)
        {
            return entt::type_hash<Skinnable>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaSkinnable::addEntityComponent);
        luaAdd(cls, "get_entity_component", &LuaSkinnable::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaSkinnable::getEntity);
        cls.addProperty("armature", &Skinnable::getArmature, &Skinnable::setArmature);
    }

    Skinnable* LuaSkinnable::addEntityComponent(LuaEntity& entity, const std::shared_ptr<Armature>& armature)
    {
        return &entity.addComponent<Skinnable>(armature);
    }

    OptionalRef<Skinnable>::std_t LuaSkinnable::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<Skinnable>();
    }

    std::optional<LuaEntity> LuaSkinnable::getEntity(const Skinnable& skinnable, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, skinnable);
    }

    SkeletalAnimator* LuaSkeletalAnimator::addEntityComponent(LuaEntity& entity, const std::shared_ptr<Skeleton>& skel, const LuaRef& anims, const Definition& def)
    {
        SkeletalAnimator::AnimationMap animsMap;
        for(auto const& [key, val] : luabridge::pairs(anims))
        {
            auto const name = key.cast<std::string>();
            auto const anim = val.cast<std::shared_ptr<SkeletalAnimation>>();
            if(!name || !anim)
            {
                throw LuaError{"animations should be a table of names to skeletal animations"};
            }
            animsMap[*name] = *anim;
        }
        return &entity.addComponent<SkeletalAnimator>(skel, animsMap, def);
    }

    OptionalRef<SkeletalAnimator>::std_t LuaSkeletalAnimator::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<SkeletalAnimator>();
    }

    std::optional<LuaEntity> LuaSkeletalAnimator::getEntity(const SkeletalAnimator& animator, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, animator);
    }

    bool LuaSkeletalAnimator::play1(SkeletalAnimator& animator, const std::string& name)
    {
        return animator.play(name);
    }

    bool LuaSkeletalAnimator::play2(SkeletalAnimator& animator, const std::string& name, float stateSpeed)
    {
        return animator.play(name, stateSpeed);
    }

    OptionalRef<const ISkeletalAnimatorState>::std_t LuaSkeletalAnimator::getCurrentState(const SkeletalAnimator& animator)
    {
        return animator.getCurrentState();
    }

    std::string LuaSkeletalAnimator::getCurrentStateName(const SkeletalAnimator& animator)
    {
        if(auto const state = animator.getCurrentState())
        {
            return std::string(state->getName());
        }
        return {};
    }

    OptionalRef<const ISkeletalAnimatorTransition>::std_t LuaSkeletalAnimator::getCurrentTransition(const SkeletalAnimator& animator)
    {
        return animator.getCurrentTransition();
    }

    void LuaSkeletalAnimator::setBlendPosition(SkeletalAnimator& animator, const LuaTableBroadcastArg<glm::vec2>& pos)
    {
        animator.setBlendPosition(pos);
    }

    void LuaSkeletalAnimator::bind(lua_State* L)
    {
        LuaProtobufBinding<protobuf::ArmatureJoint>{L, "ArmatureJointDefinition"}
            .protobufProperty<protobuf::Mat4>("inverse_bind_pose");

        LuaProtobufBinding<Armature::Definition>{L, "ArmatureDefinition"}
            .protobufProperty<protobuf::ArmatureJoint>("joints");

        LuaProtobufBinding<SkeletalAnimator::Definition>{L, "SkeletalAnimatorDefinition"}
            .protobufProperty<protobuf::SkeletalAnimatorState>("states")
            .protobufProperty<protobuf::SkeletalAnimatorTransition>("transitions");

        LuaProtobufBinding<protobuf::SkeletalAnimatorTween>{L, "SkeletalAnimatorTweenDefinition"};

        LuaProtobufBinding<protobuf::SkeletalAnimatorAnimation>{L, "SkeletalAnimatorAnimation"}
            .protobufProperty<protobuf::Vec2>("blend_position");

        LuaProtobufBinding<protobuf::SkeletalAnimatorState>{L, "SkeletalAnimatorStateDefinition"}
            .protobufProperty<protobuf::SkeletalAnimatorAnimation>("animations")
            .protobufProperty<protobuf::SkeletalAnimatorTween>("tween");

        LuaProtobufBinding<protobuf::SkeletalAnimatorTransition>{L, "SkeletalAnimatorTransitionDefinition"}
            .protobufProperty<protobuf::SkeletalAnimatorTween>("tween");

        // the current state and transition are only returned from the animator
        luabridge::getGlobalNamespace(L).beginClass<ISkeletalAnimatorState>("SkeletalAnimatorState", luaClassOptions);
        luabridge::getGlobalNamespace(L).beginClass<ISkeletalAnimatorTransition>("SkeletalAnimatorTransition", luaClassOptions);

        auto cls = luabridge::getGlobalNamespace(L).beginClass<SkeletalAnimator>("SkeletalAnimator", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<SkeletalAnimator>::value();
        });
        cls.addProperty("type_id", [](const SkeletalAnimator& /*self*/)
        {
            return entt::type_hash<SkeletalAnimator>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaSkeletalAnimator::addEntityComponent);
        luaAdd(cls, "get_entity_component", &LuaSkeletalAnimator::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaSkeletalAnimator::getEntity);
        luaAdd(cls, "play", &LuaSkeletalAnimator::play1, &LuaSkeletalAnimator::play2);
        cls.addFunction("stop", &SkeletalAnimator::stop);
        cls.addFunction("pause", &SkeletalAnimator::pause);
        cls.addProperty("playback_state", [](SkeletalAnimator& animator)
        {
            return animator.getPlaybackState();
        });
        cls.addProperty("playback_speed", &SkeletalAnimator::getPlaybackSpeed, [](SkeletalAnimator& animator, float speed)
        {
            animator.setPlaybackSpeed(speed);
        });
        cls.addProperty("blend_position", &SkeletalAnimator::getBlendPosition, &LuaSkeletalAnimator::setBlendPosition);
        cls.addProperty("current_state", &LuaSkeletalAnimator::getCurrentState);
        cls.addProperty("current_state_name", &LuaSkeletalAnimator::getCurrentStateName);
        cls.addProperty("current_transition", &LuaSkeletalAnimator::getCurrentTransition);
        cls.addFunction("get_state_duration", &SkeletalAnimator::getStateDuration);
    }

    RenderableSkeleton* LuaRenderableSkeleton::addEntityComponent1(LuaEntity& entity)
    {
        return addEntityComponent2(entity, nullptr);
    }

    RenderableSkeleton* LuaRenderableSkeleton::addEntityComponent2(LuaEntity& entity, const std::shared_ptr<Material>& mat)
    {
        auto boneMesh = std::make_shared<Mesh>(LuaUtils::unwrapExpected(RenderableSkeleton::createBoneMesh()));
        return &entity.addComponent<RenderableSkeleton>(boneMesh, mat);
    }

    RenderableSkeleton* LuaRenderableSkeleton::addEntityComponent3(LuaEntity& entity, const std::shared_ptr<Mesh>& boneMesh, const std::shared_ptr<Material>& mat)
    {
        return &entity.addComponent<RenderableSkeleton>(boneMesh, mat);
    }

    OptionalRef<RenderableSkeleton>::std_t LuaRenderableSkeleton::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<RenderableSkeleton>();
    }

    std::optional<LuaEntity> LuaRenderableSkeleton::getEntity(const RenderableSkeleton& skel, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, skel);
    }

    void LuaRenderableSkeleton::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<RenderableSkeleton>("RenderableSkeleton", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<RenderableSkeleton>::value();
        });
        cls.addProperty("type_id", [](const RenderableSkeleton& /*self*/)
        {
            return entt::type_hash<RenderableSkeleton>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaRenderableSkeleton::addEntityComponent1, &LuaRenderableSkeleton::addEntityComponent2, &LuaRenderableSkeleton::addEntityComponent3);
        luaAdd(cls, "get_entity_component", &LuaRenderableSkeleton::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaRenderableSkeleton::getEntity);
    }

    SkeletalAnimationSceneComponent* LuaSkeletalAnimationSceneComponent::addSceneComponent(Scene& scene)
    {
        return &LuaUtils::unwrapExpected(scene.addSceneComponent<SkeletalAnimationSceneComponent>()).get();
    }

    OptionalRef<SkeletalAnimationSceneComponent>::std_t LuaSkeletalAnimationSceneComponent::getSceneComponent(Scene& scene)
    {
        return scene.getSceneComponent<SkeletalAnimationSceneComponent>();
    }

    void LuaSkeletalAnimationSceneComponent::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<SkeletalAnimationSceneComponent>("SkeletalAnimationSceneComponent", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<SkeletalAnimationSceneComponent>::value();
        });
        cls.addProperty("type_id", [](const SkeletalAnimationSceneComponent& /*self*/)
        {
            return entt::type_hash<SkeletalAnimationSceneComponent>::value();
        });
        luaAdd(cls, "add_scene_component", &LuaSkeletalAnimationSceneComponent::addSceneComponent);
        luaAdd(cls, "get_scene_component", &LuaSkeletalAnimationSceneComponent::getSceneComponent);
    }

    SkeletalAnimationRenderComponent* LuaSkeletalAnimationRenderComponent::addCameraComponent(Camera& cam)
    {
        return &LuaUtils::unwrapExpected(cam.addComponent<SkeletalAnimationRenderComponent>()).get();
    }

    OptionalRef<SkeletalAnimationRenderComponent>::std_t LuaSkeletalAnimationRenderComponent::getCameraComponent(Camera& cam)
    {
        return cam.getComponent<SkeletalAnimationRenderComponent>();
    }

    void LuaSkeletalAnimationRenderComponent::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<SkeletalAnimationRenderComponent>("SkeletalAnimationRenderComponent", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<SkeletalAnimationRenderComponent>::value();
        });
        cls.addProperty("type_id", [](const SkeletalAnimationRenderComponent& /*self*/)
        {
            return entt::type_hash<SkeletalAnimationRenderComponent>::value();
        });
        luaAdd(cls, "add_camera_component", &LuaSkeletalAnimationRenderComponent::addCameraComponent);
        luaAdd(cls, "get_camera_component", &LuaSkeletalAnimationRenderComponent::getCameraComponent);
    }
} // namespace darmok
