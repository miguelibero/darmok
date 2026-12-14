#include "lua/transform.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene.hpp"
#include "lua/scene_serialize.hpp"

#include "lua/glm.hpp"
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/math.pb.h>
#include <darmok/protobuf/scene.pb.h>
#include <darmok/transform.hpp>
#include <entt/core/type_info.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/fwd.hpp>
#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <optional>
#include <utility>

namespace darmok
{
    Transform* LuaTransform::getParent(const Transform& trans)
    {
        return trans.getParent().ptr();
    }

    void LuaTransform::setParent(Transform& trans, Transform* parent)
    {
        trans.setParent(parent);
    }

    glm::vec3 LuaTransform::worldToLocalPoint(const Transform& trans, const LuaTableArg<glm::vec3>& v)
    {
        return trans.worldToLocalPoint(v);
    }

    glm::vec3 LuaTransform::localToWorldPoint(const Transform& trans, const LuaTableArg<glm::vec3>& v)
    {
        return trans.localToWorldPoint(v);
    }

    void LuaTransform::setPosition(Transform& trans, const LuaTableArg<glm::vec3>& v)
    {
        trans.setPosition(v);
    }

    void LuaTransform::setEulerAngles(Transform& trans, const LuaTableArg<glm::vec3>& v)
    {
        trans.setEulerAngles(v);
    }

    void LuaTransform::setRotation(Transform& trans, const LuaTableArg<glm::quat>& v)
    {
        trans.setRotation(v);
    }

    void LuaTransform::setForward(Transform& trans, const LuaTableArg<glm::vec3>& v)
    {
        trans.setForward(v);
    }

    void LuaTransform::setScale(Transform& trans, const LuaTableBroadcastArg<glm::vec3>& v)
    {
        trans.setScale(v);
    }

    void LuaTransform::setLocalMatrix(Transform& trans, const LuaTableArg<glm::mat4>& v)
    {
        trans.setLocalMatrix(v);
    }

    Transform& LuaTransform::lookDir1(Transform& trans, const LuaTableArg<glm::vec3>& v)
    {
        return trans.lookDir(v);
    }

    Transform& LuaTransform::lookDir2(Transform& trans, const LuaTableArg<glm::vec3>& v, const LuaTableArg<glm::vec3>& up)
    {
        return trans.lookDir(v, up);
    }

    Transform& LuaTransform::lookAt1(Transform& trans, const LuaTableArg<glm::vec3>& v)
    {
        return trans.lookAt(v);
    }

    Transform& LuaTransform::lookAt2(Transform& trans, const LuaTableArg<glm::vec3>& v, const LuaTableArg<glm::vec3>& up)
    {
        return trans.lookAt(v, up);
    }

    Transform& LuaTransform::rotate1(Transform& trans, float x, float y, float z)
    {
        return trans.rotate(glm::vec3(x, y, z));
    }

    Transform& LuaTransform::rotate2(Transform& trans, const LuaTableArg<glm::vec3>& v)
    {
        return trans.rotate(v);
    }

    Transform& LuaTransform::rotateAround(Transform& trans, const LuaTableArg<glm::vec3>& point, const LuaTableArg<glm::vec3>& axis, float angle)
    {
        return trans.rotateAround(point, axis, angle);
    }

    Transform& LuaTransform::addEntityComponent1(LuaEntity& entity)
    {
        return entity.addComponent<Transform>();
    }

    Transform& LuaTransform::addEntityComponent2(LuaEntity& entity, const LuaTableArg<glm::vec3>& pos)
    {
        return entity.addComponent<Transform>(pos);
    }

    Transform* LuaTransform::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<Transform>().ptr();
    }

    std::optional<LuaEntity> LuaTransform::getEntity(const Transform& trans, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, trans);
    }

    void LuaTransform::bind(lua_State* L)
    {
        {
            auto def = luabridge::getGlobalNamespace(L).beginClass<Transform::Definition>("TransformDefinition", luaClassOptions);
            def.addConstructor(luaFactory<Transform::Definition>([]
            {
                return Transform::createDefinition();
            }));
            luaAdd(def, "get_entity_component", [](LuaEntityDefinition& entity)
            {
                return entity.getComponent<Transform::Definition>();
            });
            LuaProtobufBinding{std::move(def)}
                .protobufProperty<protobuf::Vec3>("position")
                .protobufProperty<protobuf::Quat>("rotation")
                .protobufProperty<protobuf::Vec3>("scale");
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Transform>("Transform", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<Transform>::value();
        });
        cls.addProperty("type_id", [](const Transform& /*trans*/)
        {
            return entt::type_hash<Transform>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaTransform::addEntityComponent1, &LuaTransform::addEntityComponent2);
        luaAdd(cls, "get_entity_component", &LuaTransform::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaTransform::getEntity);
        cls.addFunction("reset", &Transform::reset);

        cls.addProperty("name", &Transform::getName, [](Transform& trans, const std::string& name)
        {
            trans.setName(name);
        });
        cls.addProperty("position", &Transform::getPosition, &LuaTransform::setPosition);
        cls.addProperty("world_position", &Transform::getWorldPosition);
        cls.addProperty("world_rotation", &Transform::getWorldRotation);
        cls.addProperty("rotation", &Transform::getRotation, &LuaTransform::setRotation);
        cls.addProperty("euler_angles", &Transform::getEulerAngles, &LuaTransform::setEulerAngles);
        cls.addProperty("forward", &Transform::getForward);
        cls.addProperty("right", &Transform::getRight);
        cls.addProperty("up", &Transform::getUp);
        cls.addProperty("scale", &Transform::getScale, &LuaTransform::setScale);
        cls.addProperty("matrix", &Transform::getLocalMatrix, &LuaTransform::setLocalMatrix);
        cls.addProperty("world_matrix", &Transform::getWorldMatrix);
        cls.addProperty("world_inverse", &Transform::getWorldInverse);
        cls.addProperty("local_to_world_matrix", &Transform::getWorldMatrix);
        cls.addProperty("world_to_local_matrix", &Transform::getWorldInverse);
        cls.addProperty("parent", &LuaTransform::getParent, &LuaTransform::setParent);
        luaAdd(cls, "rotate", &LuaTransform::rotate1, &LuaTransform::rotate2);
        luaAdd(cls, "rotate_around", &LuaTransform::rotateAround);
        luaAdd(cls, "look_dir", &LuaTransform::lookDir1, &LuaTransform::lookDir2);
        luaAdd(cls, "look_at", &LuaTransform::lookAt1, &LuaTransform::lookAt2);
        luaAdd(cls, "world_to_local_point", &LuaTransform::worldToLocalPoint);
        luaAdd(cls, "local_to_world_point", &LuaTransform::localToWorldPoint);
        cls.addFunction("__tostring", &Transform::toString);
    }
} // namespace darmok
