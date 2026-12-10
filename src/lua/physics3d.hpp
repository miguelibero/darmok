#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include "lua/utils.hpp"

#include <darmok/optional_ref.hpp>
#include <darmok/physics3d.hpp>

#include <optional>
#include <vector>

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
        LuaCollisionListener(const sol::table& table) noexcept;
        [[nodiscard]] sol::object getReal() const;

        expected<void, std::string> onCollisionEnter(PhysicsBody& body1, PhysicsBody& body2, const Collision& collision) noexcept override;
        expected<void, std::string> onCollisionStay(PhysicsBody& body1, PhysicsBody& body2, const Collision& collision) noexcept override;
        expected<void, std::string> onCollisionExit(PhysicsBody& body1, PhysicsBody& body2) noexcept override;

      private:
        sol::main_table _table;
        static const LuaTableDelegateDefinition _enterDef;
        static const LuaTableDelegateDefinition _stayDef;
        static const LuaTableDelegateDefinition _exitDef;
    };

    class LuaCollisionListenerFilter final : public ICollisionListenerFilter
    {
      public:
        LuaCollisionListenerFilter(const sol::table& table) noexcept;
        bool operator()(const ICollisionListener& listener) const noexcept override;

      private:
        sol::table _table;
        entt::id_type _type;
    };

    class LuaPhysicsUpdater final : public ITypePhysicsUpdater<LuaPhysicsUpdater>
    {
      public:
        LuaPhysicsUpdater(const sol::object& obj) noexcept;
        [[nodiscard]] const LuaDelegate& getDelegate() const;

        expected<void, std::string> fixedUpdate(float fixedDeltaTime) noexcept override;

      private:
        LuaDelegate _delegate;
    };

    class LuaPhysicsUpdaterFilter final : public IPhysicsUpdaterFilter
    {
      public:
        LuaPhysicsUpdaterFilter(const sol::object& obj) noexcept;
        bool operator()(const IPhysicsUpdater& updater) const noexcept override;

      private:
        sol::object _object;
        entt::id_type _type;
    };

    class LuaPhysicsSystem final
    {
      public:
        using Definition = PhysicsSystem::Definition;

        static void bind(sol::state_view& lua);

      private:
        static PhysicsSystem& addUpdater(PhysicsSystem& system, const sol::object& obj);
        static bool removeUpdater(PhysicsSystem& system, const sol::object& obj);

        static PhysicsSystem& addListener(PhysicsSystem& system, const sol::table& table);
        static bool removeListener(PhysicsSystem& system, const sol::table& table);

        static OptionalRef<Transform>::std_t getRootTransform(PhysicsSystem& system);
        static void setRootTransform(PhysicsSystem& system, OptionalRef<Transform>::std_t root);

        static bool isValidEntity(PhysicsSystem& system, LuaEntity& entity);

        static std::optional<RaycastHit> raycast1(const PhysicsSystem& system, const Ray& ray);
        static std::optional<RaycastHit> raycast2(const PhysicsSystem& system, const Ray& ray, LayerMask layers);
        static std::vector<RaycastHit> raycastAll1(const PhysicsSystem& system, const Ray& ray);
        static std::vector<RaycastHit> raycastAll2(const PhysicsSystem& system, const Ray& ray, LayerMask layers);

        static void activateBodies1(PhysicsSystem& system, const BoundingBox& bbox);
        static void activateBodies2(PhysicsSystem& system, const BoundingBox& bbox, LayerMask layers);

        static std::reference_wrapper<PhysicsSystem> addSceneComponent1(Scene& scene);
        static std::reference_wrapper<PhysicsSystem> addSceneComponent2(Scene& scene, const Definition& def);
        static std::reference_wrapper<PhysicsSystem> addSceneComponent3(Scene& scene, const Definition& def, bx::AllocatorI& alloc);
        static OptionalRef<PhysicsSystem>::std_t getSceneComponent(Scene& scene);
    };

    class LuaPhysicsBody final
    {
      public:
        using MotionType = PhysicsBody::MotionType;
        using ShapeDefinition = PhysicsBody::ShapeDefinition;
        using Definition = PhysicsBody::Definition;
        using CharacterDefinition = PhysicsBody::CharacterDefinition;

        static void bind(sol::state_view& lua);

      private:
        static OptionalRef<PhysicsSystem>::std_t getSystem(PhysicsBody& body);
        static void setPosition(PhysicsBody& body, const VarLuaTable<glm::vec3>& pos);
        static void setRotation(PhysicsBody& body, const VarLuaTable<glm::quat>& rot);
        static void setLinearVelocity(PhysicsBody& body, const VarLuaTable<glm::vec3>& velocity);

        static PhysicsBody& addTorque(PhysicsBody& body, const VarLuaTable<glm::vec3>& torque);
        static PhysicsBody& addForce(PhysicsBody& body, const VarLuaTable<glm::vec3>& force);
        static PhysicsBody& addImpulse(PhysicsBody& body, const VarLuaTable<glm::vec3>& impulse);
        static PhysicsBody& move1(PhysicsBody& body, const VarLuaTable<glm::vec3>& pos, const VarLuaTable<glm::quat>& rot);
        static PhysicsBody& move2(PhysicsBody& body, const VarLuaTable<glm::vec3>& pos, const VarLuaTable<glm::quat>& rot, float deltaTime);
        static PhysicsBody& movePosition1(PhysicsBody& body, const VarLuaTable<glm::vec3>& pos);
        static PhysicsBody& movePosition2(PhysicsBody& body, const VarLuaTable<glm::vec3>& pos, float deltaTime);

        static PhysicsBody& addListener(PhysicsBody& body, const sol::table& table);
        static bool removeListener(PhysicsBody& body, const sol::table& table);

        static PhysicsBody& addEntityComponent1(LuaEntity& entity, const PhysicsShape& shape);
        static PhysicsBody& addEntityComponent2(LuaEntity& entity, const PhysicsShape& shape, MotionType motion);
        static PhysicsBody& addEntityComponent3(LuaEntity& entity, const PhysicsShape& shape, MotionType motion, bool trigger);
        static PhysicsBody& addEntityComponent4(LuaEntity& entity, const Definition& def);
        static PhysicsBody& addEntityComponent5(LuaEntity& entity, const CharacterDefinition& def);
        static OptionalRef<PhysicsBody>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const PhysicsBody& body, const std::shared_ptr<Scene>& scene);
    };
} // namespace darmok::physics3d