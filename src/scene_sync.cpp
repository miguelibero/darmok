#include <darmok/scene_sync.hpp>

namespace darmok
{
    SceneDefinitionComponentUpdater::SceneDefinitionComponentUpdater(IComponentLoadContext& loadContext) noexcept
        : _loadContext{loadContext}
    {
    }

    SceneDefinitionComponentUpdater& SceneDefinitionComponentUpdater::addUpdateDelegate(IdType type, Delegate&& delegate)
    {
        _updateDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    SceneDefinitionComponentUpdater& SceneDefinitionComponentUpdater::addRemoveDelegate(IdType type, Delegate&& delegate)
    {
        _removeDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    void SceneDefinitionComponentUpdater::updateComponent(const Any& comp) noexcept
    {
        auto itr = _updateDelegates.find(protobuf::getTypeId(comp));
        if(itr == _updateDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(comp);
        }
    }

    void SceneDefinitionComponentUpdater::onSceneComponentUpdated(const Any& comp) noexcept
    {
        updateComponent(comp);
    }

    void SceneDefinitionComponentUpdater::removeComponent(const Any& comp) noexcept
    {
        auto itr = _removeDelegates.find(protobuf::getTypeId(comp));
        if(itr == _removeDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(comp);
        }
    }

    void SceneDefinitionComponentUpdater::onSceneComponentRemoved(const Any& comp) noexcept
    {
        removeComponent(comp);
    }

    SceneDefinitionEntityComponentUpdater::SceneDefinitionEntityComponentUpdater(SceneLoader& loader) noexcept
        : _loader{loader}
    {
    }

    SceneDefinitionEntityComponentUpdater& SceneDefinitionEntityComponentUpdater::addUpdateDelegate(IdType type, Delegate&& delegate)
    {
        _updateDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    SceneDefinitionEntityComponentUpdater& SceneDefinitionEntityComponentUpdater::addRemoveDelegate(IdType type, Delegate&& delegate)
    {
        _removeDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    IComponentLoadContext& SceneDefinitionEntityComponentUpdater::getLoadContext() noexcept
    {
        return _loader.getComponentLoadContext();
    }

    void SceneDefinitionEntityComponentUpdater::updateComponent(Entity entity, const Any& comp) noexcept
    {
        auto itr = _updateDelegates.find(protobuf::getTypeId(comp));
        if(itr == _updateDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(entity, comp);
        }
    }

    void SceneDefinitionEntityComponentUpdater::onEntityComponentUpdated(EntityId entityId, const Any& comp) noexcept
    {
        auto entity = getLoadContext().getEntity(entityId);
        if(entity == entt::null)
        {
            entity = _loader.addEntity(entityId);
        }
        if(entity == entt::null)
        {
            logError("failed to create scene entity");
            return;
        }
        updateComponent(entity, comp);
    }

    void SceneDefinitionEntityComponentUpdater::removeComponent(Entity entity, const Any& comp) noexcept
    {
        auto itr = _removeDelegates.find(protobuf::getTypeId(comp));
        if(itr == _removeDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(entity, comp);
        }
    }

    void SceneDefinitionEntityComponentUpdater::onEntityComponentRemoved(EntityId entityId, const Any& comp) noexcept
    {
        auto entity = getLoadContext().getEntity(entityId);
        if(entity != entt::null)
        {
            removeComponent(entity, comp);
        }
    }

    SceneDefinitionCameraComponentUpdater::SceneDefinitionCameraComponentUpdater(IComponentLoadContext& loadContext) noexcept
        : _loadContext{loadContext}
    {
    }

    SceneDefinitionCameraComponentUpdater& SceneDefinitionCameraComponentUpdater::addUpdateDelegate(IdType type, Delegate&& delegate)
    {
        _updateDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    SceneDefinitionCameraComponentUpdater& SceneDefinitionCameraComponentUpdater::addRemoveDelegate(IdType type, Delegate&& delegate)
    {
        _removeDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    void SceneDefinitionCameraComponentUpdater::updateComponent(Entity entity, const Any& comp) noexcept
    {
        auto itr = _updateDelegates.find(protobuf::getTypeId(comp));
        if(itr == _updateDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(entity, comp);
        }
    }

    void SceneDefinitionCameraComponentUpdater::removeComponent(Entity entity, const Any& comp) noexcept
    {
        auto itr = _removeDelegates.find(protobuf::getTypeId(comp));
        if(itr == _removeDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(entity, comp);
        }
    }

    void SceneDefinitionCameraComponentUpdater::onCameraComponentUpdated(EntityId entityId, const Any& comp) noexcept
    {
        updateComponent(_loadContext.getEntity(entityId), comp);
    }

    void SceneDefinitionCameraComponentUpdater::onCameraComponentRemoved(EntityId entityId, const Any& comp) noexcept
    {
        removeComponent(_loadContext.getEntity(entityId), comp);
    }

    SceneDefinitionAssetUpdater::SceneDefinitionAssetUpdater(IComponentLoadContext& loadContex) noexcept
        : _loadContext{loadContex}
    {
    }

    SceneDefinitionAssetUpdater& SceneDefinitionAssetUpdater::addUpdateDelegate(IdType type, Delegate&& delegate)
    {
        _updateDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    SceneDefinitionAssetUpdater& SceneDefinitionAssetUpdater::addRemoveDelegate(IdType type, Delegate&& delegate)
    {
        _removeDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    void SceneDefinitionAssetUpdater::updateAsset(const std::filesystem::path& path, const Any& asset) noexcept
    {
        auto itr = _updateDelegates.find(protobuf::getTypeId(asset));
        if(itr == _updateDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(path, asset);
        }
    }

    void SceneDefinitionAssetUpdater::onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept
    {
        updateAsset(path, asset);
    }

    void SceneDefinitionAssetUpdater::removeAsset(const std::filesystem::path& path, const Any& asset) noexcept
    {
        auto itr = _removeDelegates.find(protobuf::getTypeId(asset));
        if(itr == _removeDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(path, asset);
        }
    }

    void SceneDefinitionAssetUpdater::onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept
    {
        removeAsset(path, asset);
    }

    SceneDefinitionAssetReferenceUpdater::SceneDefinitionAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept
        : SceneDefinitionAssetReferenceUpdater(scene, scene)
    {
    }

    SceneDefinitionAssetReferenceUpdater::SceneDefinitionAssetReferenceUpdater(ConstSceneDefinitionWrapper& scene, ISceneDefinitionUpdater& updater) noexcept
        : _scene{scene}, _updater{updater}
    {
    }

    SceneDefinitionAssetReferenceUpdater& SceneDefinitionAssetReferenceUpdater::addDelegate(DelegateConfig config) noexcept
    {
        _delegates.push_back(std::move(config));
        return *this;
    }

    SceneDefinitionAssetReferenceUpdater::DelegateRefsMap SceneDefinitionAssetReferenceUpdater::getDelegates(IdType assetType) const noexcept
    {
        DelegateRefsMap delegates;

        for(auto& config : _delegates)
        {
            if(!config.assetTypeIds.contains(assetType))
            {
                continue;
            }
            delegates[{config.elementType, config.typeId}].emplace_back(*config.delegate);
        }

        return delegates;
    }

    bool SceneDefinitionAssetReferenceUpdater::foreachAssetRefSceneComponent(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept
    {
        auto compRef = _scene.getSceneComponent(typeId);
        if(!compRef)
        {
            return false;
        }

        auto comp = *compRef;
        auto compChanged = false;
        for(auto& delegate : delegates)
        {
            if(pred(comp, delegate.get()))
            {
                compChanged = true;
            }
        }
        return compChanged && _updater.setSceneComponent(comp);
    }

    bool SceneDefinitionAssetReferenceUpdater::foreachAssetRefEntityComponent(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept
    {
        auto typeComps = _scene.getTypeComponents(typeId);
        if(!typeComps)
        {
            return false;
        }
        bool changed = false;
        for(auto [entityId, comp] : typeComps->components())
        {
            auto compChanged = false;
            for(auto& delegate : delegates)
            {
                if(pred(comp, delegate.get()))
                {
                    compChanged = true;
                }
            }
            if(compChanged && _updater.setEntityComponent(entityId, comp))
            {
                changed = true;
            }
        }
        return changed;
    }

    bool SceneDefinitionAssetReferenceUpdater::foreachAssetRefCameraComponent(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept
    {
        bool changed = false;
        for(auto& [entityId, camDef] : _scene.getTypeComponents<Camera::Definition>())
        {
            CameraDefinitionWrapper cam{camDef};
            if(auto compRef = cam.getComponent(typeId))
            {
                auto comp = *compRef;
                auto compChanged = false;
                for(auto& delegate : delegates)
                {
                    if(pred(comp, delegate.get()))
                    {
                        compChanged = true;
                    }
                }
                if(compChanged && _updater.setCameraComponent(entityId, comp))
                {
                    changed = true;
                }
            }
        }
        return changed;
    }

    bool SceneDefinitionAssetReferenceUpdater::foreachAssetRefAsset(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept
    {
        auto changed = false;
        for(auto& [path, assetRef] : _scene.getAssets(typeId))
        {
            if(!assetRef)
            {
                continue;
            }
            auto asset = *assetRef;
            auto assetChanged = false;
            for(auto& delegate : delegates)
            {
                if(pred(asset, delegate.get()))
                {
                    assetChanged = true;
                }
            }
            if(assetChanged && _updater.setAsset(path, asset))
            {
                changed = true;
            }
        }
        return changed;
    }

    bool SceneDefinitionAssetReferenceUpdater::foreachAssetRefElement(const ForeachPredicate& pred, IdType assetType) noexcept
    {
        auto changed = false;
        for(auto& [key, delegates] : getDelegates(assetType))
        {
            auto typeId = key.second;
            switch(key.first)
            {
            case ElementType::SceneComponent:
                if(foreachAssetRefSceneComponent(pred, typeId, delegates))
                {
                    changed = true;
                }
                break;
            case ElementType::EntityComponent:
                if(foreachAssetRefEntityComponent(pred, typeId, delegates))
                {
                    changed = true;
                }
                break;
            case ElementType::CameraComponent:
                if(foreachAssetRefCameraComponent(pred, typeId, delegates))
                {
                    changed = true;
                }
                break;
            case ElementType::Asset:
                if(foreachAssetRefAsset(pred, typeId, delegates))
                {
                    changed = true;
                }
                break;
            }
        }

        return changed;
    }

    bool SceneDefinitionAssetReferenceUpdater::updateEntitiesWithAssetRef(const std::string& path, IdType assetType) noexcept
    {
        return foreachAssetRefElement([&path](Any& any, IDelegate<>& delegate)
        {
            return delegate.check(any, path);
        }, assetType);
    }

    bool SceneDefinitionAssetReferenceUpdater::updateAssetRefs(const std::string& oldPath, const std::string& newPath, IdType assetType) noexcept
    {
        return foreachAssetRefElement([&newPath, &oldPath](Any& any, IDelegate<>& delegate)
        {
            return delegate.update(any, oldPath, newPath);
        }, assetType);
    }

    void SceneDefinitionAssetReferenceUpdater::onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept
    {
        updateEntitiesWithAssetRef(path.generic_string(), protobuf::getTypeId(asset));
    }

    void SceneDefinitionAssetReferenceUpdater::onAssetPathChanged(const std::filesystem::path& path, const std::filesystem::path& oldPath, const Any& asset) noexcept
    {
        updateAssetRefs(oldPath.generic_string(), path.generic_string(), protobuf::getTypeId(asset));
    }

    void SceneDefinitionAssetReferenceUpdater::onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept
    {
        updateAssetRefs(path.generic_string(), "", protobuf::getTypeId(asset));
    }
} // namespace darmok
