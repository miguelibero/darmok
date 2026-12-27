#include <darmok-editor/project.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/editor.hpp>

#include <darmok/app.hpp>
#include <darmok/asset.hpp>
#include <darmok/texture.hpp>
#include <darmok/camera.hpp>
#include <darmok/stream.hpp>
#include <darmok/material.hpp>
#include <darmok/program.hpp>
#include <darmok/scene.hpp>
#include <darmok/varying.hpp>
#include <darmok/window.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/physics3d.hpp>
#include <darmok/assimp.hpp>
#include <darmok/scene_assimp.hpp>
#include <darmok/coroutine.hpp>
#include <darmok/utils.hpp>

// default scene
#include <darmok/scene_serialize.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/transform.hpp>
#include <darmok/environment.hpp>
#include <darmok/light.hpp>
#include <darmok/shadow.hpp>
#include <darmok/render_deferred.hpp>
#include <darmok/culling.hpp>
#include <darmok/shape.hpp>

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

    const FileDialogOptions EditorProject::_dialogOptions =
    {
        .filters = { "*.dpj", "*.dpj.xml", "*.dpj.json" },
		.filterDesc = "Darmok Project Files",
    };

    const FileDialogOptions EditorProject::_importDialogOptions =
    {
        .filters = {"*.glb", "*.gltf", "*.fbx"},
        .filterDesc = "Import Project Files",
    };

    EditorProject::EditorProject(App& app) noexcept
        : _app{ app }
        , _requestReset{ false }
        , _sceneDefWrapper{ _sceneDef }
        , _sceneLoader{ }
    {
        _sceneLoader.setAssetPackConfig({
            .fallback = app.getAssets()
        });
    }

    // for forward declared unique_ptr properties
    EditorProject::~EditorProject() noexcept = default;

    expected<void, std::string> EditorProject::init(const ProgramCompilerConfig& progCompilerConfig) noexcept
    {
        auto result = doResetScene();
        if (!result)
        {
			return unexpected{ result.error() };
        }
        _sceneLoader.setAssetPackConfig({
            .programCompilerConfig = progCompilerConfig,
            .fallback = _app.getAssets(),
        });

        _requestReset = false;
        return {};
    }

    expected<void, std::string> EditorProject::shutdown() noexcept
    {
        clearPath();
        _requestReset = false;

        _entityListeners.clear();
        _sceneCompListeners.clear();
        _entityCompListeners.clear();
        _cameraCompListeners.clear();
        _assetListeners.clear();
        _assetRefUpdater.reset();
        _sceneCompUpdater.reset();
        _entityCompUpdater.reset();
        _cameraCompUpdater.reset();

        return {};
    }

    expected<void, std::string> EditorProject::doSaveScene() noexcept
    {
        if (_path.empty())
        {
            return {};
        }
        return protobuf::write(_sceneDef, _path);
    }

    FrameCoroutine& EditorProject::startLoadCoroutine(std::function<Task<expected<void, std::string>>(std::stop_token)> func) noexcept
    {
        return _app.startCoroutine([this, func = std::move(func)](std::stop_token stop) -> Task <expected<void, std::string>>
        {
            auto result = co_await func(stop);
            if (!result)
            {
                _loadError = result.error();
            }
            co_return result;
        });
    }

    FrameCoroutine& EditorProject::saveSceneSpawn(bool forceNewPath) noexcept
    {
        return startLoadCoroutine([this, forceNewPath](std::stop_token stop)
                            { return saveSceneAsync(stop, forceNewPath); });
    }

    FrameCoroutine& EditorProject::openSceneSpawn() noexcept
    {
        return startLoadCoroutine([this](std::stop_token stop)
                                   { return openSceneAsync(stop); });
    }

    FrameCoroutine& EditorProject::importSceneSpawn() noexcept
    {
        return startLoadCoroutine([this](std::stop_token stop)
                                   { return importSceneAsync(stop); });
    }

    FrameCoroutine& EditorProject::exportSceneSpawn() noexcept
    {
        return startLoadCoroutine([this](std::stop_token stop)
                                   { return exportSceneAsync(stop); });
    }

    Task<expected<void, std::string>> EditorProject::saveSceneAsync(std::stop_token stop, bool forceNewPath) noexcept
    {
        if (_path.empty() || forceNewPath)
        {
            auto options = _dialogOptions;
            options.type = FileDialogType::Save;
            options.title = "Save Project";
            options.defaultPath = _path;
            auto result = co_await _app.getWindow().openFileDialog(stop, std::move(options));
            if (!result)
            {
                co_return unexpected{std::move(result).error()};
            }
            if(!result->empty())
            {
                clearPath();
                _path = result->front();
            }
        }
        co_return doSaveScene();
    }

    Task<expected<void, std::string>> EditorProject::exportSceneAsync(std::stop_token stop) noexcept
    {
        FileDialogOptions options;
        options.filters = { "*.dsc", "*.dsc.xml", "*.dsc.json" };
        options.filterDesc = "Darmok Scene Files";
        options.type = FileDialogType::Save;
        options.title = "Export Scene";
        options.defaultPath = _path;
        auto result = co_await _app.getWindow().openFileDialog(stop, std::move(options));
        if(!result)
        {
            co_return unexpected{std::move(result).error()};
        }
        if(result->empty())
        {
            co_return {};
        }
        auto path = result->front();
        SceneDefinitionCompiler compiler{};
        auto sceneDef = _sceneDef;
        DARMOK_CO_TRY_PREFIX(compiler(sceneDef), "compiling scene");
        DARMOK_CO_TRY_PREFIX(protobuf::write(sceneDef, path), "writing scene");
        co_return expected<void, std::string>{};
    }

    expected<void, std::string> EditorProject::render() noexcept
    {
        static const char* confirmNewPopup = "Confirm New Project";
        static const char* loadErrorPopup = "Scene Load Error";
        static const char* loadingPopup = "Loading Scene";

        if(!_loadError.empty())
        {
            ImGui::OpenPopup(loadErrorPopup);
        }
        else if (_requestReset)
        {
            _requestReset = false;
            ImGui::OpenPopup(confirmNewPopup);
        }
        else if(_loadProgress)
        {
            ImGui::OpenPopup(loadingPopup);
        }

        if (_loadProgress)
        {
            if (ImguiUtils::drawProgressPopup(loadingPopup, _loadProgress->getLabel().c_str(), _loadProgress->getFraction()))
            {
                _loadProgress.reset();
            }
        }
        if (ImguiUtils::drawErrorPopup(loadErrorPopup, _loadError.c_str()))
        {
            _loadError.clear();
        }
        auto action = ImguiUtils::drawConfirmPopup(confirmNewPopup, "Are you sure you want to create a new project?");
        if (action == ConfirmPopupAction::Ok)
        {
            DARMOK_TRY(doResetScene());
        }
        return {};
    }

    expected<EntityId, std::string> EditorProject::addEntity(EntityId parentEntityId) noexcept
    {
        auto entityId = _sceneDefWrapper.createEntity();
        auto transDef = Transform::createDefinition();
        transDef.set_name("New Entity");
        transDef.set_parent(parentEntityId);
        _sceneDefWrapper.setComponent(entityId, transDef);
        for (auto& listener : _entityListeners)
        {
            listener.get().onEntityAdded(entityId, parentEntityId);
        }
        onSceneChanged();
        return entityId;
    }

    expected<bool, std::string> EditorProject::destroyEntity(EntityId entityId) noexcept
    {
        if (!_sceneDefWrapper.destroyEntity(entityId))
        {
            return false;
        }
        for(auto& listener : _entityListeners)
        {
            listener.get().onEntityDestroyed(entityId);
        }
        onSceneChanged();
        return true;
    }

    expected<bool, std::string> EditorProject::reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept
    {
        auto result = _sceneDefWrapper.reparentEntity(childEntity, parentEntity);
        if (!result)
        {
            return unexpected{std::move(result).error()};
        }
        auto oldParentEntity = *result;
        if(oldParentEntity == parentEntity)
        {
            return false;
        }
        for(auto& listener : _entityListeners)
        {
            listener.get().onEntityReparented(childEntity, oldParentEntity);
        }
        onSceneChanged();
        return true;
    }

    expected<std::filesystem::path, std::string> EditorProject::changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept
    {
        std::vector<std::filesystem::path> childPaths;
        if(!_sceneDefWrapper.hasAsset(oldPath))
        {
            childPaths = _sceneDefWrapper.getFolderAssetPaths(oldPath);
        }
        auto result = _sceneDefWrapper.changeAssetPath(oldPath, newPath);
        if(!result)
        {
            return result;
        }
        if(childPaths.empty())
        {
            notifyAssetPathChanged(*result, oldPath);
        }
        for(auto const& childPath : childPaths)
        {
            auto childNewPath = (*result / childPath.lexically_relative(oldPath)).lexically_normal();
            notifyAssetPathChanged(childNewPath, childPath);
        }
        onSceneChanged();
        return result;
    }

    void EditorProject::notifyAssetPathChanged(const std::filesystem::path& newPath, const std::filesystem::path& oldPath) noexcept
    {
        if (auto asset = getSceneDefinition().getAsset(newPath))
        {
            for(auto& listener : _assetListeners)
            {
                listener.get().onAssetPathChanged(newPath, oldPath, *asset);
            }
        }
    }

    expected<void, std::string> EditorProject::updateEntityComponent(EntityId entityId, const Message& def) noexcept
    {
        if(!_sceneDefWrapper.setComponent(entityId, def))
        {
            return unexpected{"failed to update entity component definition"};
        }
        if (auto anyRef = _sceneDefWrapper.getComponent(entityId, protobuf::getTypeId(def)))
        {
            for(auto& listener : _entityCompListeners)
            {
                listener.get().onEntityComponentUpdated(entityId, *anyRef);
            }
        }
        onSceneChanged();
        return {};
    }

    expected<void, std::string> EditorProject::removeEntityComponent(EntityId entityId, IdType type) noexcept
    {
        auto compAnyRef = _sceneDefWrapper.getComponent(entityId, type);
        if(!compAnyRef)
        {
            return unexpected{"no component of type in entity"};
        }
        // copy since it will be destroyed
        auto compAny = *compAnyRef;
        if(!_sceneDefWrapper.removeComponent(entityId, type))
        {
            return unexpected{"failed to remove entity component definition"};
        }
        for (auto& listener : _entityCompListeners)
        {
            listener.get().onEntityComponentRemoved(entityId, compAny);
        }
        onSceneChanged();
        return {};
    }

    expected<void, std::string> EditorProject::updateSceneComponent(const Message& def) noexcept
    {
        if(!_sceneDefWrapper.setSceneComponent(def))
        {
            return unexpected{"failed to update scene component definition"};
        }
        if (auto compAny = _sceneDefWrapper.getSceneComponent(protobuf::getTypeId(def)))
        {
            for(auto& listener : _sceneCompListeners)
            {
                listener.get().onSceneComponentUpdated(*compAny);
            }
        }
        onSceneChanged();
        return {};
    }

    expected<void, std::string> EditorProject::removeSceneComponent(IdType type) noexcept
    {
        auto compAnyRef = _sceneDefWrapper.getSceneComponent(type);
        if(!compAnyRef)
        {
            return unexpected{"no scene component of type"};
        }
        // copy since it will be destroyed
        auto compAny = *compAnyRef;
        if(!_sceneDefWrapper.removeSceneComponent(type))
        {
            return unexpected{"failed to remove scene definition component"};
        }
        for (auto& listener : _sceneCompListeners)
        {
            listener.get().onSceneComponentRemoved(compAny);
        }
        onSceneChanged();
        return {};
    }

    expected<void, std::string> EditorProject::updateCameraComponent(EntityId entityId, const Message& def) noexcept
    {
        auto camDef = _sceneDefWrapper.getComponent<Camera::Definition>(entityId);
        if(!camDef)
        {
            return unexpected<std::string>{"missing camera definition"};
        }
        CameraDefinitionWrapper camWrap{*camDef};
        if(!camWrap.setComponent(def))
        {
            return unexpected{"failed to update camera component definition"};
        }
        if(auto compAny = camWrap.getComponent(protobuf::getTypeId(def)))
        {
            for(auto& listener : _cameraCompListeners)
            {
                listener.get().onCameraComponentUpdated(entityId, *compAny);
            }
        }
        onSceneChanged();
        return {};
    }

    expected<void, std::string> EditorProject::removeCameraComponent(EntityId entityId, IdType type) noexcept
    {
        auto camDef = _sceneDefWrapper.getComponent<Camera::Definition>(entityId);
        if(!camDef)
        {
            return unexpected<std::string>{"missing camera definition"};
        }
        CameraDefinitionWrapper cam{*camDef};
        auto compAnyRef = cam.getComponent(type);
        if(!compAnyRef)
        {
            return unexpected{"no camera component definition of that type"};
        }
        // copy since it will be destroyed
        auto compAny = *compAnyRef;
        if(!cam.removeComponent(type))
        {
            return unexpected{"failed to remove camera component definition"};
        }
        for (auto& listener : _cameraCompListeners)
        {
            listener.get().onCameraComponentRemoved(entityId, compAny);
        }
        onSceneChanged();
        return {};
    }

    expected<std::filesystem::path, std::string> EditorProject::addAsset(const std::filesystem::path& path, const Message& asset) noexcept
    {
        auto result = _sceneDefWrapper.addAsset(path, asset);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        if(auto assetAnyRef = _sceneDefWrapper.getAsset(path))
        {
            for(auto listener : _assetListeners)
            {
                listener.get().onAssetAdded(path, *assetAnyRef);
            }
        }
        onSceneChanged();
        return result;
    }

    expected<void, std::string> EditorProject::updateAsset(const std::filesystem::path& path, const Message& asset) noexcept
    {
        if(!_sceneDefWrapper.setAsset(path, asset))
        {
            return unexpected{"failed to set asset definition"};
        }
        if (auto assetAnyRef = _sceneDefWrapper.getAsset(path))
        {
            for(auto listener : _assetListeners)
            {
                listener.get().onAssetUpdated(path, *assetAnyRef);
            }
        }
        onSceneChanged();
        return {};
    }

    expected<void, std::string> EditorProject::removeAsset(const std::filesystem::path& path) noexcept
    {
        auto assetAnyRef = _sceneDefWrapper.getAsset(path);
        if(!assetAnyRef)
        {
            return unexpected{"no asset in path"};
        }
        // copy since it will be destroyed
        auto assetAny = *assetAnyRef;
        if(!_sceneDefWrapper.removeAsset(path))
        {
            return unexpected{"failed to remove asset definition"};
        }
        for(auto listener : _assetListeners)
        {
            listener.get().onAssetRemoved(path, assetAny);
        }
        onSceneChanged();
        return {};
    }

    void EditorProject::addEntityListener(IEditorEntityListener& listener) noexcept
    {
        _entityListeners.emplace_back(listener);
    }

    void EditorProject::addSceneComponentListener(IEditorSceneComponentListener& listener) noexcept
    {
        _sceneCompListeners.emplace_back(listener);
    }

    void EditorProject::addEntityComponentListener(IEditorEntityComponentListener& listener) noexcept
    {
        _entityCompListeners.emplace_back(listener);
    }

    void EditorProject::addCameraComponentListener(IEditorCameraComponentListener& listener) noexcept
    {
        _cameraCompListeners.emplace_back(listener);
    }

    void EditorProject::addAssetListener(IEditorAssetListener& listener) noexcept
    {
        _assetListeners.emplace_back(listener);
    }

    EditorAssetReferenceUpdater& EditorProject::getAssetReferenceUpdater() noexcept
    {
        if (!_assetRefUpdater)
        {
            _assetRefUpdater = std::make_unique<EditorAssetReferenceUpdater>(getSceneDefinition(), *this);
            addAssetListener(*_assetRefUpdater);
        }
        return *_assetRefUpdater;
    }

    EditorSceneComponentUpdater& EditorProject::getSceneComponentUpdater() noexcept
    {
        if(!_sceneCompUpdater)
        {
            _sceneCompUpdater = std::make_unique<EditorSceneComponentUpdater>(getComponentLoadContext());
            addSceneComponentListener(*_sceneCompUpdater);
        }
        return *_sceneCompUpdater;
    }

    EditorEntityComponentUpdater& EditorProject::getEntityComponentUpdater() noexcept
    {
        if(!_entityCompUpdater)
        {
            _entityCompUpdater = std::make_unique<EditorEntityComponentUpdater>(getComponentLoadContext());
            addEntityComponentListener(*_entityCompUpdater);
        }
        return *_entityCompUpdater;
    }

    EditorCameraComponentUpdater& EditorProject::getCameraComponentUpdater() noexcept
    {
        if(!_cameraCompUpdater)
        {
            _cameraCompUpdater = std::make_unique<EditorCameraComponentUpdater>(getComponentLoadContext());
            addCameraComponentListener(*_cameraCompUpdater);
        }
        return *_cameraCompUpdater;
    }

    bool EditorProject::commitHistory() noexcept
    {
        return _history.commit(_sceneDef);
    }

    bool EditorProject::canUndo() const noexcept
    {
        return _history.canUndo();
    }

    bool EditorProject::canRedo() const noexcept
    {
        return _history.canRedo();
    }

    expected<void, std::string> EditorProject::undo() noexcept
    {
        commitHistory();
        auto step = _history.undo();
        if (!step)
        {
            return {};
        }
        return applyHistoryStep(*step, false);
    }

    expected<void, std::string> EditorProject::redo() noexcept
    {
        commitHistory();
        auto step = _history.redo();
        if (!step)
        {
            return {};
        }
        return applyHistoryStep(*step, true);
    }

    static bool cameraComponentSetChanged(const SceneChange& change) noexcept
    {
        Camera::Definition before;
        Camera::Definition after;
        if (!change.before || !change.after || !change.before->UnpackTo(&before) || !change.after->UnpackTo(&after))
        {
            return true;
        }
        auto& beforeComps = before.components();
        auto& afterComps = after.components();
        if (beforeComps.size() != afterComps.size())
        {
            return true;
        }
        for (auto& [typeId, _] : beforeComps)
        {
            if (afterComps.find(typeId) == afterComps.end())
            {
                return true;
            }
        }
        return false;
    }

    expected<void, std::string> EditorProject::applyHistoryStep(const SceneHistoryStep& step, bool forward) noexcept
    {
        SceneHistory::apply(_sceneDef, step, forward);
        if (!_scene)
        {
            return unexpected<std::string>{"missing scene"};
        }
        auto& context = getComponentLoadContext();
        auto cameraTypeId = protobuf::getTypeId<Camera::Definition>();
        std::unordered_set<EntityId> rebuilt;
        for (auto& change : step)
        {
            if (change.kind != SceneChange::Kind::Component)
            {
                continue;
            }
            auto& target = forward ? change.after : change.before;
            if (!target || (change.typeId == cameraTypeId && cameraComponentSetChanged(change)))
            {
                rebuilt.insert(change.entity);
            }
        }
        for (auto entityId : rebuilt)
        {
            auto entity = context.getEntity(entityId);
            if (_scene->isValidEntity(entity))
            {
                _scene->destroyEntity(entity);
            }
        }
        return updateScene();
    }

    expected<void, std::string> EditorProject::updateSceneDefinition(const Scene::Definition& def, bool reload) noexcept
    {
        if (reload)
        {
            _sceneDef = def;
            onSceneChanged();
            return updateScene();
        }
        _sceneDefWrapper.setName(def.name());
        if (_scene)
        {
            _scene->setName(def.name());
        }
        onSceneChanged();
        return {};
    }

    void EditorProject::requestResetScene() noexcept
    {
        _requestReset = true;
    }

    void EditorProject::clearPath() noexcept
    {
        if (_path.has_parent_path())
        {
            _app.removeAssetsRootPath(_path.parent_path());
        }
        _path.clear();
    }

    expected<void, std::string> EditorProject::doResetScene() noexcept
    {
        _requestReset = false;
        clearPath();

        OptionalRef<SceneAppComponent> compRef;
        DARMOK_TRY_VALUE(compRef, _app.getOrAddComponent<SceneAppComponent>());
        _sceneDef = SceneLoader::createDefinition(false);
        _history.reset(_sceneDef);
        _scene = compRef->getScene();
        _scene->setPaused(true);
        _scene->destroyEntitiesImmediate();
        DARMOK_TRY(configureEditorScene(*_scene));
        return updateScene();
    }

    expected<void, std::string> EditorProject::updateScene() noexcept
    {
        if (_path.has_parent_path())
        {
            _app.addAssetsRootPath(_path.parent_path());
        }
        return finishUpdateScene(_sceneLoader.load(_sceneDef, *_scene));
    }

    Task<expected<void, std::string>> EditorProject::updateSceneAsync(std::stop_token stop, LoadProgress& progress) noexcept
    {
        if (_path.has_parent_path())
        {
            _app.addAssetsRootPath(_path.parent_path());
        }
        _sceneLoader.setWorkCallQueue(_app.getMainCallQueue());
        _sceneLoader.getProgress().setParent(progress);
        auto loadResult = co_await _sceneLoader.loadAsync(stop, _sceneDef, *_scene);
        co_return finishUpdateScene(std::move(loadResult));
    }

    expected<void, std::string> EditorProject::finishUpdateScene(SceneLoader::EntityResult loadResult) noexcept
    {
        if (!loadResult)
        {
            _loadError = loadResult.error();
            return unexpected{ std::move(loadResult).error() };
        }
        DARMOK_TRY(_app.getOrAddComponent<SceneAppComponent>());

        for (auto& entity : _scene->getComponents<Camera>())
        {
            if (auto cam = _scene->getComponent<Camera>(entity))
            {
                DARMOK_TRY(cam->setRenderOutputSize(glm::uvec2{ 0 }));
            }
        }
        _app.requestRenderReset();
        return {};
    }

    expected<void, std::string> EditorProject::reloadScene() noexcept
    {
        if (_path.empty())
        {
            return {};
        }
        DARMOK_TRY(protobuf::read(_sceneDef, _path));
        _history.reset(_sceneDef);
        return updateScene();
    }

    Task<expected<void, std::string>> EditorProject::reloadSceneAsync(std::stop_token stop, LoadProgress& progress) noexcept
    {
        if (_path.empty())
        {
            co_return expected<void, std::string>{};
        }
        progress.report(0, 1, "Reading scene");
        co_await scheduleOn(_app.getMainCallQueue());
        DARMOK_CO_TRY(protobuf::read(_sceneDef, _path));
        _history.reset(_sceneDef);
        LoadProgress sceneProgress{progress, 0.05F, 1.F};
        co_return co_await updateSceneAsync(stop, sceneProgress);
    }

    Task<expected<void, std::string>> EditorProject::openSceneAsync(std::stop_token stop) noexcept
    {
		auto options = _dialogOptions;
        options.type = FileDialogType::Open;
        options.title = "Open Project";
        options.defaultPath = "./";
        auto result = co_await _app.getWindow().openFileDialog(stop, std::move(options));
        if(!result)
        {
            co_return unexpected{std::move(result).error()};
        }
        if(result->empty())
        {
            co_return {};
        }
        std::filesystem::path path{result->front()};
        if(!std::filesystem::exists(path))
        {
            co_return unexpected<std::string>{"path does not exist"};
        }
        clearPath();
        _path = path;
        _loadProgress.emplace();
        Finally const finally{[this]
        {
            _loadProgress.reset();
        }};
        co_return co_await reloadSceneAsync(stop, *_loadProgress);
    }
    
    Task<expected<void, std::string>> EditorProject::importSceneAsync(std::stop_token stop) noexcept
    {
        auto options = _importDialogOptions;
        options.type = FileDialogType::Open;
        options.title = "Import Project";
        options.defaultPath = "./";
        auto openResult = co_await _app.getWindow().openFileDialog(stop, std::move(options));
        DARMOK_CO_TRY_PREFIX(openResult, "opening import dialog: ");

        if(openResult->empty())
        {
            co_return {};
        }
        std::filesystem::path path{openResult->front()};
        if(!std::filesystem::exists(path))
        {
            co_return unexpected<std::string>{"path does not exist"};
        }
        _loadProgress.emplace();
        Finally const finally{[this]
        {
            _loadProgress.reset();
        }};
        LoadProgress importProgress{*_loadProgress, 0.F, 0.7F};
        auto sceneResult = co_await importSceneFile(stop, path, importProgress);
        DARMOK_CO_TRY_PREFIX(sceneResult, "importing scene file");
        clearPath();
        _path = path;
        _sceneDef = std::move(sceneResult).value();
        _history.reset(_sceneDef);
        LoadProgress sceneProgress{*_loadProgress, 0.7F, 1.F};
        DARMOK_CO_TRY_PREFIX(co_await updateSceneAsync(stop, sceneProgress), "updating scene");
        co_return expected<void, std::string>{};
    }

    Task<expected<Scene::Definition, std::string>> EditorProject::importSceneFile(std::stop_token stop, const std::filesystem::path& path, LoadProgress& progress) noexcept
    {
        auto& assets = _app.getAssets();
        progress.report(0, 1, "Reading scene file");
        auto dataResult = co_await assets.getDataLoader().loadAsync(stop, path);
        DARMOK_CO_TRY_PREFIX(dataResult, "loading scene file");

        progress.report(1, 10, "Parsing scene");
        co_await scheduleOn(_app.getMainCallQueue());
        AssimpLoader loader;
        AssimpLoader::Config config;
        config.setPath(path);
        auto sceneResult = loader.loadFromMemory(dataResult.value(), config);
        DARMOK_CO_TRY_PREFIX(sceneResult, "loading scene");
        auto assimpScene = std::move(sceneResult).value();

        AssimpSceneDefinitionConverter::ImportConfig importConfig;
        importConfig.set_embed_textures(true);
        importConfig.set_shading_model(Material::Definition::Lit);
        FileDataLoader dataLoader;
        dataLoader.setAbsolutePathsAllowed(true);
        dataLoader.setBasePath(path.parent_path());
        dataLoader.addRootPath(path.parent_path());
        ImageTextureSourceLoader texLoader{dataLoader};
        ProgramSourceLoader progLoader{dataLoader};

        auto scene = Scene::Definition{};
        AssimpSceneDefinitionConverter converter{*assimpScene, scene, importConfig, assets.getAllocator(), texLoader, progLoader};
        converter.getProgress().setParent(progress, 0.2F, 1.F);
        converter.setWorkCallQueue(_app.getMainCallQueue());
        auto convertOutcome = co_await converter.run(stop);
        DARMOK_CO_TRY_PREFIX(convertOutcome, "converting scene");

        co_return std::move(scene);
    }

    std::shared_ptr<Scene> EditorProject::getScene() noexcept
    {
        return _scene;
    }

    std::shared_ptr<const Scene> EditorProject::getScene() const noexcept
    {
        return _scene;
    }

    const ConstSceneDefinitionWrapper& EditorProject::getSceneDefinition() const noexcept
    {
		return _sceneDefWrapper;
    }

    SceneDefinitionWrapper& EditorProject::getSceneDefinition() noexcept
    {
		return _sceneDefWrapper;
    }

    OptionalRef<Camera> EditorProject::getCamera() noexcept
    {
        return _cam;
    }

    OptionalRef<const Camera> EditorProject::getCamera() const noexcept
    {
        return _cam;
    }

    IComponentLoadContext& EditorProject::getComponentLoadContext() noexcept
    {
        return _sceneLoader.getComponentLoadContext();
    }

    const IComponentLoadContext& EditorProject::getComponentLoadContext() const noexcept
    {
        return _sceneLoader.getComponentLoadContext();
    }

    AssetPack& EditorProject::getAssets() noexcept
    {
		return _sceneLoader.getAssetPack();
    }

    const AssetPack& EditorProject::getAssets() const noexcept
    {
        return _sceneLoader.getAssetPack();
    }

    expected<void, std::string> EditorProject::configureEditorScene(Scene& scene) noexcept
    {
        auto camEntity = scene.createEntity();
        auto& cam = scene.addComponent<Camera>(camEntity);

        scene.addComponent<Transform>(camEntity)
            .setPosition(glm::vec3{ 2.f, 1.f, -2.f })
            .lookAt(glm::vec3{ 0 })
            .setName("Editor Camera");
        cam.setPerspective(glm::radians(60.f), 0.3f, 1000.f);

        std::shared_ptr<Texture> skybox;
        DARMOK_TRY_VALUE(skybox, _app.getAssets().getTextureLoader().load("skybox.bin"));
        DARMOK_TRY(cam.addComponent<SkyboxRenderer>(skybox));
        DARMOK_TRY(cam.addComponent<GridRenderer>());
        DARMOK_TRY(cam.addComponent<LightingRenderComponent>());
        DARMOK_TRY(cam.addComponent<ShadowRenderer>());
        DARMOK_TRY(cam.addComponent<DeferredRenderer>());
        DARMOK_TRY(cam.addComponent<FrustumCuller>());
        _cam = cam;
        return {};
    }

    void EditorProject::onSceneChanged() noexcept
    {
        commitHistory();
    }

} // namespace darmok::editor
