#include "lua/scene.hpp"
#include "lua/camera.hpp"
#include "lua/freelook.hpp"
#include "lua/glm.hpp"
#include "lua/light.hpp"
#include "lua/render_scene.hpp"
#include "lua/scene_filter.hpp"
#include "lua/scene_serialize.hpp"
#include "lua/transform.hpp"
#include "lua/utils.hpp"
#include "lua/viewport.hpp"
#include <bgfx/bgfx.h>
#include <cstddef>
#include <darmok/app.hpp>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/render_chain.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/string.hpp>
#include <darmok/transform.hpp>
#include <entt/core/fwd.hpp>
#include <entt/core/type_info.hpp>
#include <entt/entity/entity.hpp>
#include <functional>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#ifdef DARMOK_OZZ
#include "skeleton.hpp"
#endif

#ifdef DARMOK_JOLT
#include "lua/physics3d.hpp"
#include "lua/physics3d_character.hpp"
#endif

namespace darmok
{
    LuaEntityComponent::LuaEntityComponent(const LuaRef& table) noexcept
        : _table{table}
    {
    }

    entt::id_type LuaEntityComponent::getType() const
    {
        return *LuaUtils::getTypeId(_table);
    }

    LuaRef LuaEntityComponent::getReal() const
    {
        return _table;
    }

    LuaEntity::LuaEntity(Entity entity, const std::weak_ptr<Scene>& scene)
        : _entity{entity}, _scene{scene}
    {
        if(_entity == entt::null)
        {
            throw LuaError{"cannot create null entity"};
        }
    }

    std::string LuaEntity::toString() const
    {
        std::string str{"Entity(" + std::to_string(_entity)};
        if(!isValid())
        {
            str += " invalid";
        }
        return str + ")";
    }

    bool LuaEntity::isValid() const
    {
        if(_entity == entt::null)
        {
            return false;
        }
        if(auto const scene = _scene.lock())
        {
            return scene->isValidEntity(_entity);
        }
        return false;
    }

    std::shared_ptr<Scene> LuaEntity::getScene() const
    {
        if(auto scene = _scene.lock())
        {
            return scene;
        }
        throw LuaError{"scene expired"};
    }

    bool LuaEntity::operator==(const LuaEntity& other) const noexcept
    {
        if(_entity != other._entity)
        {
            return false;
        }
        if(auto const scene = _scene.lock())
        {
            if(auto const otherScene = other._scene.lock())
            {
                return scene == otherScene;
            }
        }
        return false;
    }

    bool LuaEntity::operator!=(const LuaEntity& other) const noexcept
    {
        return !operator==(other);
    }

    const Entity& LuaEntity::getReal() const
    {
        return _entity;
    }

    bool LuaEntity::removeComponent(const LuaRef& type)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            if(auto const scene = _scene.lock())
            {
                return scene->removeComponent(_entity, *typeId);
            }
        }
        return false;
    }

    bool LuaEntity::hasComponent(const LuaRef& type) const
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            if(auto const scene = _scene.lock())
            {
                return scene->hasComponent(_entity, *typeId);
            }
        }
        return false;
    }

    void LuaEntity::addLuaComponent(const LuaRef& comp)
    {
        auto const typeId = LuaUtils::getTypeId(comp).value();
        getScene()->addCustomComponent<LuaEntityComponent>(_entity, typeId, comp);
    }

    LuaRef LuaEntity::getLuaComponent(const LuaRef& type)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            if(auto const scene = _scene.lock())
            {
                auto const comp = scene->getCustomComponent<LuaEntityComponent>(_entity, *typeId);
                if(comp)
                {
                    return comp->getReal();
                }
            }
        }
        return LuaRef{type.state()};
    }

    bool LuaEntity::forEachChild(const LuaRef& callback)
    {
        auto scene = _scene.lock();
        if(!scene)
        {
            return false;
        }
        return scene->forEachChild(_entity, [callback, scene](auto entity, auto& trans) -> bool
        {
            auto const result = LuaUtils::callFunction(callback, "for each entity child", LuaEntity(entity, scene), &trans);
            return LuaUtils::checkResult<bool>(result);
        });
    }

    bool LuaEntity::forEachParent(const LuaRef& callback)
    {
        auto scene = _scene.lock();
        if(!scene)
        {
            return false;
        }
        return scene->forEachParent(_entity, [callback, scene](auto entity, auto& trans) -> bool
        {
            auto const result = LuaUtils::callFunction(callback, "for each entity parent", LuaEntity(entity, scene), &trans);
            return LuaUtils::checkResult<bool>(result);
        });
    }

    void LuaEntity::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<LuaEntity>("Entity", luaClassOptions);
        cls.addProperty("scene", &LuaEntity::getScene);
        cls.addFunction("remove_component", &LuaEntity::removeComponent);
        cls.addFunction("has_component", &LuaEntity::hasComponent);
        cls.addFunction("add_lua_component", &LuaEntity::addLuaComponent);
        cls.addFunction("get_lua_component", &LuaEntity::getLuaComponent);
        cls.addFunction("for_each_child", &LuaEntity::forEachChild);
        cls.addFunction("for_each_parent", &LuaEntity::forEachParent);
        cls.addFunction("__tostring", &LuaEntity::toString);
    }

    bool LuaScene::removeSceneComponent(Scene& scene, const LuaRef& type)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            return LuaUtils::unwrapExpected(scene.removeSceneComponent(typeId.value()));
        }
        return false;
    }

    bool LuaScene::hasSceneComponent(const Scene& scene, const LuaRef& type)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            return scene.hasSceneComponent(typeId.value());
        }
        return false;
    }

    void LuaScene::addLuaSceneComponent(Scene& sceneRef, const LuaRef& table)
    {
        auto scene = sceneRef.shared_from_this();
        auto comp = std::make_unique<LuaSceneComponent>(table, scene);
        LuaUtils::unwrapExpected(scene->addSceneComponent(std::move(comp)), "adding scene component");
    }

    LuaRef LuaScene::getLuaSceneComponent(Scene& scene, const LuaRef& type)
    {
        if(auto typeId = LuaUtils::getTypeId(type))
        {
            if(auto const comp = scene.getSceneComponent(*typeId))
            {
                auto const& luaComp = static_cast<LuaSceneComponent&>(*comp);
                return luaComp.getReal();
            }
        }
        return LuaRef{type.state()};
    }

    LuaEntity LuaScene::createEntity1(Scene& sceneRef)
    {
        auto scene = sceneRef.shared_from_this();
        return {scene->createEntity(), scene};
    }

    LuaEntity LuaScene::createEntity2(Scene& sceneRef, LuaEntity& parent)
    {
        auto scene = sceneRef.shared_from_this();
        auto const entity = scene->createEntity();
        auto& parentTrans = scene->getOrAddComponent<Transform>(parent.getReal());
        scene->addComponent<Transform>(entity).setParent(parentTrans);
        return {entity, scene};
    }

    LuaEntity LuaScene::createEntity3(Scene& sceneRef, Transform& parent)
    {
        auto scene = sceneRef.shared_from_this();
        auto const entity = scene->createEntity();
        scene->addComponent<Transform>(entity).setParent(parent);
        return {entity, scene};
    }

    LuaEntity LuaScene::createEntity4(Scene& sceneRef, LuaEntity& parent, const LuaTableArg<glm::vec3>& position)
    {
        auto scene = sceneRef.shared_from_this();
        auto const entity = scene->createEntity();
        auto& parentTrans = scene->getOrAddComponent<Transform>(parent.getReal());
        auto& trans = scene->addComponent<Transform>(entity, position);
        trans.setParent(parentTrans);
        return {entity, scene};
    }

    LuaEntity LuaScene::createEntity5(Scene& sceneRef, Transform& parent, const LuaTableArg<glm::vec3>& position)
    {
        auto scene = sceneRef.shared_from_this();
        auto const entity = scene->createEntity();
        auto& trans = scene->addComponent<Transform>(entity, position);
        trans.setParent(parent);
        return {entity, scene};
    }

    LuaEntity LuaScene::createEntity6(Scene& sceneRef, const LuaTableArg<glm::vec3>& position)
    {
        auto scene = sceneRef.shared_from_this();
        auto const entity = scene->createEntity();
        scene->addComponent<Transform>(entity, position);
        return {entity, scene};
    }

    void LuaScene::destroyEntity(Scene& scene, const LuaEntity& entity)
    {
        scene.destroyEntity(entity.getReal());
    }

    namespace
    {
        // luabridge does not expose the pointer held by a userdata
        struct LuaUserdataAccess final : luabridge::detail::Userdata
        {
            static void* getPointer(luabridge::detail::Userdata* ud) noexcept
            {
                return static_cast<LuaUserdataAccess*>(ud)->luabridge::detail::Userdata::getPointer();
            }
        };
    } // namespace

    std::optional<LuaEntity> LuaScene::getEntity(Scene& sceneRef, const LuaRef& comp)
    {
        auto scene = sceneRef.shared_from_this();
        if(!comp.isUserdata())
        {
            return std::nullopt;
        }
        LuaRef const typeIdRef = comp["type_id"];
        if(!typeIdRef.isNumber())
        {
            return std::nullopt;
        }
        auto const typeId = typeIdRef.unsafe_cast<entt::id_type>();
        auto* L = comp.state();
        comp.push();
        void* ptr = LuaUserdataAccess::getPointer(static_cast<luabridge::detail::Userdata*>(lua_touserdata(L, -1)));
        lua_pop(L, 1);
        auto const entity = scene->getEntity(typeId, ptr);
        if(entity == entt::null)
        {
            return std::nullopt;
        }
        return LuaEntity{entity, scene};
    }

    std::optional<Viewport> LuaScene::getViewport(const Scene& scene)
    {
        return scene.getViewport();
    }

    void LuaScene::setViewport(Scene& scene, std::optional<LuaTableArg<Viewport>> vp)
    {
        if(vp)
        {
            scene.setViewport(vp->value);
        }
        else
        {
            scene.setViewport(std::nullopt);
        }
    }

    void LuaScene::setUpdateFilter(Scene& scene, const LuaRef& filter)
    {
        scene.setUpdateFilter(LuaEntityFilter::create(filter));
    }

    bool LuaScene::forEachEntity(Scene& sceneRef, const LuaRef& callback)
    {
        auto scene = sceneRef.shared_from_this();
        return scene->forEachEntity([callback, scene](auto entity) -> bool
        {
            auto const result = LuaUtils::callFunction(callback, "for each entity", LuaEntity(entity, scene));
            return LuaUtils::checkResult<bool>(result);
        });
    }

    void LuaScene::bind(lua_State* L)
    {
        LuaEntityFilter::bind(L);
        LuaSceneAppComponent::bind(L);
        LuaSceneLoader::bind(L);
        LuaSceneDefinition::bind(L);
        LuaTransform::bind(L);
        LuaCamera::bind(L);
        LuaEntity::bind(L);
        LuaRenderable::bind(L);
        LuaFreelookController::bind(L);

#ifdef DARMOK_OZZ
        LuaSkeletalAnimator::bind(L);
        LuaRenderableSkeleton::bind(L);
        LuaSkinnable::bind(L);
        LuaSkeletalAnimationSceneComponent::bind(L);
#endif

#ifdef DARMOK_JOLT
        physics3d::LuaPhysicsSystem::bind(L);
        physics3d::LuaPhysicsBody::bind(L);
        physics3d::LuaCharacterController::bind(L);
#endif

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Scene>("Scene", luaClassOptions);
        luaAdd(cls, "create_entity", &LuaScene::createEntity1, &LuaScene::createEntity2, &LuaScene::createEntity3, &LuaScene::createEntity4, &LuaScene::createEntity5, &LuaScene::createEntity6);
        luaAdd(cls, "destroy_entity", &LuaScene::destroyEntity);
        luaAdd(cls, "get_entity", luaResolve<std::optional<LuaEntity>(Scene&, const LuaRef&)>(&LuaScene::getEntity));
        cls.addFunction("__tostring", &Scene::toString);
        luaAdd(cls, "has_component", &LuaScene::hasSceneComponent);
        luaAdd(cls, "remove_component", &LuaScene::removeSceneComponent);
        luaAdd(cls, "add_lua_component", &LuaScene::addLuaSceneComponent);
        luaAdd(cls, "get_lua_component", &LuaScene::getLuaSceneComponent);
        luaAdd(cls, "for_each_entity", &LuaScene::forEachEntity);
        cls.addProperty("viewport", &LuaScene::getViewport, &LuaScene::setViewport);
        cls.addProperty("current_viewport", &Scene::getCurrentViewport);
        cls.addProperty("render_chain", [](Scene& scene) -> RenderChain&
        {
            return scene.getRenderChain();
        });
        cls.addProperty("name", &Scene::getName, [](Scene& scene, const std::string& name)
        {
            scene.setName(name);
        });
        cls.addProperty("paused", &Scene::isPaused, [](Scene& scene, bool paused)
        {
            scene.setPaused(paused);
        });
        cls.addProperty("update_filter", &Scene::getUpdateFilter, &LuaScene::setUpdateFilter);
    }

    LuaSceneComponent::LuaSceneComponent(const LuaRef& table, const std::weak_ptr<Scene>& scene) noexcept
        : _table{table}, _scene{scene}
    {
    }

    LuaRef LuaSceneComponent::getReal() const
    {
        return _table;
    }

    const LuaTableDelegateDefinition LuaSceneComponent::_initDef{"init", "scene component init"};
    const LuaTableDelegateDefinition LuaSceneComponent::_shutdownDef{"shutdown", "scene component shutdown"};
    const LuaTableDelegateDefinition LuaSceneComponent::_renderResetDef{"render_reset", "scene component render reset"};
    const LuaTableDelegateDefinition LuaSceneComponent::_updateDef{"update", "scene component update"};

    expected<void, std::string> LuaSceneComponent::init(Scene& /*scene*/, App& /*app*/) noexcept
    {
        if(auto scene = _scene.lock())
        {
            return _initDef.tryRun(_table, scene);
        }

        return unexpected<std::string>{"scene expired in lua scene component init"};
    }

    expected<void, std::string> LuaSceneComponent::shutdown() noexcept
    {
        return _shutdownDef.tryRun(_table);
    }

    expected<bgfx::ViewId, std::string> LuaSceneComponent::renderReset(bgfx::ViewId viewId) noexcept
    {
        if(!_renderResetDef.valid(_table))
        {
            return viewId;
        }
        return _renderResetDef.tryGet<bgfx::ViewId>(_table, viewId);
    }

    expected<void, std::string> LuaSceneComponent::update(float deltaTime) noexcept
    {
        return _updateDef.tryRun(_table, deltaTime);
    }

    SceneAppComponent& LuaSceneAppComponent::addAppComponent1(App& app)
    {
        return LuaUtils::unwrapExpected(app.addComponent<SceneAppComponent>());
    }

    SceneAppComponent& LuaSceneAppComponent::addAppComponent2(App& app, const std::shared_ptr<Scene>& scene)
    {
        return LuaUtils::unwrapExpected(app.addComponent<SceneAppComponent>(scene));
    }

    SceneAppComponent* LuaSceneAppComponent::getAppComponent(App& app)
    {
        return app.getComponent<SceneAppComponent>().ptr();
    }

    std::shared_ptr<Scene> LuaSceneAppComponent::getScene1(const SceneAppComponent& comp)
    {
        return getScene2(comp, 0);
    }

    std::shared_ptr<Scene> LuaSceneAppComponent::getScene2(const SceneAppComponent& comp, size_t i)
    {
        return comp.getScene(i);
    }

    void LuaSceneAppComponent::setScene1(SceneAppComponent& comp, const std::shared_ptr<Scene>& scene)
    {
        setScene2(comp, scene, 0);
    }

    void LuaSceneAppComponent::setScene2(SceneAppComponent& comp, const std::shared_ptr<Scene>& scene, size_t i)
    {
        LuaUtils::unwrapExpected(comp.setScene(scene, i), "setting scene");
    }

    std::shared_ptr<Scene> LuaSceneAppComponent::addScene1(SceneAppComponent& comp)
    {
        return comp.addScene();
    }

    void LuaSceneAppComponent::addScene2(SceneAppComponent& comp, const std::shared_ptr<Scene>& scene)
    {
        LuaUtils::unwrapExpected(comp.addScene(scene), "setting scene");
    }

    void LuaSceneAppComponent::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<SceneAppComponent>("SceneAppComponent", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<SceneAppComponent>::value();
        });
        cls.addProperty("type_id", [](const SceneAppComponent& /*comp*/)
        {
            return entt::type_hash<SceneAppComponent>::value();
        });
        luaAdd(cls, "add_app_component", &LuaSceneAppComponent::addAppComponent1, &LuaSceneAppComponent::addAppComponent2);
        luaAdd(cls, "get_app_component", &LuaSceneAppComponent::getAppComponent);
        cls.addProperty("scene", &LuaSceneAppComponent::getScene1, &LuaSceneAppComponent::setScene1);
        luaAdd(cls, "get_scene", &LuaSceneAppComponent::getScene1, &LuaSceneAppComponent::getScene2);
        luaAdd(cls, "set_scene", &LuaSceneAppComponent::setScene1, &LuaSceneAppComponent::setScene2);
        luaAdd(cls, "add_scene", &LuaSceneAppComponent::addScene1, &LuaSceneAppComponent::addScene2);
        cls.addProperty("paused", &SceneAppComponent::isPaused, [](SceneAppComponent& comp, bool paused)
        {
            comp.setPaused(paused);
        });
    }
} // namespace darmok
