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

    EditorAssetReferenceUpdater::EditorAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept
        : _scene{scene}
    {
    }

    void EditorAssetReferenceUpdater::addDelegate(MessageType type, IdType typeId, IdType assetTypeId, Delegate&& delegate) noexcept
    {
        _delegates[assetTypeId][MessageKey{type, typeId}].push_back(std::move(delegate));
    }

    void EditorAssetReferenceUpdater::onAssetUpdated(const Message& asset, const std::filesystem::path& path) noexcept
    {
    }
    void EditorAssetReferenceUpdater::onAssetDeleted(const Descriptor& desc, const std::filesystem::path& path) noexcept
    {
    }

    bool EditorAssetReferenceUpdater::updateSceneComponentPathRefs(IdType typeId, const std::string& oldPath, const std::string& newPath, const std::vector<Delegate>& delegates) noexcept
    {
        auto sceneCompRef = _scene.getSceneComponent(typeId);
        if (!sceneCompRef)
        {
            return false;
        }

        auto sceneComp = *sceneCompRef;
        auto compChanged = false;
        for(auto& delegate : delegates)
        {
            if(delegate(sceneComp, oldPath, newPath))
            {
                compChanged = true;
            }
        }
        return compChanged && _scene.setSceneComponent(sceneComp);
    }

    bool EditorAssetReferenceUpdater::updateEntityComponentPathRefs(IdType typeId, const std::string& oldPath, const std::string& newPath, const std::vector<Delegate>& delegates) noexcept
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
                if(delegate(comp, oldPath, newPath))
                {
                    compChanged = true;
                }
            }
            if(compChanged && _scene.setComponent(entityId, comp))
            {
                changed = true;
            }
        }
        return changed;
    }

    bool EditorAssetReferenceUpdater::updateCameraComponentPathRefs(IdType typeId, const std::string& oldPath, const std::string& newPath, const std::vector<Delegate>& delegates) noexcept
    {
        bool changed = false;
        for(auto& [entityId, camDef] : _scene.getTypeComponents<Camera::Definition>())
        {
            CameraDefinitionWrapper cam{camDef};
            if(auto camCompRef = cam.getComponent(typeId))
            {
                auto camComp = *camCompRef;
                auto compChanged = false;
                for(auto& delegate : delegates)
                {
                    if(delegate(camComp, oldPath, newPath))
                    {
                        compChanged = true;
                    }
                }
                if(compChanged && cam.setComponent(camComp))
                {
                    changed = true;
                }
            }
        }
        return changed;
    }

    bool EditorAssetReferenceUpdater::updateAssetPathRefs(IdType typeId, const std::string& oldPath, const std::string& newPath, const std::vector<Delegate>& delegates) noexcept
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
                if(delegate(asset, oldPath, newPath))
                {
                    assetChanged = true;
                }
            }
            if(assetChanged && _scene.setAsset(path, asset))
            {
                changed = true;
            }
        }
        return changed;
    }

    bool EditorAssetReferenceUpdater::updatePathRefs(IdType assetType, const std::string& oldPath, const std::string& newPath) noexcept
    {
        auto changed = false;

        auto itr = _delegates.find(assetType);
        if (itr == _delegates.end())
        {
            return changed;
        }
        for(auto& [key, delegates] : itr->second)
        {
            auto typeId = key.second;
            switch(key.first)
            {
            case MessageType::SceneComponent:
                if(updateSceneComponentPathRefs(typeId, oldPath, newPath, delegates))
                {
                    changed = true;
                }
                break;
            case MessageType::EntityComponent:
                if(updateEntityComponentPathRefs(typeId, oldPath, newPath, delegates))
                {
                    changed = true;
                }
                break;
            case MessageType::CameraComponent:
                if(updateCameraComponentPathRefs(typeId, oldPath, newPath, delegates))
                {
                    changed = true;
                }
                break;
            case MessageType::Asset:
                if(updateAssetPathRefs(typeId, oldPath, newPath, delegates))
                {
                    changed = true;
                }
                break;
            }
        }

        
        return changed;
    }

    void EditorAssetReferenceUpdater::onAssetPathChanged(const Message& asset, const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept
    {
        updatePathRefs(protobuf::getTypeId(asset), oldPath.generic_string(), newPath.generic_string());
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
