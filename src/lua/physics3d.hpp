#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include "lua/utils.hpp"

#include <darmok/optional_ref.hpp>
#include <darmok/physics3d.hpp>

#include <LuaBridge/Variant.h>
#include <LuaBridge/Vector.h>

#include <optional>
#include <vector>

namespace luabridge
{
    // enums are exposed as integers (see the lua tables with the values)
    template <>
    struct Stack<darmok::physics3d::GroundState> : Enum<darmok::physics3d::GroundState>
    {
    };

    template <>
    struct Stack<darmok::physics3d::PhysicsBody::MotionType> : Enum<darmok::physics3d::PhysicsBody::MotionType>
    {
    };
} // namespace luabridge

namespace darmok
{
    class LuaEntity;
    class Scene;
    class Transform;
    struct Ray;
} // namespace darmok

namespace darmok::physics3d
{
    class PhysicsSystem;
    class PhysicsBody;
    struct RaycastHit;

    class LuaCollisionListener final : public ITypeCollisionListener<LuaCollisionListener>
    {
      public:
        LuaCollisionListener(const LuaRef& table) noexcept;
        [[nodiscard]] LuaRef getReal() const;

        expected<void, std::string> onCollisionEnter(PhysicsBody& body1, PhysicsBody& body2, const Collision& collision) noexcept override;
        expected<void, std::string> onCollisionStay(PhysicsBody& body1, PhysicsBody& body2, const Collision& collision) noexcept override;
        expected<void, std::string> onCollisionExit(PhysicsBody& body1, PhysicsBody& body2) noexcept override;

      private:
        LuaRef _table;
        static const LuaTableDelegateDefinition _enterDef;
        static const LuaTableDelegateDefinition _stayDef;
        static const LuaTableDelegateDefinition _exitDef;
    };

    class LuaCollisionListenerFilter final : public ICollisionListenerFilter
    {
      public:
        LuaCollisionListenerFilter(const LuaRef& table) noexcept;
        bool operator()(const ICollisionListener& listener) const noexcept override;

      private:
        LuaRef _table;
        entt::id_type _type;
    };

    class LuaPhysicsUpdater final : public ITypePhysicsUpdater<LuaPhysicsUpdater>
    {
      public:
        LuaPhysicsUpdater(const LuaRef& obj) noexcept;
        [[nodiscard]] const LuaDelegate& getDelegate() const;

        expected<void, std::string> fixedUpdate(float fixedDeltaTime) noexcept override;

      private:
        LuaDelegate _delegate;
    };

    class LuaPhysicsUpdaterFilter final : public IPhysicsUpdaterFilter
    {
      public:
        LuaPhysicsUpdaterFilter(const LuaRef& obj) noexcept;
        bool operator()(const IPhysicsUpdater& updater) const noexcept override;

      private:
        LuaRef _object;
        entt::id_type _type;
    };

    class LuaPhysicsSystem final
    {
      public:
        using Definition = PhysicsSystem::Definition;

        static void bind(lua_State* L);

      private:
        static PhysicsSystem& addUpdater(PhysicsSystem& system, const LuaRef& obj);
        static bool removeUpdater(PhysicsSystem& system, const LuaRef& obj);

        static PhysicsSystem& addListener(PhysicsSystem& system, const LuaRef& table);
        static bool removeListener(PhysicsSystem& system, const LuaRef& table);

        static Transform* getRootTransform(const PhysicsSystem& system);
        static void setRootTransform(PhysicsSystem& system, Transform* root);

        static bool isValidEntity(PhysicsSystem& system, LuaEntity& entity);

        static std::optional<RaycastHit> raycast1(const PhysicsSystem& system, const Ray& ray);
        static std::optional<RaycastHit> raycast2(const PhysicsSystem& system, const Ray& ray, LayerMask layers);
        static std::vector<RaycastHit> raycastAll1(const PhysicsSystem& system, const Ray& ray);
        static std::vector<RaycastHit> raycastAll2(const PhysicsSystem& system, const Ray& ray, LayerMask layers);

        static void activateBodies1(PhysicsSystem& system, const BoundingBox& bbox);
        static void activateBodies2(PhysicsSystem& system, const BoundingBox& bbox, LayerMask layers);

        static PhysicsSystem& addSceneComponent1(Scene& scene);
        static PhysicsSystem& addSceneComponent2(Scene& scene, const Definition& def);
        static PhysicsSystem& addSceneComponent3(Scene& scene, const Definition& def, bx::AllocatorI& alloc);
        static PhysicsSystem* getSceneComponent(Scene& scene);
    };

    class LuaPhysicsBody final
    {
      public:
        using MotionType = PhysicsBody::MotionType;
        using ShapeDefinition = PhysicsBody::ShapeDefinition;
        using Definition = PhysicsBody::Definition;
        using CharacterDefinition = PhysicsBody::CharacterDefinition;

        static void bind(lua_State* L);

      private:
        static PhysicsSystem* getSystem(const PhysicsBody& body);
        static void setPosition(PhysicsBody& body, const LuaTableArg<glm::vec3>& pos);
        static void setRotation(PhysicsBody& body, const LuaTableArg<glm::quat>& rot);
        static void setLinearVelocity(PhysicsBody& body, const LuaTableArg<glm::vec3>& velocity);

        static PhysicsBody& addTorque(PhysicsBody& body, const LuaTableArg<glm::vec3>& torque);
        static PhysicsBody& addForce(PhysicsBody& body, const LuaTableArg<glm::vec3>& force);
        static PhysicsBody& addImpulse(PhysicsBody& body, const LuaTableArg<glm::vec3>& impulse);
        static PhysicsBody& move1(PhysicsBody& body, const LuaTableArg<glm::vec3>& pos, const LuaTableArg<glm::quat>& rot);
        static PhysicsBody& move2(PhysicsBody& body, const LuaTableArg<glm::vec3>& pos, const LuaTableArg<glm::quat>& rot, float deltaTime);
        static PhysicsBody& movePosition1(PhysicsBody& body, const LuaTableArg<glm::vec3>& pos);
        static PhysicsBody& movePosition2(PhysicsBody& body, const LuaTableArg<glm::vec3>& pos, float deltaTime);

        static PhysicsBody& addListener(PhysicsBody& body, const LuaRef& table);
        static bool removeListener(PhysicsBody& body, const LuaRef& table);

        static PhysicsBody& addEntityComponent1(LuaEntity& entity, const PhysicsShape& shape);
        static PhysicsBody& addEntityComponent2(LuaEntity& entity, const PhysicsShape& shape, MotionType motion);
        static PhysicsBody& addEntityComponent3(LuaEntity& entity, const PhysicsShape& shape, MotionType motion, bool trigger);
        static PhysicsBody& addEntityComponent4(LuaEntity& entity, const Definition& def);
        static PhysicsBody& addEntityComponent5(LuaEntity& entity, const CharacterDefinition& def);
        static PhysicsBody* getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const PhysicsBody& body, const std::shared_ptr<Scene>& scene);
    };
} // namespace darmok::physics3d