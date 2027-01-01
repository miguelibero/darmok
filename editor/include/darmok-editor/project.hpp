#pragma once

#include <darmok-editor/asset_fwd.hpp>
#include <darmok-editor/history.hpp>
#include <darmok/scene_sync.hpp>
#include <darmok/scene.hpp>
#include <darmok/program_core.hpp>
#include <darmok/material.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/asset_pack.hpp>
#include <darmok/window.hpp>
#include <darmok/expected.hpp>
#include <darmok/task.hpp>
#include <darmok/progress.hpp>
#include <darmok/camera.hpp>

#include <filesystem>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <memory>

namespace darmok
{
    class IAssetContext;
}

namespace darmok::editor
{
    class IEditorProjectDelegate
    {
      public:
        virtual ~IEditorProjectDelegate() = default;
        virtual Task<expected<FileDialogResult, std::string>> openFileDialog(std::stop_token stop, FileDialogOptions options) noexcept = 0;
        virtual FrameCoroutine& startCoroutine(std::function<Task<expected<void, std::string>>(std::stop_token)> func) noexcept = 0;
        virtual void onSceneDefinitionLoaded(const SceneDefinitionWrapper& wrapper, const std::filesystem::path& path) noexcept {};
        virtual IAssetContext& getAssets() noexcept = 0;
        virtual expected<std::reference_wrapper<SceneAppComponent>, std::string> getSceneAppComponent() noexcept = 0;
        virtual ICallQueue& getWorkerCallQueue() noexcept = 0;
        virtual void requestRenderReset() noexcept = 0;
    };

    class EditorProject final : public ISceneDefinitionListener
    {
    public:
        using Message = google::protobuf::Message;

        EditorProject(IEditorProjectDelegate& delegate) noexcept;
        ~EditorProject() noexcept;

        expected<void, std::string> init(const ProgramCompilerConfig& progCompilerConfig) noexcept;
        expected<void, std::string> shutdown() noexcept;

        FrameCoroutine& saveSceneSpawn(bool forceNewPath = false) noexcept;
        FrameCoroutine& openSceneSpawn() noexcept;
        FrameCoroutine& importSceneSpawn() noexcept;
        FrameCoroutine& exportSceneSpawn() noexcept;

        expected<void, std::string> updateScene() noexcept;
        void requestResetScene() noexcept;
        expected<void, std::string> updateSceneDefinition(const Scene::Definition& def, bool reload) noexcept;

        bool canUndo() const noexcept;
        bool canRedo() const noexcept;
        expected<void, std::string> undo() noexcept;
        expected<void, std::string> redo() noexcept;

        expected<void, std::string> render() noexcept;
        expected<EntityId, std::string> addEntity(EntityId parentEntity = 0) noexcept;
        // suppresses history commits while the returned guard is alive,
        // and commits once when it is released
        [[nodiscard]] Finally<> commitHistoryBatch() noexcept;
       
        SceneDefinitionAssetReferenceUpdater& getAssetReferenceUpdater() noexcept;
        SceneDefinitionComponentUpdater& getSceneComponentUpdater() noexcept;
        SceneDefinitionEntityComponentUpdater& getEntityComponentUpdater() noexcept;
        SceneDefinitionCameraComponentUpdater& getCameraComponentUpdater() noexcept;
        SceneDefinitionAssetUpdater& getAssetUpdater() noexcept;

        std::shared_ptr<Scene> getScene() noexcept;
        std::shared_ptr<const Scene> getScene() const noexcept;
        const ConstSceneDefinitionWrapper& getSceneDefinition() const noexcept;
        SceneDefinitionWrapper& getSceneDefinition() noexcept;
        OptionalRef<Camera> getCamera() noexcept;
        Camera::Definition& getCameraDefinition() noexcept;
        expected<void, std::string> updateCameraComponents() noexcept;
        expected<void, std::string> updateCameraComponent(const google::protobuf::Any& def) noexcept;
        OptionalRef<const Camera> getCamera() const noexcept;
        IComponentLoadContext& getComponentLoadContext() noexcept;
        const IComponentLoadContext& getComponentLoadContext() const noexcept;
        const std::filesystem::path& getPath() const noexcept;
        std::filesystem::path getScriptRootPath() const noexcept;
        AssetPack& getAssets() noexcept;
        const AssetPack& getAssets() const noexcept;

    private:
        IEditorProjectDelegate& _delegate;
        OptionalRef<Camera> _cam;
        Camera::Definition _camDef;
        Entity _camEntity = entt::null;
        std::shared_ptr<Scene> _scene;
		SceneLoader _sceneLoader;

        using SceneDefinition = protobuf::Scene;
        SceneDefinition _sceneDef;
		SceneDefinitionWrapper _sceneDefWrapper;
        bool _requestReset;
        SceneHistory _history;
        uint32_t _commitHistoryBatchDepth = 0;
        std::string _loadError;
        std::optional<LoadProgress> _loadProgress;
        std::filesystem::path _path;
        std::filesystem::path _exportPath;

        static const FileDialogOptions _dialogOptions;
        static const FileDialogOptions _importDialogOptions;

        std::optional<SceneDefinitionComponentUpdater> _sceneCompUpdater;
        std::optional<SceneDefinitionEntityComponentUpdater> _entityCompUpdater;
        std::optional<SceneDefinitionCameraComponentUpdater> _cameraCompUpdater;
        std::optional<SceneDefinitionAssetUpdater> _assetUpdater;
        std::optional<SceneDefinitionAssetReferenceUpdater> _assetRefUpdater;

        Task<expected<void, std::string>> saveSceneAsync(std::stop_token stop, bool forceNewPath = false) noexcept;
        Task<expected<void, std::string>> openSceneAsync(std::stop_token stop) noexcept;
        Task<expected<void, std::string>> importSceneAsync(std::stop_token stop) noexcept;
        Task<expected<void, std::string>> exportSceneAsync(std::stop_token stop) noexcept;
        Task<expected<void, std::string>> updateSceneAsync(std::stop_token stop, LoadProgress& progress) noexcept;
        bool commitHistory() noexcept;
        Task<expected<Scene::Definition, std::string>> importSceneFile(std::stop_token stop, const std::filesystem::path& path, LoadProgress& progress) noexcept;

        expected<void, std::string> configureEditorScene(Scene& scene) noexcept;
        expected<void, std::string> finishUpdateScene(SceneLoader::EntityResult loadResult) noexcept;
        Task<expected<void, std::string>> reloadSceneAsync(std::stop_token stop, LoadProgress& progress) noexcept;

        expected<void, std::string> doResetScene() noexcept;
        expected<void, std::string> clearScene() noexcept;
        expected<void, std::string> doSaveScene() noexcept;
        void clearPath() noexcept;
        expected<void, std::string> applyHistoryStep(const SceneHistoryStep& step, bool forward) noexcept;

        FrameCoroutine& startLoadCoroutine(std::function<Task<expected<void, std::string>>(std::stop_token)> func) noexcept;
        void onSceneChanged() noexcept;

        using Any = google::protobuf::Any;

        // ISceneDefinitionEntityListener
        void onEntityCreated(EntityId entityI) noexcept override;
        void onEntityDestroyed(EntityId entityId) noexcept override;
        void onEntityReparented(EntityId entityId, EntityId parentId, EntityId oldParentId) noexcept override;

        // ISceneDefinitionComponentListener
        void onSceneComponentUpdated(const Any& comp) noexcept override;
        void onSceneComponentRemoved(const Any& comp) noexcept override;

        // ISceneDefinitionEntityComponentListener
        void onEntityComponentUpdated(EntityId entityId, const Any& comp) noexcept override;
        void onEntityComponentRemoved(EntityId entityId, const Any& comp) noexcept override;

        // ISceneDefinitionCameraComponentListener
        void onCameraComponentUpdated(EntityId entityId, const Any& comp) noexcept override;
        void onCameraComponentRemoved(EntityId entityId, const Any& comp) noexcept override;

        // ISceneDefinitionCameraComponentListener
        void onAssetAdded(const std::filesystem::path& path, const Any& asset) noexcept override;
        void onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept override;
        void onAssetPathChanged(const std::filesystem::path& path, const std::filesystem::path& oldPath, const Any& asset) noexcept override;
        void onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept override;

        void onSceneDefinitionLoaded(bool newScene) noexcept;
    };
}
