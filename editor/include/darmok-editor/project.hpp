#pragma once

#include <darmok-editor/asset_fwd.hpp>
#include <darmok-editor/history.hpp>
#include <darmok/scene.hpp>
#include <darmok/program_core.hpp>
#include <darmok/material.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/asset_pack.hpp>
#include <darmok/window.hpp>
#include <darmok/expected.hpp>
#include <darmok/task.hpp>
#include <darmok/progress.hpp>

#include <filesystem>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <memory>

namespace darmok::editor
{
    class BX_NO_VTABLE IEditorEntityUpdater
    {
      public:
        using Message = google::protobuf::Message;

        virtual ~IEditorEntityUpdater() = default;
        virtual expected<EntityId, std::string> addEntity(EntityId parentEntity = 0) noexcept = 0;
        virtual expected<bool, std::string> destroyEntity(EntityId entity) noexcept = 0;
        virtual expected<bool, std::string> reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept = 0;
    };

    class BX_NO_VTABLE IEditorSceneComponentUpdater
    {
      public:
        using Message = google::protobuf::Message;

        virtual ~IEditorSceneComponentUpdater() = default;
        virtual expected<void, std::string> updateSceneComponent(const Message& def) noexcept = 0;
        virtual expected<void, std::string> removeSceneComponent(IdType type) noexcept = 0;
    };

    class BX_NO_VTABLE IEditorEntityComponentUpdater
    {
      public:
        using Message = google::protobuf::Message;

        virtual ~IEditorEntityComponentUpdater() = default;
        virtual expected<void, std::string> updateEntityComponent(EntityId entityId, const Message& def) noexcept = 0;
        virtual expected<void, std::string> removeEntityComponent(EntityId entityId, IdType type) noexcept = 0;
    };

    class BX_NO_VTABLE IEditorCameraComponentUpdater
    {
      public:
        using Message = google::protobuf::Message;

        virtual ~IEditorCameraComponentUpdater() = default;
        virtual expected<void, std::string> updateCameraComponent(EntityId entityId, const Message& def) noexcept = 0;
        virtual expected<void, std::string> removeCameraComponent(EntityId entityId, IdType type) noexcept = 0;
    };

    class BX_NO_VTABLE IEditorAssetUpdater
    {
      public:
        using Message = google::protobuf::Message;

        virtual ~IEditorAssetUpdater() = default;

        virtual expected<std::filesystem::path, std::string> addAsset(const std::filesystem::path& path, const Message& def) noexcept = 0;
        virtual expected<void, std::string> updateAsset(const std::filesystem::path& path, const Message& def) noexcept = 0;
        virtual expected<void, std::string> removeAsset(const std::filesystem::path& path) noexcept = 0;
        virtual expected<std::filesystem::path, std::string> changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept = 0;
    };

    class BX_NO_VTABLE IEditorSceneUpdater : public IEditorEntityUpdater, public IEditorSceneComponentUpdater,
        public IEditorEntityComponentUpdater, public IEditorCameraComponentUpdater, public IEditorAssetUpdater
    {
    };

    class BX_NO_VTABLE IEditorEntityListener
    {
      public:
        virtual ~IEditorEntityListener() = default;
        virtual void onEntityAdded(EntityId entityId, EntityId parentId) noexcept;
        virtual void onEntityDestroyed(EntityId entityId) noexcept;
        virtual void onEntityReparented(EntityId entityId, EntityId oldParentId) noexcept;
    };

    class BX_NO_VTABLE IEditorSceneComponentListener
    {
    public:
        using Any = google::protobuf::Any;

        virtual ~IEditorSceneComponentListener() = default;
        virtual void onSceneComponentUpdated(const Any& comp) noexcept;
        virtual void onSceneComponentRemoved(const Any& comp) noexcept;
    };

    class BX_NO_VTABLE IEditorEntityComponentListener
    {
      public:
        using Any = google::protobuf::Any;

        virtual ~IEditorEntityComponentListener() = default;
        virtual void onEntityComponentUpdated(EntityId entityId, const Any& comp) noexcept;
        virtual void onEntityComponentRemoved(EntityId entityId, const Any& comp) noexcept;
    };

    class BX_NO_VTABLE IEditorCameraComponentListener
    {
      public:
        using Any = google::protobuf::Any;

        virtual ~IEditorCameraComponentListener() = default;
        virtual void onCameraComponentUpdated(EntityId entityId, const Any& comp) noexcept;
        virtual void onCameraComponentRemoved(EntityId entityId, const Any& comp) noexcept;
    };

    class BX_NO_VTABLE IEditorAssetListener
    {
      public:
        using Any = google::protobuf::Any;

        virtual ~IEditorAssetListener() = default;
        virtual void onAssetAdded(const std::filesystem::path& path, const Any& asset) noexcept;
        virtual void onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept;
        virtual void onAssetPathChanged(const std::filesystem::path& path, const std::filesystem::path& oldPath, const Any& asset) noexcept;
        virtual void onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept;
    };

    class EditorAssetReferenceUpdater;
    class EditorSceneComponentUpdater;
    class EditorEntityComponentUpdater;
    class EditorCameraComponentUpdater;

    class EditorProject final : public IEditorSceneUpdater
    {
    public:
        using Message = google::protobuf::Message;

        EditorProject(App& app) noexcept;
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

        // IEditorEntityUpdater
        expected<EntityId, std::string> addEntity(EntityId parentEntity = 0) noexcept override;
        expected<bool, std::string> destroyEntity(EntityId entity) noexcept override;
        expected<bool, std::string> reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept override;

        // IEditorSceneComponentUpdater
        expected<void, std::string> updateSceneComponent(const Message& def) noexcept override;
        expected<void, std::string> removeSceneComponent(IdType type) noexcept override;

        // IEditorEntityComponentUpdater
        expected<void, std::string> updateEntityComponent(EntityId entityId, const Message& def) noexcept override;
        expected<void, std::string> removeEntityComponent(EntityId entityId, IdType type) noexcept override;

        // IEditorCameraComponentUpdater
        expected<void, std::string> updateCameraComponent(EntityId entityId, const Message& def) noexcept override;
        expected<void, std::string> removeCameraComponent(EntityId entityId, IdType type) noexcept override;

        // IEditorAssetUpdater
        expected<std::filesystem::path, std::string> addAsset(const std::filesystem::path& path, const Message& def) noexcept override;
        expected<void, std::string> updateAsset(const std::filesystem::path& path, const Message& def) noexcept override;
        expected<void, std::string> removeAsset(const std::filesystem::path& path) noexcept override;
        expected<std::filesystem::path, std::string> changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept override;

        void addEntityListener(IEditorEntityListener& listener) noexcept;
        void addSceneComponentListener(IEditorSceneComponentListener& listener) noexcept;
        void addEntityComponentListener(IEditorEntityComponentListener& listener) noexcept;
        void addCameraComponentListener(IEditorCameraComponentListener& listener) noexcept;
        void addAssetListener(IEditorAssetListener& listener) noexcept;

        EditorAssetReferenceUpdater& getAssetReferenceUpdater() noexcept;
        EditorSceneComponentUpdater& getSceneComponentUpdater() noexcept;
        EditorEntityComponentUpdater& getEntityComponentUpdater() noexcept;
        EditorCameraComponentUpdater& getCameraComponentUpdater() noexcept;

        std::shared_ptr<Scene> getScene() noexcept;
        std::shared_ptr<const Scene> getScene() const noexcept;
        const ConstSceneDefinitionWrapper& getSceneDefinition() const noexcept;
        SceneDefinitionWrapper& getSceneDefinition() noexcept;
        OptionalRef<Camera> getCamera() noexcept;
        OptionalRef<const Camera> getCamera() const noexcept;
        IComponentLoadContext& getComponentLoadContext() noexcept;
        const IComponentLoadContext& getComponentLoadContext() const noexcept;
        AssetPack& getAssets() noexcept;
        const AssetPack& getAssets() const noexcept;

    private:
        App& _app;
        OptionalRef<Camera> _cam;
        std::shared_ptr<Scene> _scene;
		SceneLoader _sceneLoader;

        using SceneDefinition = protobuf::Scene;
        SceneDefinition _sceneDef;
		SceneDefinitionWrapper _sceneDefWrapper;
        bool _requestReset;
        SceneHistory _history;
        std::string _loadError;
        std::optional<LoadProgress> _loadProgress;
        std::filesystem::path _path;
        std::filesystem::path _exportPath;

        static const FileDialogOptions _dialogOptions;
        static const FileDialogOptions _importDialogOptions;

        std::vector<std::reference_wrapper<IEditorEntityListener>> _entityListeners;
        std::vector<std::reference_wrapper<IEditorSceneComponentListener>> _sceneCompListeners;
        std::vector<std::reference_wrapper<IEditorEntityComponentListener>> _entityCompListeners;
        std::vector<std::reference_wrapper<IEditorCameraComponentListener>> _cameraCompListeners;
        std::vector<std::reference_wrapper<IEditorAssetListener>> _assetListeners;
        std::unique_ptr<EditorAssetReferenceUpdater> _assetRefUpdater;
        std::unique_ptr<EditorSceneComponentUpdater> _sceneCompUpdater;
        std::unique_ptr<EditorEntityComponentUpdater> _entityCompUpdater;
        std::unique_ptr<EditorCameraComponentUpdater> _cameraCompUpdater;

        Task<expected<void, std::string>> saveSceneAsync(std::stop_token stop, bool forceNewPath = false) noexcept;
        Task<expected<void, std::string>> openSceneAsync(std::stop_token stop) noexcept;
        Task<expected<void, std::string>> importSceneAsync(std::stop_token stop) noexcept;
        Task<expected<void, std::string>> exportSceneAsync(std::stop_token stop) noexcept;
        expected<void, std::string> reloadScene() noexcept;
        Task<expected<void, std::string>> updateSceneAsync(std::stop_token stop, LoadProgress& progress) noexcept;
        bool commitHistory() noexcept;
        Task<expected<Scene::Definition, std::string>> importSceneFile(std::stop_token stop, const std::filesystem::path& path, LoadProgress& progress) noexcept;

        expected<void, std::string> configureEditorScene(Scene& scene) noexcept;
        expected<void, std::string> finishUpdateScene(SceneLoader::EntityResult loadResult) noexcept;
        Task<expected<void, std::string>> reloadSceneAsync(std::stop_token stop, LoadProgress& progress) noexcept;

        expected<void, std::string> doResetScene() noexcept;
        expected<void, std::string> doSaveScene() noexcept;
        void clearPath() noexcept;
        expected<void, std::string> applyHistoryStep(const SceneHistoryStep& step, bool forward) noexcept;

        FrameCoroutine& startLoadCoroutine(std::function<Task<expected<void, std::string>>(std::stop_token)> func) noexcept;
        void onSceneChanged() noexcept;
        void notifyAssetPathChanged(const std::filesystem::path& newPath, const std::filesystem::path& oldPath) noexcept;
    };


}
