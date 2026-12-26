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
    class BX_NO_VTABLE IEditorAssetListener
    {
    public:
        using Message = google::protobuf::Message;
        using Descriptor = google::protobuf::Descriptor;

        virtual ~IEditorAssetListener() = default;
        virtual void onAssetUpdated(const Message& asset, const std::filesystem::path& path) noexcept = 0;
        virtual void onAssetPathChanged(const Message& asset, const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept = 0;
        virtual void onAssetDeleted(const Descriptor& desc, const std::filesystem::path& path) noexcept = 0;
    };

    class EditorProject final
    {
    public:
        using Message = google::protobuf::Message;

        EditorProject(App& app) noexcept;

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
        expected<bool, std::string> destroyEntity(EntityId entity) noexcept;
        expected<bool, std::string> reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept;

        template <typename T, typename Def = T::Definition>
        expected<void, std::string> updateEntityComponent(EntityId entityId, const Def& def) noexcept
        {
            if(!_sceneDefWrapper.setComponent(entityId, def))
            {
                return unexpected{"failed to update entity component definition"};
            }
            if(_scene)
            {
                auto& context = getComponentLoadContext();
                auto entity = context.getEntity(entityId);
                auto& comp = _scene->getOrAddComponent<T>(entity);
                auto loadResult = SceneArchive::loadComponent(comp, def, context);
                if(!loadResult)
                {
                    return unexpected{std::move(loadResult).error()};
                }
            }
            onSceneChanged();
            return {};
        }

        template <typename T, typename Def = T::Definition>
        expected<void, std::string> removeEntityComponent(EntityId entityId) noexcept
        {
            if(!_sceneDefWrapper.removeComponent<Def>(entityId))
            {
                return unexpected{"failed to remove entity component definition"};
            }
            if(_scene)
            {
                auto entity = getComponentLoadContext().getEntity(entityId);
                auto viewResult = _scene->removeComponent<T>(entity);
                if(!viewResult)
                {
                    return unexpected{"failed to remove entity component"};
                }
            }
            onSceneChanged();
            return {};
        }
        
        template<typename T, typename Def = T::Definition>
        expected<void, std::string> updateSceneComponent(const Def& def) noexcept
        {
            if(!_sceneDefWrapper.setSceneComponent(def))
            {
                return unexpected{"failed to update scene component definition"};
            }
            if (_scene)
            {
                auto compResult = _scene->getOrAddSceneComponent<T>();
                if(!compResult)
                {
                    return unexpected{std::move(compResult).error()};
                }
                auto& comp = compResult.value().get();
                auto loadResult = SceneArchive::loadComponent(comp, def, getComponentLoadContext());
                if(!loadResult)
                {
                    return unexpected{std::move(loadResult).error()};
                }
            }
            onSceneChanged();
            return {};
        }

        template <typename T, typename Def = T::Definition>
        expected<void, std::string> removeSceneComponent() noexcept
        {
            if(!_sceneDefWrapper.removeSceneComponent<Def>())
            {
                return unexpected{"failed to remove scene definition component"};
            }
            if(_scene)
            {
                auto viewResult = _scene->removeSceneComponent<T>();
                if(!viewResult)
                {
                    return unexpected{std::move(viewResult).error()};
                }
            }

            onSceneChanged();
            return {};
        }

        template<typename T, typename Def = T::Definition>
        expected<void, std::string> updateCameraComponent(EntityId entityId, const Def& def) noexcept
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
            if (_scene)
            {
                auto& context = getComponentLoadContext();
                auto entity = context.getEntity(entityId);
                auto& cam = _scene->getOrAddComponent<Camera>(entity);
                auto compResult = cam.getOrAddComponent<T>();
                if(!compResult)
                {
                    return unexpected{std::move(compResult).error()};
                }
                auto loadResult = SceneArchive::loadComponent(compResult.value().get(), def, context);
                if(!loadResult)
                {
                    return unexpected{std::move(loadResult).error()};
                }
            }
            onSceneChanged();
            return {};
        }

        
        template <typename T, typename Def = T::Definition>
        expected<void, std::string> removeCameraComponent(EntityId entityId) noexcept
        {
            auto camDef = _sceneDefWrapper.getComponent<Camera::Definition>(entityId);
            if(!camDef)
            {
                return unexpected<std::string>{"missing camera definition"};
            }
            CameraDefinitionWrapper camWrap{*camDef};
            if(!camWrap.removeComponent<Def>())
            {
                return unexpected{"failed to remove camera component definition"};
            }
            if(_scene)
            {
                auto entity = getComponentLoadContext().getEntity(entityId);
                expected<bool, std::string> viewResult = false;
                if(auto cam = _scene->getComponent<Camera>(entity))
                {
                    viewResult = cam->removeComponent<T>();
                }
                if(!viewResult)
                {
                    return unexpected{std::move(viewResult).error()};
                }
            }
            onSceneChanged();
            return {};
        }

        template <typename T, typename Def = T::Definition>
        expected<std::filesystem::path, std::string> addAsset(const std::filesystem::path& path, const Def& def) noexcept
        {
            auto result = _sceneDefWrapper.addAsset(path, def);
            if (result)
            {
                notifyAssetUpdated(*result);
            }
            onSceneChanged();
            return result;
        }

        template <typename T, typename Def = T::Definition>
        expected<void, std::string> updateAsset(const std::filesystem::path& path, const Def& def) noexcept
        {
            if (!_sceneDefWrapper.setAsset(path, def))
            {
                return unexpected{"failed to set asset definition"};
            }
            auto result = getAssets().template reloadAsset<T>(path);
            notifyAssetUpdated(path);
            onSceneChanged();
            return result;
        }

        template <typename T, typename Def = T::Definition>
        expected<void, std::string> removeAsset(const std::filesystem::path& path) noexcept
        {
            if (!_sceneDefWrapper.removeAsset(path))
            {
                return unexpected{"failed to remove asset definition"};
            }
            auto desc = Def::GetDescriptor();
            getAssets().template removeAsset<T>(path);
            for (auto listener : _assetListeners)
            {
                listener->onAssetDeleted(*desc, path);
            }
            onSceneChanged();
            return {};
        }

        void addAssetListener(IEditorAssetListener& listener) noexcept;
        bool removeAssetListener(IEditorAssetListener& listener) noexcept;

        expected<std::filesystem::path, std::string> changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept;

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
        template<typename T>
        void addAssetReferenceUpdater() noexcept
        {
            auto& updater = _assetReferenceUpdaters.emplace_back(std::make_unique<T>(_sceneDefWrapper));
            addAssetListener(*updater);
        }
        void notifyAssetPathChanged(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept;
        void notifyAssetUpdated(const std::filesystem::path& path) noexcept;
        std::vector<IEditorAssetListener*> _assetListeners;
        std::vector<std::unique_ptr<IEditorAssetListener>> _assetReferenceUpdaters;
    };


}
