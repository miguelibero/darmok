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
        cls.addStaticFunction("add_entity_component", &LuaSkinnable::addEntityComponent);
        cls.addStaticFunction("get_entity_component", &LuaSkinnable::getEntityComponent);
        cls.addFunction("get_entity", &LuaSkinnable::getEntity);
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
        {
            auto def = LuaProtobufUtils::beginClass<protobuf::ArmatureJoint>(L, "ArmatureJointDefinition");
            LuaProtobufUtils::messageProperty<protobuf::ArmatureJoint, protobuf::Mat4>(def, "inverse_bind_pose");
        }

        {
            auto def = LuaProtobufUtils::beginClass<Armature::Definition>(L, "ArmatureDefinition");
            LuaProtobufUtils::messageProperty<Armature::Definition, protobuf::ArmatureJoint>(def, "joints");
        }

        {
            auto def = LuaProtobufUtils::beginClass<SkeletalAnimator::Definition>(L, "SkeletalAnimatorDefinition");
            LuaProtobufUtils::messageProperty<SkeletalAnimator::Definition, protobuf::SkeletalAnimatorState>(def, "states");
            LuaProtobufUtils::messageProperty<SkeletalAnimator::Definition, protobuf::SkeletalAnimatorTransition>(def, "transitions");
        }

        LuaProtobufUtils::beginClass<protobuf::SkeletalAnimatorTween>(L, "SkeletalAnimatorTweenDefinition");

        {
            auto def = LuaProtobufUtils::beginClass<protobuf::SkeletalAnimatorAnimation>(L, "SkeletalAnimatorAnimation");
            LuaProtobufUtils::messageProperty<protobuf::SkeletalAnimatorAnimation, protobuf::Vec2>(def, "blend_position");
        }

        {
            auto def = LuaProtobufUtils::beginClass<protobuf::SkeletalAnimatorState>(L, "SkeletalAnimatorStateDefinition");
            LuaProtobufUtils::messageProperty<protobuf::SkeletalAnimatorState, protobuf::SkeletalAnimatorAnimation>(def, "animations");
            LuaProtobufUtils::messageProperty<protobuf::SkeletalAnimatorState, protobuf::SkeletalAnimatorTween>(def, "tween");
        }

        {
            auto def = LuaProtobufUtils::beginClass<protobuf::SkeletalAnimatorTransition>(L, "SkeletalAnimatorTransitionDefinition");
            LuaProtobufUtils::messageProperty<protobuf::SkeletalAnimatorTransition, protobuf::SkeletalAnimatorTween>(def, "tween");
        }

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
        cls.addStaticFunction("add_entity_component", &LuaSkeletalAnimator::addEntityComponent);
        cls.addStaticFunction("get_entity_component", &LuaSkeletalAnimator::getEntityComponent);
        cls.addFunction("get_entity", &LuaSkeletalAnimator::getEntity);
        cls.addFunction("play", &LuaSkeletalAnimator::play1, &LuaSkeletalAnimator::play2);
        cls.addFunction("stop", &SkeletalAnimator::stop);
        cls.addFunction("pause", &SkeletalAnimator::pause);
        cls.addProperty("playback_state", [](SkeletalAnimator& animator)
        {
            return animator.getPlaybackState();
        });
        cls.addProperty("playback_speed", &SkeletalAnimator::getPlaybackSpeed, luaSetter(&SkeletalAnimator::setPlaybackSpeed));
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
        cls.addStaticFunction("add_entity_component", &LuaRenderableSkeleton::addEntityComponent1, &LuaRenderableSkeleton::addEntityComponent2, &LuaRenderableSkeleton::addEntityComponent3);
        cls.addStaticFunction("get_entity_component", &LuaRenderableSkeleton::getEntityComponent);
        cls.addFunction("get_entity", &LuaRenderableSkeleton::getEntity);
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
        cls.addStaticFunction("add_scene_component", &LuaSkeletalAnimationSceneComponent::addSceneComponent);
        cls.addStaticFunction("get_scene_component", &LuaSkeletalAnimationSceneComponent::getSceneComponent);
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
        cls.addStaticFunction("add_camera_component", &LuaSkeletalAnimationRenderComponent::addCameraComponent);
        cls.addStaticFunction("get_camera_component", &LuaSkeletalAnimationRenderComponent::getCameraComponent);
    }
} // namespace darmok
