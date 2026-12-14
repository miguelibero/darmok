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
    PhysicsSystem* LuaPhysicsBody::getSystem(const PhysicsBody& body)
    {
        return body.getSystem().ptr();
    }

    void LuaPhysicsBody::setPosition(PhysicsBody& body, const LuaTableArg<glm::vec3>& pos)
    {
        body.setPosition(pos);
    }

    void LuaPhysicsBody::setRotation(PhysicsBody& body, const LuaTableArg<glm::quat>& rot)
    {
        body.setRotation(rot);
    }

    void LuaPhysicsBody::setLinearVelocity(PhysicsBody& body, const LuaTableArg<glm::vec3>& velocity)
    {
        body.setLinearVelocity(velocity);
    }

    PhysicsBody& LuaPhysicsBody::addTorque(PhysicsBody& body, const LuaTableArg<glm::vec3>& torque)
    {
        return body.addTorque(torque);
    }

    PhysicsBody& LuaPhysicsBody::addForce(PhysicsBody& body, const LuaTableArg<glm::vec3>& force)
    {
        return body.addForce(force);
    }

    PhysicsBody& LuaPhysicsBody::addImpulse(PhysicsBody& body, const LuaTableArg<glm::vec3>& impulse)
    {
        return body.addImpulse(impulse);
    }

    PhysicsBody& LuaPhysicsBody::move1(PhysicsBody& body, const LuaTableArg<glm::vec3>& pos, const LuaTableArg<glm::quat>& rot)
    {
        return body.move(pos, rot);
    }

    PhysicsBody& LuaPhysicsBody::move2(PhysicsBody& body, const LuaTableArg<glm::vec3>& pos, const LuaTableArg<glm::quat>& rot, float deltaTime)
    {
        return body.move(pos, rot, deltaTime);
    }

    PhysicsBody& LuaPhysicsBody::movePosition1(PhysicsBody& body, const LuaTableArg<glm::vec3>& pos)
    {
        return body.movePosition(pos);
    }

    PhysicsBody& LuaPhysicsBody::movePosition2(PhysicsBody& body, const LuaTableArg<glm::vec3>& pos, float deltaTime)
    {
        return body.movePosition(pos, deltaTime);
    }

    PhysicsBody& LuaPhysicsBody::addListener(PhysicsBody& body, const LuaRef& table)
    {
        return body.addListener(std::make_unique<LuaCollisionListener>(table));
    }

    bool LuaPhysicsBody::removeListener(PhysicsBody& body, const LuaRef& table)
    {
        return body.removeListeners(LuaCollisionListenerFilter(table)) > 0;
    }

    PhysicsBody& LuaPhysicsBody::addEntityComponent1(LuaEntity& entity, const PhysicsShape& shape)
    {
        return entity.addComponent<PhysicsBody>(shape);
    }

    PhysicsBody& LuaPhysicsBody::addEntityComponent2(LuaEntity& entity, const PhysicsShape& shape, MotionType motion)
    {
        return entity.addComponent<PhysicsBody>(shape, motion);
    }

    PhysicsBody& LuaPhysicsBody::addEntityComponent3(LuaEntity& entity, const PhysicsShape& shape, MotionType motion, bool trigger)
    {
        auto def = PhysicsBody::createDefinition();
        *def.mutable_shape() = convert<protobuf::PhysicsShape>(shape);
        def.set_motion(motion);
        def.set_trigger(trigger);
        return entity.addComponent<PhysicsBody>(def);
    }

    PhysicsBody& LuaPhysicsBody::addEntityComponent4(LuaEntity& entity, const Definition& def)
    {
        return entity.addComponent<PhysicsBody>(def);
    }

    PhysicsBody& LuaPhysicsBody::addEntityComponent5(LuaEntity& entity, const CharacterDefinition& def)
    {
        return entity.addComponent<PhysicsBody>(def);
    }

    PhysicsBody* LuaPhysicsBody::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<PhysicsBody>().ptr();
    }

    std::optional<LuaEntity> LuaPhysicsBody::getEntity(const PhysicsBody& body, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, body);
    }

    void LuaPhysicsBody::bind(lua_State* L)
    {
        luabridge::getGlobalNamespace(L)
            .beginNamespace("Physics3dMotionType")
            .addVariable("Static", Definition::Static)
            .addVariable("Dynamic", Definition::Dynamic)
            .addVariable("Kinematic", Definition::Kinematic)
            .endNamespace();
        luabridge::getGlobalNamespace(L)
            .beginNamespace("Physics3dGroundState")
            .addVariable("Grounded", GroundState::Grounded)
            .addVariable("GroundedSteep", GroundState::GroundedSteep)
            .addVariable("NotSupported", GroundState::NotSupported)
            .addVariable("Air", GroundState::Air)
            .endNamespace();

        {
            auto shapeDef = luabridge::getGlobalNamespace(L).beginClass<ShapeDefinition>("Physics3dShape", luaClassOptions);
            shapeDef.addConstructor(luaFactory<ShapeDefinition>([]
            {
                return PhysicsBody::createShapeDefinition();
            }));
            LuaProtobufBinding{std::move(shapeDef)}
                .convertProtobufProperty<Cube>("cube")
                .convertProtobufProperty<Sphere>("sphere")
                .convertProtobufProperty<Capsule>("capsule")
                .convertProtobufProperty<Polygon>("polygon")
                .convertProtobufProperty<BoundingBox>("bounding_box");
        }

        {
            auto def = luabridge::getGlobalNamespace(L).beginClass<Definition>("Physics3dBodyDefinition", luaClassOptions);
            def.addConstructor(luaFactory<Definition>([]
            {
                return PhysicsBody::createDefinition();
            }));
            LuaProtobufBinding{std::move(def)}
                .protobufProperty<ShapeDefinition>("shape");
        }

        {
            auto charDef = luabridge::getGlobalNamespace(L).beginClass<CharacterDefinition>("Physics3dCharacterDefinition", luaClassOptions);
            charDef.addConstructor(luaFactory<CharacterDefinition>([]
            {
                return PhysicsBody::createCharacterDefinition();
            }));
            LuaProtobufBinding{std::move(charDef)}
                .convertProtobufProperty<PhysicsShape, protobuf::PhysicsShape>("shape")
                .convertProtobufProperty<glm::vec3, darmok::protobuf::Vec3>("up")
                .convertProtobufProperty<Plane>("supporting_plane");
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<PhysicsBody>("Physics3dBody", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<PhysicsBody>::value();
        });
        cls.addProperty("type_id", [](const PhysicsBody& /*body*/)
        {
            return entt::type_hash<PhysicsBody>::value();
        });
        cls.addFunction("__tostring", &PhysicsBody::toString);
        luaAdd(cls, "add_entity_component", &LuaPhysicsBody::addEntityComponent1, &LuaPhysicsBody::addEntityComponent2, &LuaPhysicsBody::addEntityComponent3, &LuaPhysicsBody::addEntityComponent4, &LuaPhysicsBody::addEntityComponent5);
        luaAdd(cls, "get_entity_component", &LuaPhysicsBody::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaPhysicsBody::getEntity);
        luaAdd(cls, "add_listener", &LuaPhysicsBody::addListener);
        luaAdd(cls, "remove_listener", &LuaPhysicsBody::removeListener);
        cls.addProperty("grounded", &PhysicsBody::isGrounded);
        cls.addProperty("ground_state", &PhysicsBody::getGroundState);
        cls.addProperty("shape", &PhysicsBody::getShape);
        cls.addProperty("motion_type", &PhysicsBody::getMotionType);
        cls.addProperty("position", &PhysicsBody::getPosition, &LuaPhysicsBody::setPosition);
        cls.addProperty("rotation", &PhysicsBody::getRotation, &LuaPhysicsBody::setRotation);
        cls.addProperty("linear_velocity", &PhysicsBody::getLinearVelocity, &LuaPhysicsBody::setLinearVelocity);
        cls.addProperty("inverse_mass", &PhysicsBody::getInverseMass, [](PhysicsBody& body, float mass)
        {
            body.setInverseMass(mass);
        });
        cls.addProperty("active", &PhysicsBody::isActive);
        cls.addProperty("system", &LuaPhysicsBody::getSystem);
        luaAdd(cls, "activate", [](PhysicsBody& body) -> PhysicsBody&
        {
            return body.activate();
        });
        luaAdd(cls, "deactivate", [](PhysicsBody& body) -> PhysicsBody&
        {
            return body.deactivate();
        });
        cls.addProperty("enabled", &PhysicsBody::isEnabled, [](PhysicsBody& body, bool enabled)
        {
            body.setEnabled(enabled);
        });
        luaAdd(cls, "add_torque", &LuaPhysicsBody::addTorque);
        luaAdd(cls, "add_force", &LuaPhysicsBody::addForce);
        luaAdd(cls, "add_impulse", &LuaPhysicsBody::addImpulse);
        luaAdd(cls, "move", &LuaPhysicsBody::move1, &LuaPhysicsBody::move2);
        luaAdd(cls, "move_position", &LuaPhysicsBody::movePosition1, &LuaPhysicsBody::movePosition2);
    }
} // namespace darmok::physics3d
