#include "lua/glm.hpp"
#include "lua/physics3d.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"
#include <darmok/convert.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/physics3d.hpp>
#include <darmok/physics3d_character.hpp>
#include <darmok/protobuf/math.pb.h>
#include <darmok/shape.hpp>
#include <entt/core/type_info.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/fwd.hpp>
#include <memory>
#include <optional>
#include <utility>

namespace darmok::physics3d
{
    OptionalRef<PhysicsSystem>::std_t LuaPhysicsBody::getSystem(PhysicsBody& body) noexcept
    {
        return body.getSystem();
    }

    void LuaPhysicsBody::setPosition(PhysicsBody& body, const VarLuaTable<glm::vec3>& pos)
    {
        body.setPosition(LuaGlm::tableGet(pos));
    }

    void LuaPhysicsBody::setRotation(PhysicsBody& body, const VarLuaTable<glm::quat>& rot)
    {
        body.setRotation(LuaGlm::tableGet(rot));
    }

    void LuaPhysicsBody::setLinearVelocity(PhysicsBody& body, const VarLuaTable<glm::vec3>& velocity)
    {
        body.setLinearVelocity(LuaGlm::tableGet(velocity));
    }

    PhysicsBody& LuaPhysicsBody::addTorque(PhysicsBody& body, const VarLuaTable<glm::vec3>& torque) noexcept
    {
        return body.addTorque(LuaGlm::tableGet(torque));
    }

    PhysicsBody& LuaPhysicsBody::addForce(PhysicsBody& body, const VarLuaTable<glm::vec3>& force) noexcept
    {
        return body.addForce(LuaGlm::tableGet(force));
    }

    PhysicsBody& LuaPhysicsBody::addImpulse(PhysicsBody& body, const VarLuaTable<glm::vec3>& impulse) noexcept
    {
        return body.addImpulse(LuaGlm::tableGet(impulse));
    }

    PhysicsBody& LuaPhysicsBody::move1(PhysicsBody& body, const VarLuaTable<glm::vec3>& pos, const VarLuaTable<glm::quat>& rot) noexcept
    {
        return body.move(LuaGlm::tableGet(pos), LuaGlm::tableGet(rot));
    }

    PhysicsBody& LuaPhysicsBody::move2(PhysicsBody& body, const VarLuaTable<glm::vec3>& pos, const VarLuaTable<glm::quat>& rot, float deltaTime) noexcept
    {
        return body.move(LuaGlm::tableGet(pos), LuaGlm::tableGet(rot), deltaTime);
    }

    PhysicsBody& LuaPhysicsBody::movePosition1(PhysicsBody& body, const VarLuaTable<glm::vec3>& pos) noexcept
    {
        return body.movePosition(LuaGlm::tableGet(pos));
    }

    PhysicsBody& LuaPhysicsBody::movePosition2(PhysicsBody& body, const VarLuaTable<glm::vec3>& pos, float deltaTime) noexcept
    {
        return body.movePosition(LuaGlm::tableGet(pos), deltaTime);
    }

    PhysicsBody& LuaPhysicsBody::addListener(PhysicsBody& body, const sol::table& table) noexcept
    {
        return body.addListener(std::make_unique<LuaCollisionListener>(table));
    }

    bool LuaPhysicsBody::removeListener(PhysicsBody& body, const sol::table& table) noexcept
    {
        return body.removeListeners(LuaCollisionListenerFilter(table)) > 0;
    }

    PhysicsBody& LuaPhysicsBody::addEntityComponent1(LuaEntity& entity, const PhysicsShape& shape) noexcept
    {
        return entity.addComponent<PhysicsBody>(shape);
    }

    PhysicsBody& LuaPhysicsBody::addEntityComponent2(LuaEntity& entity, const PhysicsShape& shape, MotionType motion) noexcept
    {
        return entity.addComponent<PhysicsBody>(shape, motion);
    }

    PhysicsBody& LuaPhysicsBody::addEntityComponent3(LuaEntity& entity, const PhysicsShape& shape, MotionType motion, bool trigger) noexcept
    {
        auto def = PhysicsBody::createDefinition();
        *def.mutable_shape() = convert<protobuf::PhysicsShape>(shape);
        def.set_motion(motion);
        def.set_trigger(trigger);
        return entity.addComponent<PhysicsBody>(def);
    }

    PhysicsBody& LuaPhysicsBody::addEntityComponent4(LuaEntity& entity, const Definition& def) noexcept
    {
        return entity.addComponent<PhysicsBody>(def);
    }

    PhysicsBody& LuaPhysicsBody::addEntityComponent5(LuaEntity& entity, const CharacterDefinition& def) noexcept
    {
        return entity.addComponent<PhysicsBody>(def);
    }

    OptionalRef<PhysicsBody>::std_t LuaPhysicsBody::getEntityComponent(LuaEntity& entity) noexcept
    {
        return entity.getComponent<PhysicsBody>();
    }

    std::optional<LuaEntity> LuaPhysicsBody::getEntity(const PhysicsBody& body, const std::shared_ptr<Scene>& scene) noexcept
    {
        return LuaScene::getEntity(scene, body);
    }

    void LuaPhysicsBody::bind(sol::state_view& lua) noexcept
    {
        lua.new_enum<MotionType>("Physics3dMotionType", {
                                                            {"Static", Definition::Static},
                                                            {"Dynamic", Definition::Dynamic},
                                                            {"Kinematic", Definition::Kinematic},
                                                        });
        lua.new_enum<GroundState>("Physics3dGroundState", {
                                                              {"Grounded", GroundState::Grounded},
                                                              {"GroundedSteep", GroundState::GroundedSteep},
                                                              {"NotSupported", GroundState::NotSupported},
                                                              {"Air", GroundState::Air},
                                                          });

        auto shapeDef = lua.new_usertype<ShapeDefinition>("Physics3dShape",
                                                          sol::factories(
                                                              []
                                                              { return PhysicsBody::createShapeDefinition(); }));
        LuaProtobufBinding{std::move(shapeDef)}
            .convertProtobufProperty<Cube>("cube")
            .convertProtobufProperty<Sphere>("sphere")
            .convertProtobufProperty<Capsule>("capsule")
            .convertProtobufProperty<Polygon>("polygon")
            .convertProtobufProperty<BoundingBox>("bounding_box");

        auto def = lua.new_usertype<Definition>("Physics3dBodyDefinition",
                                                sol::factories(
                                                    []
                                                    { return PhysicsBody::createDefinition(); }));
        LuaProtobufBinding{std::move(def)}
            .protobufProperty<ShapeDefinition>("shape");

        auto charDef = lua.new_usertype<CharacterDefinition>("Physics3dCharacterDefinition",
                                                             sol::factories(
                                                                 []
                                                                 { return PhysicsBody::createCharacterDefinition(); }));
        LuaProtobufBinding{std::move(charDef)}
            .convertProtobufProperty<PhysicsShape, protobuf::PhysicsShape>("shape")
            .convertProtobufProperty<glm::vec3, darmok::protobuf::Vec3>("up")
            .convertProtobufProperty<Plane>("supporting_plane");

        lua.new_usertype<PhysicsBody>("Physics3dBody", sol::no_constructor,
                                      "type_id", sol::property(&entt::type_hash<PhysicsBody>::value),
                                      sol::meta_function::to_string, &PhysicsBody::toString,
                                      "add_entity_component", sol::overload(&LuaPhysicsBody::addEntityComponent1, &LuaPhysicsBody::addEntityComponent2, &LuaPhysicsBody::addEntityComponent3, &LuaPhysicsBody::addEntityComponent4, &LuaPhysicsBody::addEntityComponent5),
                                      "get_entity_component", &LuaPhysicsBody::getEntityComponent,
                                      "get_entity", &LuaPhysicsBody::getEntity,
                                      "add_listener", &LuaPhysicsBody::addListener,
                                      "remove_listener", &LuaPhysicsBody::removeListener,
                                      "grounded", sol::property(&PhysicsBody::isGrounded),
                                      "ground_state", sol::property(&PhysicsBody::getGroundState),
                                      "shape", sol::property(&PhysicsBody::getShape),
                                      "motion_type", sol::property(&PhysicsBody::getMotionType),
                                      "position", sol::property(&PhysicsBody::getPosition, &LuaPhysicsBody::setPosition),
                                      "rotation", sol::property(&PhysicsBody::getRotation, &LuaPhysicsBody::setRotation),
                                      "linear_velocity", sol::property(&PhysicsBody::getLinearVelocity, &LuaPhysicsBody::setLinearVelocity),
                                      "inverse_mass", sol::property(&PhysicsBody::getInverseMass, &PhysicsBody::setInverseMass),
                                      "active", sol::property(&PhysicsBody::isActive),
                                      "system", sol::property(&LuaPhysicsBody::getSystem),
                                      "activate", &PhysicsBody::activate,
                                      "deactivate", &PhysicsBody::deactivate,
                                      "enabled", sol::property(&PhysicsBody::isEnabled, &PhysicsBody::setEnabled),
                                      "add_torque", &LuaPhysicsBody::addTorque,
                                      "add_force", &LuaPhysicsBody::addForce,
                                      "add_impulse", &LuaPhysicsBody::addImpulse,
                                      "move", sol::overload(&LuaPhysicsBody::move1, &LuaPhysicsBody::move2),
                                      "move_position", sol::overload(&LuaPhysicsBody::movePosition1, &LuaPhysicsBody::movePosition2));
    }
} // namespace darmok::physics3d