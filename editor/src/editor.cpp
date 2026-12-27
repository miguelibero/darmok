#include <darmok-editor/editor.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>

namespace darmok::editor
{
    expected<void, std::string> BaseObjectEditor::init(EditorApp& app, ObjectEditorContainer& container) noexcept
    {
        _app = app;
		_container = container;
        return {};
    }

    expected<void, std::string> BaseObjectEditor::shutdown() noexcept
    {
		_app.reset();
		_container.reset();
        return {};
    }

    EditorProject& BaseObjectEditor::getProject() noexcept
    {
		return _app->getProject();
    }

    const EditorProject& BaseObjectEditor::getProject() const noexcept
    {
        return _app->getProject();
    }

    Scene& BaseObjectEditor::getScene() noexcept
    {
		return *getProject().getScene();
    }

    const Scene& BaseObjectEditor::getScene() const noexcept
    {
        return *getProject().getScene();
    }

    const ConstSceneDefinitionWrapper& BaseObjectEditor::getSceneDefinition() const noexcept
    {
        return getProject().getSceneDefinition();
    }

    EditorApp& BaseObjectEditor::getApp() noexcept
    {
        return *_app;
    }

    const EditorApp& BaseObjectEditor::getApp() const noexcept
    {
        return *_app;
    }

    IComponentLoadContext& BaseObjectEditor::getComponentLoadContext() noexcept
    {
		return getProject().getComponentLoadContext();
    }

    BaseObjectEditor::RenderResult BaseObjectEditor::renderChild(google::protobuf::Message& msg, const RenderOptions& options) noexcept
    {
        return _container->render(msg, options);
    }

    EntityId BaseObjectEditor::getEntityId(const Any& anyComp) const noexcept
    {
		return getProject().getSceneDefinition().getEntity(anyComp);
    }

    Entity BaseObjectEditor::getEntity(EntityId entityId) const noexcept
    {
        return getProject().getComponentLoadContext().getEntity(entityId);
    }

    std::optional<std::filesystem::path> BaseObjectEditor::getAssetPath(const Any& anyAsset) const noexcept
    {
        return getProject().getSceneDefinition().getAssetPath(anyAsset);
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

    bool EditorAssetReferenceUpdater::updateSceneComponentPathRefs(const std::string& newPath, const std::string& oldPath, IdType typeId, const DelegateRefs& delegates) noexcept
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
            if(delegate.get().update(comp, oldPath, newPath))
            {
                compChanged = true;
            }
        }
        return compChanged && _updater.updateSceneComponent(comp);
    }

    bool EditorAssetReferenceUpdater::updateEntityComponentPathRefs(const std::string& newPath, const std::string& oldPath, IdType typeId, const DelegateRefs& delegates) noexcept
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
                if(delegate.get().update(comp, oldPath, newPath))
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

    bool EditorAssetReferenceUpdater::updateCameraComponentPathRefs(const std::string& newPath, const std::string& oldPath, IdType typeId, const DelegateRefs& delegates) noexcept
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
                    if(delegate.get().update(comp, oldPath, newPath))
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

    bool EditorAssetReferenceUpdater::updateAssetPathRefs(const std::string& newPath, const std::string& oldPath, IdType typeId, const DelegateRefs& delegates) noexcept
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
                if(delegate.get().update(asset, oldPath, newPath))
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

    bool EditorAssetReferenceUpdater::updatePathRefsForAsset(const std::string& newPath, const std::string& oldPath, IdType assetType) noexcept
    {
        auto changed = false;

        std::unordered_map<std::pair<ElementType, IdType>, DelegateRefs> delegates;

        for (auto& config : _delegates)
        {
            if (!config.assetTypeIds.contains(assetType))
            {
                continue;
            }
            delegates[{config.elementType, config.typeId}].emplace_back(*config.delegate);
        }

        for(auto& [key, delegates] : delegates)
        {
            auto typeId = key.second;
            switch(key.first)
            {
            case ElementType::SceneComponent:
                if(updateSceneComponentPathRefs(newPath, oldPath, typeId, delegates))
                {
                    changed = true;
                }
                break;
            case ElementType::EntityComponent:
                if(updateEntityComponentPathRefs(newPath, oldPath, typeId, delegates))
                {
                    changed = true;
                }
                break;
            case ElementType::CameraComponent:
                if(updateCameraComponentPathRefs(newPath, oldPath, typeId, delegates))
                {
                    changed = true;
                }
                break;
            case ElementType::Asset:
                if(updateAssetPathRefs(newPath, oldPath, typeId, delegates))
                {
                    changed = true;
                }
                break;
            }
        }
        
        return changed;
    }

    void EditorAssetReferenceUpdater::onAssetPathChanged(const std::filesystem::path& path, const std::filesystem::path& oldPath, const Any& asset) noexcept
    {
        updatePathRefsForAsset(path.generic_string(), oldPath.generic_string(), protobuf::getTypeId(asset));
    }

    void EditorAssetReferenceUpdater::onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept
    {
        updatePathRefsForAsset("", path.generic_string(), protobuf::getTypeId(asset));
    }

    ObjectEditorContainer::RenderResult ObjectEditorContainer::render(google::protobuf::Message& obj, const RenderOptions& options) const noexcept
    {
		auto typeUrl = protobuf::getTypeUrl(obj);
        auto itr = _editors.find(typeUrl);
        if (itr == _editors.end())
        {
            return unexpected<std::string>{"could not find an editor for the type"};
        }
        for (auto& editor : itr->second)
        {
            if (editor->canRender(obj))
            {
                if (options.withTitle && !ImguiUtils::beginFrame(editor->getTitle().c_str()))
                {
                    ImguiUtils::endFrame();
                    return false;
                }
                auto result = editor->render(obj, options);
                if(options.withTitle)
                {
                    ImguiUtils::endFrame();
                }
                return result;
            }
        }
        ImGui::Text("[%s]", typeUrl.c_str());
        return unexpected<std::string>{"could not find an editor to render"};
    }

    expected<void, std::string> ObjectEditorContainer::add(std::unique_ptr<IObjectEditor> editor) noexcept
    {
        auto typeUrl = editor->getObjectTypeUrl();
        if (_app)
        {
            auto result = editor->init(_app.value(), *this);
            if (!result)
            {
                return result;
            }
        }
        auto& vec = _editors[typeUrl];
        vec.push_back(std::move(editor));
        return {};
    }

    expected<void, std::string> ObjectEditorContainer::init(EditorApp& app) noexcept
    {
        std::vector<std::string> errors;
        for (auto& [type, editors] : _editors)
        {
            for (auto& editor : editors)
            {
                auto result = editor->init(app, *this);
                if (!result)
                {
					errors.push_back(type + ": " + result.error());
                }
            }
        }
        _app = app;
		return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> ObjectEditorContainer::shutdown() noexcept
    {
        std::vector<std::string> errors;
        for (auto& [type, editors] : _editors)
        {
            for (auto& editor : editors)
            {
                auto result = editor->shutdown();
                if (!result)
                {
                    errors.push_back(type + ": " + result.error());
                }
            }
        }
        _app.reset();
        return StringUtils::joinExpectedErrors(errors);
    }
}
