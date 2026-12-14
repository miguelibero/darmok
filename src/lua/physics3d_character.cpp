#include "lua/physics3d_character.hpp"
#include "lua/glm.hpp"
#include "lua/physics3d.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"
#include <darmok/expected.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/physics3d.hpp>
#include <darmok/physics3d_character.hpp>
#include <darmok/protobuf/math.pb.h>
#include <darmok/protobuf/physics3d.pb.h>
#include <darmok/shape.hpp>
#include <entt/core/type_info.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/fwd.hpp>
#include <memory>
#include <optional>
#include <utility>

namespace darmok::physics3d
{
    LuaCharacterDelegate::LuaCharacterDelegate(const LuaRef& table) noexcept
        : _table(LuaUtils::mainRef(table))
    {
    }

    const LuaTableDelegateDefinition LuaCharacterDelegate::_adjustBodyDef("on_adjust_body_velocity", "running character adjust body velocity");
    const LuaTableDelegateDefinition LuaCharacterDelegate::_contactValidateDef("on_contact_validate", "running character contact validate");
    const LuaTableDelegateDefinition LuaCharacterDelegate::_contactAddedDef("on_contact_added", "running character contact added");
    const LuaTableDelegateDefinition LuaCharacterDelegate::_contactSolveDef("on_contact_solve", "running character contact solve");

    expected<void, std::string> LuaCharacterDelegate::onAdjustBodyVelocity(CharacterController& character, PhysicsBody& body, glm::vec3& linearVelocity, glm::vec3& angularVelocity) noexcept
    {
        return _adjustBodyDef.tryRun(_table, character, body, linearVelocity, angularVelocity);
    }

    expected<bool, std::string> LuaCharacterDelegate::onContactValidate(CharacterController& character, PhysicsBody& body) noexcept
    {
        if(!_contactValidateDef.valid(_table))
        {
            return ICharacterDelegate::onContactValidate(character, body);
        }
        return _contactValidateDef.tryGet<bool>(_table, character, body);
    }

    expected<void, std::string> LuaCharacterDelegate::onContactAdded(CharacterController& character, PhysicsBody& body, const Contact& contact, ContactSettings& settings) noexcept
    {
        return _contactAddedDef.tryRun(_table, character, body, contact, settings);
    }

    expected<void, std::string> LuaCharacterDelegate::onContactSolve(CharacterController& character, PhysicsBody& body, const Contact& contact, glm::vec3& characterVelocity) noexcept
    {
        return _contactSolveDef.tryRun(_table, character, body, contact, characterVelocity);
    }

    void LuaCharacterController::setLinearVelocity(CharacterController& ctrl, const LuaTableArg<glm::vec3>& velocity)
    {
        ctrl.setLinearVelocity(velocity);
    }

    void LuaCharacterController::setPosition(CharacterController& ctrl, const LuaTableArg<glm::vec3>& pos)
    {
        ctrl.setPosition(pos);
    }

    void LuaCharacterController::setRotation(CharacterController& ctrl, const LuaTableArg<glm::quat>& rot)
    {
        ctrl.setRotation(rot);
    }

    CharacterController& LuaCharacterController::addEntityComponent1(LuaEntity& entity, const Definition& def)
    {
        return entity.addComponent<CharacterController>(def);
    }

    CharacterController& LuaCharacterController::addEntityComponent2(LuaEntity& entity, const PhysicsShape& shape)
    {
        return entity.addComponent<CharacterController>(shape);
    }

    CharacterController* LuaCharacterController::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<CharacterController>().ptr();
    }

    std::optional<LuaEntity> LuaCharacterController::getEntity(const CharacterController& ctrl, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, ctrl);
    }

    void LuaCharacterController::setDelegate(CharacterController& ctrl, const LuaRef& table)
    {
        ctrl.setDelegate(std::make_unique<LuaCharacterDelegate>(table));
    }

    void LuaCharacterController::bind(lua_State* L)
    {
        {
            auto def = luabridge::getGlobalNamespace(L).beginClass<Definition>("Physics3dCharacterControllerDefinition", luaClassOptions);
            def.addConstructor(luaFactory<Definition>([]
            {
                return CharacterController::createDefinition();
            }));
            LuaProtobufBinding{std::move(def)}
                .convertProtobufProperty<PhysicsShape, protobuf::PhysicsShape>("shape")
                .convertProtobufProperty<glm::vec3, darmok::protobuf::Vec3>("up")
                .convertProtobufProperty<Plane>("supporting_plane");
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<CharacterController>("Physics3dCharacterController", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<CharacterController>::value();
        });
        cls.addProperty("type_id", [](const CharacterController& /*ctrl*/)
        {
            return entt::type_hash<CharacterController>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaCharacterController::addEntityComponent1, &LuaCharacterController::addEntityComponent2);
        luaAdd(cls, "get_entity_component", &LuaCharacterController::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaCharacterController::getEntity);
        // write only in the sol version, reading it returns nil
        cls.addProperty("delegate", [](const CharacterController& /*ctrl*/, lua_State* L)
        {
            return LuaRef{L};
        }, &LuaCharacterController::setDelegate);
        cls.addProperty("grounded", &CharacterController::isGrounded);
        cls.addProperty("ground_state", &CharacterController::getGroundState);
        cls.addProperty("position", &CharacterController::getPosition, &LuaCharacterController::setPosition);
        cls.addProperty("rotation", &CharacterController::getRotation, &LuaCharacterController::setRotation);
        cls.addProperty("linear_velocity", &CharacterController::getLinearVelocity, &LuaCharacterController::setLinearVelocity);
        cls.addProperty("ground_position", &CharacterController::getGroundPosition);
        cls.addProperty("ground_normal", &CharacterController::getGroundNormal);
        cls.addProperty("ground_velocity", &CharacterController::getGroundVelocity);
    }
} // namespace darmok::physics3d
