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
#include <darmok/lua_script.hpp>
#include <darmok/shadow.hpp>
#include <darmok/render_deferred.hpp>
#include <darmok/culling.hpp>
#include <darmok/shape.hpp>

namespace darmok::editor
{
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

        _sceneDefWrapper.addEntityListener(*this);
        _sceneDefWrapper.addSceneComponentListener(*this);
        _sceneDefWrapper.addEntityComponentListener(*this);
        _sceneDefWrapper.addCameraComponentListener(*this);
        _sceneDefWrapper.addAssetListener(*this);

        _requestReset = false;
        return {};
    }

    expected<void, std::string> EditorProject::shutdown() noexcept
    {
        clearPath();
        _requestReset = false;

        _assetRefUpdater.reset();
        _sceneCompUpdater.reset();
        _entityCompUpdater.reset();
        _cameraCompUpdater.reset();

        _sceneDefWrapper.removeEntityListener(*this);
        _sceneDefWrapper.removeSceneComponentListener(*this);
        _sceneDefWrapper.removeEntityComponentListener(*this);
        _sceneDefWrapper.removeCameraComponentListener(*this);
        _sceneDefWrapper.removeAssetListener(*this);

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
        compiler.addStep(LuaCompiler{ { .rootPath = getScriptRootPath() } });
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

    Finally<> EditorProject::commitHistoryBatch() noexcept
    {
        ++_commitHistoryBatchDepth;
        return Finally{[this]()
        {
            if (--_commitHistoryBatchDepth == 0)
            {
                commitHistory();
            }
        }};
    }

    expected<EntityId, std::string> EditorProject::addEntity(EntityId parentEntityId) noexcept
    {
        // createEntity and setComponent each notify listeners; commit the
        // history once at the end instead of diffing the whole scene twice
        auto commitGuard = commitHistoryBatch();
        auto entityId = _sceneDefWrapper.createEntity();
        if (entityId == nullEntityId)
        {
            return unexpected{"failed to create entity"};
        }
        auto transDef = Transform::createDefinition();
        transDef.set_name("New Entity");
        transDef.set_parent(parentEntityId);
        if (!_sceneDefWrapper.setComponent(entityId, transDef))
        {
            return unexpected{"failed to set transform"};
        }
        return entityId;
    }

    SceneDefinitionAssetReferenceUpdater& EditorProject::getAssetReferenceUpdater() noexcept
    {
        if (!_assetRefUpdater)
        {
            // make sure assets are reloaded before references are updated
            getAssetUpdater();
            _assetRefUpdater.emplace(_sceneDefWrapper);
            _sceneDefWrapper.addAssetListener(*_assetRefUpdater);
        }
        return *_assetRefUpdater;
    }

    SceneDefinitionComponentUpdater& EditorProject::getSceneComponentUpdater() noexcept
    {
        if(!_sceneCompUpdater)
        {
            _sceneCompUpdater.emplace(getComponentLoadContext());
            _sceneDefWrapper.addSceneComponentListener(*_sceneCompUpdater);
        }
        return *_sceneCompUpdater;
    }

    SceneDefinitionEntityComponentUpdater& EditorProject::getEntityComponentUpdater() noexcept
    {
        if(!_entityCompUpdater)
        {
            _entityCompUpdater.emplace(_sceneLoader);
            _sceneDefWrapper.addEntityComponentListener(*_entityCompUpdater);
        }
        return *_entityCompUpdater;
    }

    SceneDefinitionCameraComponentUpdater& EditorProject::getCameraComponentUpdater() noexcept
    {
        if(!_cameraCompUpdater)
        {
            _cameraCompUpdater.emplace(getComponentLoadContext());
            _sceneDefWrapper.addCameraComponentListener(*_cameraCompUpdater);
        }
        return *_cameraCompUpdater;
    }

    SceneDefinitionAssetUpdater& EditorProject::getAssetUpdater() noexcept
    {
        if(!_assetUpdater)
        {
            _assetUpdater.emplace(getComponentLoadContext());
            _sceneDefWrapper.addAssetListener(*_assetUpdater);
        }
        return *_assetUpdater;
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
        _scene = compRef->getScene();
        _scene->setPaused(true);
        DARMOK_TRY(clearScene());
        return updateScene();
    }

    expected<void, std::string> EditorProject::clearScene() noexcept
    {
        if (!_scene)
        {
            return unexpected{"missing scene"};
        }
        _history.reset(_sceneDef);
        _scene->destroyEntitiesImmediate();
        return configureEditorScene(*_scene);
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
        DARMOK_TRY(clearScene());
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
        DARMOK_CO_TRY(clearScene());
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

    const std::filesystem::path& EditorProject::getPath() const noexcept
    {
        return _path;
    }

    std::filesystem::path EditorProject::getScriptRootPath() const noexcept
    {
        std::filesystem::path path;
        if (auto runner = std::as_const(_sceneDefWrapper).getSceneComponent<LuaScriptRunner::Definition>())
        {
            path = runner->script_path();
        }
        if (path.is_relative())
        {
            path = _path.parent_path() / path;
        }
        return path;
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
        _camEntity = camEntity;
        _cam = cam;

        if (_camDef.components_size() == 0)
        {
            CameraDefinitionWrapper camDefWrap{ _camDef };
            camDefWrap.setComponent(SkyboxRenderer::createDefinition());
            camDefWrap.setComponent(GridRenderer::createDefinition());
            camDefWrap.setComponent(LightingRenderComponent::createDefinition());
            camDefWrap.setComponent(ShadowRenderer::createDefinition());
            camDefWrap.setComponent(DeferredRenderer::createDefinition());
            camDefWrap.setComponent(FrustumCuller::createDefinition());
        }
        return updateCameraComponents();
    }

    expected<void, std::string> EditorProject::updateCameraComponents() noexcept
    {
        for (auto& comp : CameraDefinitionWrapper{ _camDef }.getComponents())
        {
            DARMOK_TRY(updateCameraComponent(comp.get()));
        }
        return {};
    }

    Camera::Definition& EditorProject::getCameraDefinition() noexcept
    {
        return _camDef;
    }

    expected<void, std::string> EditorProject::updateCameraComponent(const google::protobuf::Any& def) noexcept
    {
        if (!_cam)
        {
            return unexpected{ "missing editor camera" };
        }
        getCameraComponentUpdater().updateComponent(_camEntity, def);
        return {};
    }

    void EditorProject::onSceneChanged() noexcept
    {
        if (_commitHistoryBatchDepth > 0)
        {
            return;
        }
        commitHistory();
    }

    void EditorProject::onEntityCreated(EntityId) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onEntityDestroyed(EntityId) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onEntityReparented(EntityId, EntityId, EntityId) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onSceneComponentUpdated(const Any&) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onSceneComponentRemoved(const Any&) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onEntityComponentUpdated(EntityId, const Any&) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onEntityComponentRemoved(EntityId, const Any&) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onCameraComponentUpdated(EntityId, const Any&) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onCameraComponentRemoved(EntityId, const Any&) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onAssetAdded(const std::filesystem::path&, const Any&) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onAssetUpdated(const std::filesystem::path&, const Any&) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onAssetPathChanged(const std::filesystem::path&, const std::filesystem::path&, const Any&) noexcept
    {
        onSceneChanged();
    }

    void EditorProject::onAssetRemoved(const std::filesystem::path&, const Any&) noexcept
    {
        onSceneChanged();
    }
} // namespace darmok::editor
