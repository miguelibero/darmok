#pragma once

#include <darmok/asset_pack.hpp>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/protobuf/scene.pb.h>
#include <darmok/scene_fwd.hpp>
#include <darmok/scene_serialize.hpp>

#include <functional>
#include <optional>
#include <string>
#include <variant>

namespace darmok
{
    class SceneLoaderImpl final : public IComponentLoadContext
    {
      public:
        using Result = SceneLoader::Result;
        using EntityResult = SceneLoader::EntityResult;
        using LoadFunction = SceneLoader::LoadFunction;
        using ComponentData = SceneLoader::ComponentData;
        using Message = SceneLoader::Message;
        using Any = SceneLoader::Any;
        using Definition = protobuf::Scene;
        using ComponentListener = SceneLoader::ComponentListener;

        SceneLoaderImpl() noexcept;

        // IComponentLoadContext
        IAssetContext& getAssets() noexcept override;
        const Scene& getScene() const noexcept override;
        Scene& getScene() noexcept override;
        Entity getEntity(EntityId entityId) const noexcept override;

        // SceneLoader
        void reload() noexcept;
        void setWorkCallQueue(OptionalRef<ICallQueue> queue) noexcept;
        LoadProgress& getProgress() noexcept;
        Task<EntityResult> load(std::stop_token stop, const Scene::Definition& sceneDef, Scene& scene) noexcept;
        void operator()(std::underlying_type_t<Entity>& count) noexcept;
        void operator()(Entity& entity) noexcept;

        const Definition& getDefinition() const noexcept;
        void addError(std::string_view error) noexcept;
        ComponentData getComponentData() noexcept;
        void addLoad(LoadFunction&& func);
        void addPostLoad(LoadFunction&& func);
        Result beforeLoadComponent(IdType typeId) noexcept;
        Result afterLoadComponent(IdType typeId) noexcept;
        entt::continuous_loader& getLoader() noexcept;

        AssetPack& getAssetPack() noexcept;
        const AssetPack& getAssetPack() const noexcept;
        void reloadAssets() noexcept;
        void setParent(Entity entity) noexcept;
        void setAssetPackConfig(AssetPackConfig assetConfig) noexcept;
        void addComponentListener(ComponentListener func) noexcept;
        void clearComponentListeners() noexcept;
        Result callComponentListeners(const Any& compAny, Entity entity) noexcept;

      private:
        static Scene _emptyScene;
        OptionalRef<Scene> _scene;
        OptionalRef<const Definition> _sceneDefRef;
        Definition _sceneDef;
        Entity _parentEntity{entt::null};
        std::vector<ComponentListener> _compListeners;
        AssetPackConfig _assetConfig;
        mutable std::unique_ptr<AssetPack> _assetPack;
        entt::continuous_loader _loader;
        size_t _count{0};
        entt::id_type _typeId{0};
        std::vector<std::string> _errors;
        std::vector<LoadFunction> _postLoadFuncs;
        std::vector<LoadFunction> _loadFuncs;
        OptionalRef<ICallQueue> _queue;
        LoadProgress _progress;

        void createAssetPack() const noexcept;
    };
} // namespace darmok