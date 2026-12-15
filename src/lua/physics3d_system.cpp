#include "lua/physics3d.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/physics3d.hpp>
#include <darmok/protobuf/math.pb.h>
#include <darmok/shape.hpp>
#include <darmok/transform.hpp>
#include <entt/core/type_info.hpp>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace darmok::physics3d
{
    LuaCollisionListener::LuaCollisionListener(const LuaRef& table) noexcept
        : _table(LuaUtils::mainRef(table))
    {
    }

    LuaRef LuaCollisionListener::getReal() const
    {
        return _table;
    }

    const LuaTableDelegateDefinition LuaCollisionListener::_enterDef("on_collision_enter", "running physics collision enter");
    const LuaTableDelegateDefinition LuaCollisionListener::_stayDef("on_collision_stay", "running physics collision stay");
    const LuaTableDelegateDefinition LuaCollisionListener::_exitDef("on_collision_exit", "running physics collision exit");

    expected<void, std::string> LuaCollisionListener::onCollisionEnter(PhysicsBody& body1, PhysicsBody& body2, const Collision& collision) noexcept
    {
        return _enterDef.tryRun(_table, body1, body2, collision);
    }

    expected<void, std::string> LuaCollisionListener::onCollisionStay(PhysicsBody& body1, PhysicsBody& body2, const Collision& collision) noexcept
    {
        return _stayDef.tryRun(_table, body1, body2, collision);
    }

    expected<void, std::string> LuaCollisionListener::onCollisionExit(PhysicsBody& body1, PhysicsBody& body2) noexcept
    {
        return _exitDef.tryRun(_table, body1, body2);
    }

    LuaCollisionListenerFilter::LuaCollisionListenerFilter(const LuaRef& table) noexcept
        : _table(table), _type(entt::type_hash<LuaCollisionListener>::value())
    {
    }

    bool LuaCollisionListenerFilter::operator()(const ICollisionListener& listener) const noexcept
    {
        return listener.getCollisionListenerType() == _type && static_cast<const LuaCollisionListener&>(listener).getReal() == _table;
    }

    LuaPhysicsUpdater::LuaPhysicsUpdater(const LuaRef& obj) noexcept
        : _delegate{obj, "fixed_update", "running fixed updater"}
    {
    }

    const LuaDelegate& LuaPhysicsUpdater::getDelegate() const
    {
        return _delegate;
    }

    expected<void, std::string> LuaPhysicsUpdater::fixedUpdate(float fixedDeltaTime) noexcept
    {
        return _delegate.tryRun(fixedDeltaTime);
    }

    LuaPhysicsUpdaterFilter::LuaPhysicsUpdaterFilter(const LuaRef& obj) noexcept
        : _object(obj), _type(entt::type_hash<LuaPhysicsUpdater>::value())
    {
    }

    bool LuaPhysicsUpdaterFilter::operator()(const IPhysicsUpdater& updater) const noexcept
    {
        return updater.getPhysicsUpdaterType() == _type && static_cast<const LuaPhysicsUpdater&>(updater).getDelegate() == _object;
    }

    PhysicsSystem& LuaPhysicsSystem::addUpdater(PhysicsSystem& system, const LuaRef& obj)
    {
        auto updater = std::make_unique<LuaPhysicsUpdater>(obj);
        if(updater->getDelegate())
        {
            return system.addUpdater(std::move(updater));
        }
        return system;
    }

    bool LuaPhysicsSystem::removeUpdater(PhysicsSystem& system, const LuaRef& obj)
    {
        return system.removeUpdaters(LuaPhysicsUpdaterFilter(obj)) > 0;
    }

    PhysicsSystem& LuaPhysicsSystem::addListener(PhysicsSystem& system, const LuaRef& table)
    {
        return system.addListener(std::make_unique<LuaCollisionListener>(table));
    }

    bool LuaPhysicsSystem::removeListener(PhysicsSystem& system, const LuaRef& table)
    {
        return system.removeListeners(LuaCollisionListenerFilter(table)) > 0;
    }

    Transform* LuaPhysicsSystem::getRootTransform(const PhysicsSystem& system)
    {
        return const_cast<PhysicsSystem&>(system).getRootTransform().ptr();
    }

    void LuaPhysicsSystem::setRootTransform(PhysicsSystem& system, Transform* root)
    {
        system.setRootTransform(root);
    }

    bool LuaPhysicsSystem::isValidEntity(PhysicsSystem& system, LuaEntity& entity)
    {
        return system.isValidEntity(entity.getReal());
    }

    std::optional<RaycastHit> LuaPhysicsSystem::raycast1(const PhysicsSystem& system, const Ray& ray)
    {
        return system.raycast(ray);
    }

    std::optional<RaycastHit> LuaPhysicsSystem::raycast2(const PhysicsSystem& system, const Ray& ray, LayerMask layers)
    {
        return system.raycast(ray, layers);
    }

    std::vector<RaycastHit> LuaPhysicsSystem::raycastAll1(const PhysicsSystem& system, const Ray& ray)
    {
        return system.raycastAll(ray);
    }

    std::vector<RaycastHit> LuaPhysicsSystem::raycastAll2(const PhysicsSystem& system, const Ray& ray, LayerMask layers)
    {
        return system.raycastAll(ray, layers);
    }

    void LuaPhysicsSystem::activateBodies1(PhysicsSystem& system, const BoundingBox& bbox)
    {
        system.activateBodies(bbox);
    }

    void LuaPhysicsSystem::activateBodies2(PhysicsSystem& system, const BoundingBox& bbox, LayerMask layers)
    {
        system.activateBodies(bbox, layers);
    }

    expected<std::reference_wrapper<PhysicsSystem>, std::string> LuaPhysicsSystem::addSceneComponent1(Scene& scene)
    {
        return scene.addSceneComponent<PhysicsSystem>();
    }

    expected<std::reference_wrapper<PhysicsSystem>, std::string> LuaPhysicsSystem::addSceneComponent2(Scene& scene, const Definition& def)
    {
        return scene.addSceneComponent<PhysicsSystem>(def);
    }

    expected<std::reference_wrapper<PhysicsSystem>, std::string> LuaPhysicsSystem::addSceneComponent3(Scene& scene, const Definition& def, bx::AllocatorI& alloc)
    {
        return scene.addSceneComponent<PhysicsSystem>(def, alloc);
    }

    PhysicsSystem* LuaPhysicsSystem::getSceneComponent(Scene& scene)
    {
        return scene.getSceneComponent<PhysicsSystem>().ptr();
    }

    void LuaPhysicsSystem::bind(lua_State* L)
    {
        {
            auto def = luabridge::getGlobalNamespace(L).beginClass<Definition>("Physics3dSystemDefinition", luaClassOptions);
            def.addConstructor(luaFactory<Definition>(&PhysicsSystem::createDefinition));
            LuaProtobufUtils::basicProperties<Definition>(def);
            LuaProtobufUtils::messageProperty<Definition, darmok::protobuf::Vec3>(def, "gravity");
        }

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Collision>("Physics3DCollision", luaClassOptions);
            cls.addProperty("normal", [](const Collision& c)
            {
                return c.normal;
            });
            cls.addProperty("contacts", [](const Collision& c)
            {
                return c.contacts;
            });
            cls.addFunction("__tostring", &Collision::toString);
        }

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<RaycastHit>("Physics3DRaycastHit", luaClassOptions);
            cls.addProperty("body", [](const RaycastHit& hit) -> PhysicsBody*
            {
                return &hit.body.get();
            });
            cls.addProperty("distance", [](const RaycastHit& h)
            {
                return h.distance;
            });
            cls.addProperty("factor", [](const RaycastHit& h)
            {
                return h.factor;
            });
            cls.addProperty("point", [](const RaycastHit& h)
            {
                return h.point;
            });
            cls.addFunction("__tostring", &RaycastHit::toString);
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<PhysicsSystem>("Physics3dSystem", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<PhysicsSystem>::value();
        });
        cls.addProperty("type_id", [](const PhysicsSystem& /*system*/)
        {
            return entt::type_hash<PhysicsSystem>::value();
        });
        cls.addProperty("paused", &PhysicsSystem::isPaused, luaSetter(&PhysicsSystem::setPaused));
        cls.addFunction("is_valid_entity", &LuaPhysicsSystem::isValidEntity);
        cls.addFunction("add_updater", &LuaPhysicsSystem::addUpdater);
        cls.addFunction("remove_updater", &LuaPhysicsSystem::removeUpdater);
        cls.addFunction("add_listener", &LuaPhysicsSystem::addListener);
        cls.addFunction("remove_listener", &LuaPhysicsSystem::removeListener);
        cls.addProperty("root_transform", &LuaPhysicsSystem::getRootTransform, &LuaPhysicsSystem::setRootTransform);
        cls.addProperty("gravity", &PhysicsSystem::getGravity);
        cls.addFunction("raycast", &LuaPhysicsSystem::raycast1, &LuaPhysicsSystem::raycast2);
        cls.addFunction("raycast_all", &LuaPhysicsSystem::raycastAll1, &LuaPhysicsSystem::raycastAll2);
        cls.addFunction("activate_bodies", &LuaPhysicsSystem::activateBodies1, &LuaPhysicsSystem::activateBodies2);
        cls.addStaticFunction("get_scene_component", &LuaPhysicsSystem::getSceneComponent);
        cls.addStaticFunction("add_scene_component", &LuaPhysicsSystem::addSceneComponent1, &LuaPhysicsSystem::addSceneComponent2);
    }
} // namespace darmok::physics3d
