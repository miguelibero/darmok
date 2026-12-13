#include "detail/scene.hpp"
#include <darmok/asset.hpp>
#include <darmok/camera.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/string.hpp>
#include <darmok/transform.hpp>
#include <darmok/utils.hpp>
#include <darmok/window.hpp>

#include <format>
#include <glm/gtc/type_ptr.hpp>

#include "detail/camera.hpp"
#include <algorithm>
#include <bgfx/bgfx.h>
#include <cstddef>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/transform_fwd.hpp>
#include <entt/core/fwd.hpp>
#include <entt/entity/entity.hpp>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace darmok
{
    SceneImpl::SceneImpl(Scene& scene) noexcept
        : _scene{scene}, _renderChain{*this}, _pendingDestroyFilter{{}, EntityFilterOperation::Or}
    {
    }

    entt::id_type SceneImpl::getId() const noexcept
    {
        return getPtrId(this);
    }

    SceneImpl::~SceneImpl() noexcept = default;

    std::string SceneImpl::toString() const noexcept
    {
        return "Scene(" + getDescName() + ")";
    }

    std::string SceneImpl::getDescName() const noexcept
    {
        if(!_name.empty())
        {
            return _name;
        }
        return StringUtils::format("{:X}", getId());
    }

    expected<void, std::string> SceneImpl::addSceneComponent(std::unique_ptr<ISceneComponent>&& component) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(auto type = component->getSceneComponentType())
            {
                auto result = removeSceneComponent(type->hash());
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
            }
            if(_app)
            {
                auto result = component->init(_scene, _app.value());
                if(!result)
                {
                    return result;
                }
            }
            _components.emplace_back(std::move(component));
            return {};
        });
    }

    expected<bool, std::string> SceneImpl::removeSceneComponent(entt::id_type type) noexcept
    {
        auto const itr = findSceneComponent(type);
        if(itr == _components.end())
        {
            return false;
        }
        auto result = (*itr)->shutdown();
        _components.erase(itr);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        return true;
    }

    bool SceneImpl::hasSceneComponent(entt::id_type type) const noexcept
    {
        auto const itr = findSceneComponent(type);
        return itr != _components.end();
    }

    OptionalRef<ISceneComponent> SceneImpl::getSceneComponent(entt::id_type type) noexcept
    {
        auto const itr = findSceneComponent(type);
        if(itr == _components.end())
        {
            return nullptr;
        }
        return **itr;
    }

    OptionalRef<const ISceneComponent> SceneImpl::getSceneComponent(entt::id_type type) const noexcept
    {
        auto const itr = findSceneComponent(type);
        if(itr == _components.end())
        {
            return nullptr;
        }
        return **itr;
    }

    struct SceneComponentTypeHashFinder final
    {
        entt::id_type type;

        bool operator()(const std::shared_ptr<ISceneComponent>& comp) const noexcept
        {
            if(auto typeInfo = comp->getSceneComponentType())
            {
                return typeInfo->hash() == type;
            }
            return false;
        }
    };

    SceneImpl::Components SceneImpl::copySceneComponents() const noexcept
    {
        return _components;
    }

    SceneImpl::Components::iterator SceneImpl::findSceneComponent(entt::id_type type) noexcept
    {
        return std::ranges::find_if(_components,
                                    SceneComponentTypeHashFinder{type});
    }

    SceneImpl::Components::const_iterator SceneImpl::findSceneComponent(entt::id_type type) const noexcept
    {
        return std::ranges::find_if(_components,
                                    SceneComponentTypeHashFinder{type});
    }

    SceneComponentRefs SceneImpl::getSceneComponents() noexcept
    {
        SceneComponentRefs comps;
        comps.reserve(_components.size());
        for(auto const& comp : _components)
        {
            comps.emplace_back(*comp);
        }
        return comps;
    }

    ConstSceneComponentRefs SceneImpl::getSceneComponents() const noexcept
    {
        ConstSceneComponentRefs comps;
        comps.reserve(_components.size());
        for(const auto& comp : _components)
        {
            comps.emplace_back(*comp);
        }
        return comps;
    }

    EntityRegistry& SceneImpl::getRegistry() noexcept
    {
        return _registry;
    }

    const EntityRegistry& SceneImpl::getRegistry() const noexcept
    {
        return _registry;
    }

    RenderChain& SceneImpl::getRenderChain() noexcept
    {
        return _renderChain;
    }

    const RenderChain& SceneImpl::getRenderChain() const noexcept
    {
        return _renderChain;
    }

    const std::optional<Viewport>& SceneImpl::getViewport() const noexcept
    {
        return _viewport;
    }

    void SceneImpl::setViewport(const std::optional<Viewport>& vport) noexcept
    {
        if(_viewport == vport)
        {
            return;
        }
        _viewport = vport;
        if(_app)
        {
            _app->requestRenderReset();
        }
    }

    Viewport SceneImpl::getCurrentViewport() const noexcept
    {
        if(_viewport)
        {
            return *_viewport;
        }
        if(_app)
        {
            return {_app->getWindow().getPixelSize()};
        }
        return {};
    }

    void SceneImpl::setName(const std::string& name) noexcept
    {
        _name = name;
    }

    const std::string& SceneImpl::getName() const noexcept
    {
        return _name;
    }

    void SceneImpl::setPaused(bool paused) noexcept
    {
        _paused = paused;
    }

    bool SceneImpl::isPaused() const noexcept
    {
        return _paused;
    }

    std::vector<Entity> SceneImpl::getRootEntities() const noexcept
    {
        std::vector<Entity> roots;
        for(auto const entity : _scene.getEntities<Transform>())
        {
            if(!_scene.getComponent<const Transform>(entity)->getParent())
            {
                roots.push_back(entity);
            }
        }
        return roots;
    }

    expected<void, std::string> SceneImpl::init(App& app) noexcept
    {
        if(_app == app)
        {
            return {};
        }

        if(_app)
        {
            auto result = shutdown();
            if(!result)
            {
                return result;
            }
        }

        _app = app;
        auto result = _renderChain.init();
        if(!result)
        {
            return result;
        }
        std::vector<std::string> errors;
        for(auto const& comp : copySceneComponents())
        {
            auto result = comp->init(_scene, app);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }

        auto& cams = _registry.storage<Camera>();
        for(auto& cam : std::views::reverse(cams))
        {
            auto result = cam.init(_scene, app);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }

        _registry.on_construct<Camera>().connect<&SceneImpl::onCameraConstructed>(*this);
        _registry.on_destroy<Camera>().connect<&SceneImpl::onCameraDestroyed>(*this);

        return StringUtils::joinExpectedErrors(errors);
    }

    Viewport SceneImpl::getRenderChainViewport() const noexcept
    {
        return getCurrentViewport();
    }

    void SceneImpl::onRenderChainChanged() noexcept
    {
        if(_app)
        {
            _app->requestRenderReset();
        }
    }

    expected<void, std::string> SceneImpl::onCameraConstructed(EntityRegistry& registry, Entity entity) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(_app)
            {
                auto& cam = registry.get<Camera>(entity);
                return cam.init(_scene, _app.value());
            }
            return {};
        });
    }

    expected<void, std::string> SceneImpl::onCameraDestroyed(EntityRegistry& registry, Entity entity) noexcept
    {
        if(_app)
        {
            auto& cam = registry.get<Camera>(entity);
            return cam.shutdown();
        }
        return {};
    }

    expected<void, std::string> SceneImpl::render() noexcept
    {
        auto& cams = _registry.storage<Camera>();
        std::vector<std::string> errors;
        for(auto& cam : std::views::reverse(cams))
        {
            auto result = cam.render();
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        auto result = _renderChain.render();
        if(!result)
        {
            errors.push_back(std::move(result).error());
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> SceneImpl::shutdown() noexcept
    {
        _registry.clear();
        std::vector<std::string> errors;
        auto components = copySceneComponents();
        for(auto& component : std::views::reverse(components))
        {
            auto result = component->shutdown();
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        auto result = _renderChain.shutdown();
        if(!result)
        {
            errors.push_back(std::move(result).error());
        }

        _registry.on_construct<Camera>().disconnect<&SceneImpl::onCameraConstructed>(*this);
        _registry.on_destroy<Camera>().disconnect<&SceneImpl::onCameraDestroyed>(*this);

        _app.reset();
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<bgfx::ViewId, std::string> SceneImpl::renderReset(bgfx::ViewId viewId) noexcept
    {
        return catchExceptions([&] -> expected<bgfx::ViewId, std::string>
        {
            auto beforeResult = _renderChain.beforeRenderReset(viewId);
            if(!beforeResult)
            {
                return unexpected{std::move(beforeResult).error()};
            }

            viewId = beforeResult.value();

            auto components = copySceneComponents();
            for(auto& component : std::views::reverse(components))
            {
                auto result = component->renderReset(viewId);
                if(!result)
                {
                    return result;
                }
                viewId = result.value();
            }

            // iteration in reverse to maintain the order in which the cameras where added
            auto& cams = _registry.storage<Camera>();
            for(auto& cam : std::views::reverse(cams))
            {
                auto result = cam.renderReset(viewId);
                if(!result)
                {
                    return result;
                }
                viewId = result.value();
            }

            auto result = _renderChain.renderReset(viewId);
            if(!result)
            {
                return result;
            }
            viewId = result.value();
            return viewId;
        });
    }

    void SceneImpl::destroyEntityImmediate(Entity entity, bool destroyChildren) noexcept
    {
        // forEachChild skips entities without a transform, so always include the entity itself
        std::vector<Entity> entities{entity};
        if(destroyChildren)
        {
            _scene.forEachChild(entity, [&entities, entity](auto child, auto& /* trans */)
            {
                if(child != entity)
                {
                    entities.push_back(child);
                }
                return false;
            });
        }
        for(auto const& e : entities)
        {
            if(_registry.valid(e))
            {
                _registry.destroy(e);
            }
        }
    }

    void SceneImpl::destroyEntitiesImmediate() noexcept
    {
        _registry.clear();
        _registry.storage<Entity>().clear();
    }

    void SceneImpl::destroyEntitiesImmediate(const EntityFilter& filter) noexcept
    {
        for(auto const entity : _scene.getEntities(filter))
        {
            _registry.destroy(entity);
        }
    }

    void SceneImpl::destroyPendingEntities() noexcept
    {
        if(_pendingDestroyAll)
        {
            _pendingDestroyAll = false;
            destroyEntitiesImmediate();
            return;
        }
        if(!_pendingDestroyFilter.empty())
        {
            // take the filter before clearing it, a reference would be emptied too
            auto const filter = std::move(_pendingDestroyFilter);
            _pendingDestroyFilter = {};
            destroyEntitiesImmediate(filter);
        }
        if(!_pendingDestroy.empty())
        {
            auto const entities{_pendingDestroy};
            _pendingDestroy.clear();
            for(auto const entity : entities)
            {
                destroyEntityImmediate(entity);
            }
        }
    }

    expected<void, std::string> SceneImpl::update(float deltaTime) noexcept
    {
        destroyPendingEntities();

        for(auto const entity : _scene.getUpdateEntities<Transform>())
        {
            _scene.getComponent<Transform>(entity)->update();
        }

        std::vector<std::string> errors;

        for(auto const entity : _scene.getUpdateEntities<Camera>())
        {
            auto result = _scene.getComponent<Camera>(entity)->update(deltaTime);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }

        if(!_paused)
        {
            for(auto const& comp : copySceneComponents())
            {
                auto result = comp->update(deltaTime);
                if(!result)
                {
                    errors.push_back(std::move(result).error());
                }
            }
        }

        auto result = _renderChain.update(deltaTime);
        if(!result)
        {
            errors.push_back(std::move(result).error());
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    void SceneImpl::destroyEntities() noexcept
    {
        _pendingDestroyAll = true;
    }

    void SceneImpl::destroyEntities(const EntityFilter& filter)
    {
        _pendingDestroyFilter |= filter;
    }

    void SceneImpl::destroyEntity(Entity entity, bool destroyChildren) noexcept
    {
        _pendingDestroy.insert(entity);
        if(destroyChildren)
        {
            _scene.forEachChild(entity, [this](auto child, auto& /* trans */)
            {
                _pendingDestroy.insert(child);
                return false;
            });
        }
    }

    bool SceneImpl::removeComponent(Entity entity, entt::id_type typeId) noexcept
    {
        auto& reg = getRegistry();
        auto* storage = reg.storage(typeId);
        return (storage != nullptr) && storage->remove(entity);
    }

    void SceneImpl::setUpdateFilter(const EntityFilter& filter) noexcept
    {
        _updateFilter = filter;
    }

    const EntityFilter& SceneImpl::getUpdateFilter() const noexcept
    {
        return _updateFilter;
    }

    Scene::Scene() noexcept
        : _impl{std::make_unique<SceneImpl>(*this)}
    {
    }

    Scene::~Scene() noexcept = default;

    SceneImpl& Scene::getImpl() noexcept
    {
        return *_impl;
    }

    const SceneImpl& Scene::getImpl() const noexcept
    {
        return *_impl;
    }

    EntityRegistry& Scene::getRegistry() noexcept
    {
        return _impl->getRegistry();
    }

    const EntityRegistry& Scene::getRegistry() const noexcept
    {
        return _impl->getRegistry();
    }

    OptionalRef<Transform> Scene::getTransformParent(const Transform& trans) noexcept
    {
        return trans.getParent();
    }

    TransformChildren Scene::getTransformChildren(const Transform& trans) noexcept
    {
        return trans.getChildren();
    }

    Entity Scene::createEntity() noexcept
    {
        return getRegistry().create();
    }

    void Scene::destroyEntities() noexcept
    {
        _impl->destroyEntities();
    }

    void Scene::destroyEntities(const EntityFilter& filter) noexcept
    {
        _impl->destroyEntities(filter);
    }

    void Scene::destroyEntity(Entity entity, bool destroyChildren) noexcept
    {
        _impl->destroyEntity(entity, destroyChildren);
    }

    void Scene::destroyEntityImmediate(Entity entity, bool destroyChildren) noexcept
    {
        _impl->destroyEntityImmediate(entity, destroyChildren);
    }

    void Scene::destroyEntitiesImmediate() noexcept
    {
        _impl->destroyEntitiesImmediate();
    }

    void Scene::destroyEntitiesImmediate(const EntityFilter& filter) noexcept
    {
        _impl->destroyEntitiesImmediate(filter);
    }

    bool Scene::isValidEntity(Entity entity) const noexcept
    {
        return getRegistry().valid(entity);
    }

    Entity Scene::getEntity(entt::id_type type, const void* ptr) const noexcept
    {
        const auto* storage = getRegistry().storage(type);
        if((storage == nullptr) || storage->empty())
        {
            return entt::null;
        }

        // TODO: is there a faster way that does not require to iterate over the entities?
        for(auto itr = storage->rbegin(), last = storage->rend(); itr < last; ++itr)
        {
            auto const entity = *itr;
            if(!storage->contains(entity))
            {
                continue;
            }
            const auto* comp = storage->value(entity);
            if(comp == ptr)
            {
                return entity;
            }
        }
        return entt::null;
    }

    const void* Scene::getComponent(Entity entity, entt::id_type type) const noexcept
    {
        const auto* storage = getRegistry().storage(type);
        if(storage == nullptr)
        {
            return nullptr;
        }
        return storage->value(entity);
    }

    std::unordered_map<entt::type_info, const void*> Scene::getComponents(Entity entity) const noexcept
    {
        std::unordered_map<entt::type_info, const void*> ptrs;
        for(auto [typeId, storage] : getRegistry().storage())
        {
            if(storage.contains(entity))
            {
                const auto* ptr = storage.value(entity);
                ptrs.emplace(storage.info(), ptr);
            }
        }
        return ptrs;
    }

    std::unordered_map<entt::type_info, void*> Scene::getComponents(Entity entity) noexcept
    {
        std::unordered_map<entt::type_info, void*> ptrs;
        for(auto [typeId, storage] : getRegistry().storage())
        {
            if(storage.contains(entity))
            {
                auto* ptr = storage.value(entity);
                ptrs.emplace(storage.info(), ptr);
            }
        }
        return ptrs;
    }

    EntityView Scene::getEntities() const noexcept
    {
        return getEntities({});
    }

    EntityView Scene::getEntities(entt::id_type typeId) const noexcept
    {
        return getEntities({}, typeId);
    }

    EntityView Scene::getEntities(const EntityFilter& filter, entt::id_type typeId) const noexcept
    {
        if(typeId == 0)
        {
            return {getRegistry(), filter};
        }
        return {getRegistry(), EntityFilter(typeId) & filter};
    }

    bool Scene::isEntityAlive(Entity entity) const noexcept
    {
        return getRegistry().valid(entity);
    }

    bool Scene::removeComponent(Entity entity, entt::id_type typeId) noexcept
    {
        return _impl->removeComponent(entity, typeId);
    }

    bool Scene::hasComponent(Entity entity, entt::id_type typeId) const noexcept
    {
        const auto* storage = getRegistry().storage(typeId);
        return (storage != nullptr) && storage->find(entity) != storage->end();
    }

    std::vector<Entity> Scene::getRootEntities() const noexcept
    {
        return _impl->getRootEntities();
    }

    entt::id_type Scene::getId() const noexcept
    {
        return _impl->getId();
    }

    Scene& Scene::setName(const std::string& name) noexcept
    {
        _impl->setName(name);
        return *this;
    }

    const std::string& Scene::getName() const noexcept
    {
        return _impl->getName();
    }

    std::string Scene::toString() const noexcept
    {
        return _impl->toString();
    }

    Scene& Scene::setPaused(bool paused) noexcept
    {
        _impl->setPaused(paused);
        return *this;
    }

    bool Scene::isPaused() const noexcept
    {
        return _impl->isPaused();
    }

    RenderChain& Scene::getRenderChain() noexcept
    {
        return _impl->getRenderChain();
    }

    const RenderChain& Scene::getRenderChain() const noexcept
    {
        return _impl->getRenderChain();
    }

    const std::optional<Viewport>& Scene::getViewport() const noexcept
    {
        return _impl->getViewport();
    }

    Scene& Scene::setViewport(const std::optional<Viewport>& viewport) noexcept
    {
        _impl->setViewport(viewport);
        return *this;
    }

    Viewport Scene::getCurrentViewport() const noexcept
    {
        return _impl->getCurrentViewport();
    }

    expected<void, std::string> Scene::addSceneComponent(std::unique_ptr<ISceneComponent>&& component) noexcept
    {
        return _impl->addSceneComponent(std::move(component));
    }

    expected<bool, std::string> Scene::removeSceneComponent(entt::id_type type) noexcept
    {
        return _impl->removeSceneComponent(type);
    }

    bool Scene::hasSceneComponent(entt::id_type type) const noexcept
    {
        return _impl->hasSceneComponent(type);
    }

    OptionalRef<ISceneComponent> Scene::getSceneComponent(entt::id_type type) noexcept
    {
        return _impl->getSceneComponent(type);
    }

    OptionalRef<const ISceneComponent> Scene::getSceneComponent(entt::id_type type) const noexcept
    {
        return _impl->getSceneComponent(type);
    }

    SceneComponentRefs Scene::getSceneComponents() noexcept
    {
        return _impl->getSceneComponents();
    }

    ConstSceneComponentRefs Scene::getSceneComponents() const noexcept
    {
        const auto& impl = *_impl;
        return impl.getSceneComponents();
    }

    Scene& Scene::setUpdateFilter(const EntityFilter& filter) noexcept
    {
        _impl->setUpdateFilter(filter);
        return *this;
    }

    const EntityFilter& Scene::getUpdateFilter() const noexcept
    {
        return _impl->getUpdateFilter();
    }

    SceneAppComponent::SceneAppComponent(const std::shared_ptr<Scene>& scene) noexcept
    {
        _scenes.push_back(scene ? scene : std::make_shared<Scene>());
    }

    std::shared_ptr<Scene> SceneAppComponent::getScene(size_t i) const noexcept
    {
        if(i < 0 || i >= _scenes.size())
        {
            return nullptr;
        }
        return _scenes[i];
    }

    expected<void, std::string> SceneAppComponent::setScene(const std::shared_ptr<Scene>& scene, size_t i) noexcept
    {
        if(i < 0)
        {
            return unexpected<std::string>{"invalid index"};
        }
        if(!scene)
        {
            return unexpected<std::string>{"empty scene"};
        }
        // the rest of the methods expect every slot to have a scene
        while(i >= _scenes.size())
        {
            _scenes.push_back(std::make_shared<Scene>());
        }
        auto const& oldScene = _scenes[i];
        if(_app && oldScene)
        {
            auto result = oldScene->getImpl().shutdown();
            if(!result)
            {
                return result;
            }
        }
        _scenes[i] = scene;
        if(_app)
        {
            auto result = scene->getImpl().init(*_app);
            if(!result)
            {
                return result;
            }
        }
        return {};
    }

    std::shared_ptr<Scene> SceneAppComponent::addScene() noexcept
    {
        auto scene = std::make_shared<Scene>();
        if(!addScene(scene))
        {
            return nullptr;
        }
        return scene;
    }

    expected<void, std::string> SceneAppComponent::addScene(const std::shared_ptr<Scene>& scene) noexcept
    {
        if(!scene)
        {
            return unexpected<std::string>{"empty scene"};
        }
        _scenes.push_back(scene);
        if(_app)
        {
            auto result = scene->getImpl().init(*_app);
            if(!result)
            {
                return result;
            }
        }
        return {};
    }

    const SceneAppComponent::Scenes& SceneAppComponent::getScenes() const noexcept
    {
        return _scenes;
    }

    bool SceneAppComponent::isPaused() const noexcept
    {
        return _paused;
    }

    SceneAppComponent& SceneAppComponent::setPaused(bool paused) noexcept
    {
        _paused = paused;
        return *this;
    }

    expected<void, std::string> SceneAppComponent::init(App& app) noexcept
    {
        if(_app)
        {
            auto result = shutdown();
            if(!result)
            {
                return result;
            }
        }
        _app = app;
        std::vector<std::string> errors;
        for(auto const& scene : _scenes)
        {
            auto result = scene->getImpl().init(app);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<bgfx::ViewId, std::string> SceneAppComponent::renderReset(bgfx::ViewId viewId) noexcept
    {
        return catchExceptions([&] -> expected<bgfx::ViewId, std::string>
        {
            for(auto const& scene : _scenes)
            {
                auto result = scene->getImpl().renderReset(viewId);
                if(!result)
                {
                    return result;
                }
                viewId = result.value();
            }
            return viewId;
        });
    }

    expected<void, std::string> SceneAppComponent::render() noexcept
    {
        std::vector<std::string> errors;
        for(auto const& scene : _scenes)
        {
            auto result = scene->getImpl().render();
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> SceneAppComponent::shutdown() noexcept
    {
        _app = nullptr;
        std::vector<std::string> errors;
        for(auto& _scene : std::views::reverse(_scenes))
        {
            auto result = _scene->getImpl().shutdown();
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> SceneAppComponent::update(float deltaTime) noexcept
    {
        if(_paused)
        {
            return {};
        }
        std::vector<std::string> errors;
        for(auto const& scene : _scenes)
        {
            auto result = scene->getImpl().update(deltaTime);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }
} // namespace darmok
