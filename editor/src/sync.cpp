#include <darmok-editor/sync.hpp>

namespace darmok::editor
{
    void IEditorEntityListener::onEntityAdded(EntityId entityId, EntityId parentId) noexcept
    {
    }

    void IEditorEntityListener::onEntityDestroyed(EntityId entityId) noexcept
    {
    }

    void IEditorEntityListener::onEntityReparented(EntityId entityId, EntityId oldParentId) noexcept
    {
    }

    void IEditorSceneComponentListener::onSceneComponentUpdated(const Any& comp) noexcept
    {
    }
    
    void IEditorSceneComponentListener::onSceneComponentRemoved(const Any& comp) noexcept
    {
    }

    void IEditorEntityComponentListener::onEntityComponentUpdated(EntityId entityId, const Any& comp) noexcept
    {
    }

    void IEditorEntityComponentListener::onEntityComponentRemoved(EntityId entityId, const Any& comp) noexcept
    {
    }

    void IEditorCameraComponentListener::onCameraComponentUpdated(EntityId entityId, const Any& comp) noexcept
    {
    }

    void IEditorCameraComponentListener::onCameraComponentRemoved(EntityId entityId, const Any& comp) noexcept
    {
    }

    void IEditorAssetListener::onAssetAdded(const std::filesystem::path& path, const Any& asset) noexcept
    {
    }

    void IEditorAssetListener::onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept
    {
    }

    void IEditorAssetListener::onAssetPathChanged(const std::filesystem::path& path, const std::filesystem::path& oldPath, const Any& asset) noexcept
    {
    }

    void IEditorAssetListener::onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept
    {
    }

    EditorSceneComponentUpdater::EditorSceneComponentUpdater(IComponentLoadContext& loadContext) noexcept
        : _loadContext{loadContext}
    {
    }

    EditorSceneComponentUpdater& EditorSceneComponentUpdater::addUpdateDelegate(IdType type, Delegate&& delegate)
    {
        _updateDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    EditorSceneComponentUpdater& EditorSceneComponentUpdater::addRemoveDelegate(IdType type, Delegate&& delegate)
    {
        _removeDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    void EditorSceneComponentUpdater::onSceneComponentUpdated(const Any& comp) noexcept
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

    void EditorSceneComponentUpdater::onSceneComponentRemoved(const Any& comp) noexcept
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

    EditorEntityComponentUpdater::EditorEntityComponentUpdater(IComponentLoadContext& loadContext) noexcept
        : _loadContext{ loadContext }
    {
    }

    EditorEntityComponentUpdater& EditorEntityComponentUpdater::addUpdateDelegate(IdType type, Delegate&& delegate)
    {
        _updateDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    EditorEntityComponentUpdater& EditorEntityComponentUpdater::addRemoveDelegate(IdType type, Delegate&& delegate)
    {
        _removeDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    void EditorEntityComponentUpdater::onEntityComponentUpdated(EntityId entityId, const Any& comp) noexcept
    {
        auto itr = _updateDelegates.find(protobuf::getTypeId(comp));
        if (itr == _updateDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(entityId, comp);
        }
    }

    void EditorEntityComponentUpdater::onEntityComponentRemoved(EntityId entityId, const Any& comp) noexcept
    {
        auto itr = _removeDelegates.find(protobuf::getTypeId(comp));
        if(itr == _removeDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(entityId, comp);
        }
    }

    EditorCameraComponentUpdater::EditorCameraComponentUpdater(IComponentLoadContext& loadContext) noexcept
        : _loadContext{loadContext}
    {
    }

    EditorCameraComponentUpdater& EditorCameraComponentUpdater::addUpdateDelegate(IdType type, Delegate&& delegate)
    {
        _updateDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    EditorCameraComponentUpdater& EditorCameraComponentUpdater::addRemoveDelegate(IdType type, Delegate&& delegate)
    {
        _removeDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    void EditorCameraComponentUpdater::onCameraComponentUpdated(EntityId entityId, const Any& comp) noexcept
    {
        auto itr = _updateDelegates.find(protobuf::getTypeId(comp));
        if(itr == _updateDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(entityId, comp);
        }
    }

    void EditorCameraComponentUpdater::onCameraComponentRemoved(EntityId entityId, const Any& comp) noexcept
    {
        auto itr = _removeDelegates.find(protobuf::getTypeId(comp));
        if(itr == _removeDelegates.end())
        {
            return;
        }
        for(auto& delegate : itr->second)
        {
            delegate(entityId, comp);
        }
    }

    EditorAssetUpdater::EditorAssetUpdater(IComponentLoadContext& loadContex) noexcept
        : _loadContext{loadContex}
    {
    }

    EditorAssetUpdater& EditorAssetUpdater::addUpdateDelegate(IdType type, Delegate&& delegate)
    {
        _updateDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    EditorAssetUpdater& EditorAssetUpdater::addRemoveDelegate(IdType type, Delegate&& delegate)
    {
        _removeDelegates[type].push_back(std::move(delegate));
        return *this;
    }

    void EditorAssetUpdater::onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept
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

    void EditorAssetUpdater::onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept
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

    EditorAssetReferenceUpdater::EditorAssetReferenceUpdater(ConstSceneDefinitionWrapper& scene, IEditorSceneUpdater& updater) noexcept
        : _scene{scene}
        , _updater{updater}
    {
    }

    EditorAssetReferenceUpdater& EditorAssetReferenceUpdater::addDelegate(DelegateConfig config) noexcept
    {
        _delegates.push_back(std::move(config));
        return *this;
    }

    EditorAssetReferenceUpdater::DelegateRefsMap EditorAssetReferenceUpdater::getDelegates(IdType assetType) const noexcept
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

    bool EditorAssetReferenceUpdater::foreachAssetRefSceneComponent(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept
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
        return compChanged && _updater.updateSceneComponent(comp);
    }

    bool EditorAssetReferenceUpdater::foreachAssetRefEntityComponent(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept
    {
        auto typeComps = _scene.getTypeComponents(typeId);
        if (!typeComps)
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
            if(compChanged && _updater.updateEntityComponent(entityId, comp))
            {
                changed = true;
            }
        }
        return changed;
    }

    bool EditorAssetReferenceUpdater::foreachAssetRefCameraComponent(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept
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
                if(compChanged && _updater.updateCameraComponent(entityId, comp))
                {
                    changed = true;
                }
            }
        }
        return changed;
    }

    bool EditorAssetReferenceUpdater::foreachAssetRefAsset(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept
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
            if(assetChanged && _updater.updateAsset(path, asset))
            {
                changed = true;
            }
        }
        return changed;
    }

    bool EditorAssetReferenceUpdater::foreachAssetRefElement(const ForeachPredicate& pred, IdType assetType) noexcept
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

    bool EditorAssetReferenceUpdater::updateEntitiesWithAssetRef(const std::string& path, IdType assetType) noexcept
    {
        return foreachAssetRefElement([&path](Any& any, IDelegate<>& delegate)
        {
            return delegate.check(any, path);
        }, assetType);
    }

    bool EditorAssetReferenceUpdater::updateAssetRefs(const std::string& oldPath, const std::string& newPath, IdType assetType) noexcept
    {
        return foreachAssetRefElement([&newPath, &oldPath](Any& any, IDelegate<>& delegate)
        {
            return delegate.update(any, oldPath, newPath);
        }, assetType);
    }

    void EditorAssetReferenceUpdater::onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept
    {
        updateEntitiesWithAssetRef(path.generic_string(), protobuf::getTypeId(asset));
    }

    void EditorAssetReferenceUpdater::onAssetPathChanged(const std::filesystem::path& path, const std::filesystem::path& oldPath, const Any& asset) noexcept
    {
        updateAssetRefs(oldPath.generic_string(), path.generic_string(), protobuf::getTypeId(asset));
    }

    void EditorAssetReferenceUpdater::onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept
    {
        updateAssetRefs(path.generic_string(), "", protobuf::getTypeId(asset));
    }
}
