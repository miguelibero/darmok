#pragma once

#include <darmok/camera.hpp>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/loader.hpp>
#include <darmok/program_core.hpp>
#include <darmok/progress.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/protobuf/scene.pb.h>
#include <darmok/render_scene.hpp>
#include <darmok/scene.hpp>

#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

namespace darmok
{
    class DARMOK_EXPORT ConstSceneDefinitionWrapper
    {
      public:
        using Definition = protobuf::Scene;
        using Message = google::protobuf::Message;
        using Any = google::protobuf::Any;
        using RegistryComponents = protobuf::RegistryComponents;
        using Transform = protobuf::Transform;
        using Prefab = protobuf::Prefab;

        struct RaycastHit
        {
            EntityId entity;
            float distance = 0.F;
            glm::vec3 position;
            float length = 0.F;
        };

        ConstSceneDefinitionWrapper(const Definition& def) noexcept;
        [[nodiscard]] const std::string& getName() const noexcept;
        [[nodiscard]] const Definition& getDefinition() const noexcept;
        [[nodiscard]] OptionalRef<const Any> getSceneComponent(IdType typeId) const noexcept;
        [[nodiscard]] bool hasSceneComponent(IdType typeId) const noexcept;
        std::vector<std::reference_wrapper<const Any>> getSceneComponents() noexcept;

        [[nodiscard]] EntityId getRootEntity() const noexcept;
        [[nodiscard]] std::vector<EntityId> getRootEntities() const noexcept;
        [[nodiscard]] std::vector<EntityId> getEntities() const noexcept;
        [[nodiscard]] std::vector<EntityId> getChildren(EntityId entity) const noexcept;
        [[nodiscard]] OptionalRef<const RegistryComponents> getTypeComponents(IdType typeId) const noexcept;
        [[nodiscard]] std::vector<std::reference_wrapper<const Any>> getComponents(EntityId entity) const noexcept;
        [[nodiscard]] OptionalRef<const Any> getComponent(EntityId entity, IdType typeId) const noexcept;
        [[nodiscard]] bool isDescendant(EntityId entity1, EntityId entity2) const noexcept;
        [[nodiscard]] EntityId getEntity(const Any& anyComp) const noexcept;
        [[nodiscard]] bool hasComponent(EntityId entity, IdType typeId) const noexcept;
        [[nodiscard]] size_t getComponentCount(IdType typeId) const noexcept;
        [[nodiscard]] bool empty() const noexcept;

        [[nodiscard]] std::vector<RaycastHit> raycastAll(const Ray& ray, float maxDistance = std::numeric_limits<float>::max()) const noexcept;
        [[nodiscard]] std::optional<RaycastHit> raycast(const Ray& ray, float maxDistance = std::numeric_limits<float>::max()) const noexcept;
        [[nodiscard]] BoundingBox getEntityBounds(EntityId entity) const noexcept;
        [[nodiscard]] glm::mat4 getWorldMatrix(EntityId entity) const noexcept;

        [[nodiscard]] std::optional<std::filesystem::path> getAssetPath(const Any& anyAsset) const noexcept;
        [[nodiscard]] std::vector<std::filesystem::path> getAssetPaths(IdType typeId) const noexcept;
        [[nodiscard]] std::vector<std::filesystem::path> getFolderAssetPaths(const std::filesystem::path& folderPath) const noexcept;
        [[nodiscard]] std::unordered_map<std::filesystem::path, OptionalRef<const Any>> getAssets(IdType typeId) const noexcept;
        [[nodiscard]] std::unordered_map<std::filesystem::path, OptionalRef<const Any>> getAssets(const std::filesystem::path& parentPath) const noexcept;
        [[nodiscard]] OptionalRef<const Any> getAsset(const std::filesystem::path& path) const noexcept;
        [[nodiscard]] bool hasAsset(const std::filesystem::path& path) const noexcept;

        template <typename T>
        [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] [[nodiscard]] std::optional<T> getSceneComponent() const noexcept
        {
            if(auto const any = getSceneComponent(protobuf::getTypeId<T>()))
            {
                T comp;
                if(any->UnpackTo(&comp))
                {
                    return comp;
                }
            }
            return std::nullopt;
        }

        template <typename T>
        [[nodiscard]] bool hasSceneComponent() const noexcept
        {
            return hasSceneComponent(protobuf::getTypeId<T>());
        }

        template <typename T>
        [[nodiscard]] size_t getComponentCount() const noexcept
        {
            return getComponentCount(protobuf::getTypeId<T>());
        }

        template <typename T>
        [[nodiscard]] std::unordered_map<EntityId, T> getTypeComponents() const noexcept
        {
            std::unordered_map<EntityId, T> comps;
            if(auto const typeComps = getTypeComponents(protobuf::getTypeId<T>()))
            {
                for(auto& [entityId, any] : typeComps->components())
                {
                    T comp;
                    if(any.UnpackTo(&comp))
                    {
                        comps[entityId] = std::move(comp);
                    }
                }
            }
            return comps;
        }

        template <typename T>
        [[nodiscard]] std::optional<T> getComponent(EntityId entity) const noexcept
        {
            if(auto const any = getComponent(entity, protobuf::getTypeId<T>()))
            {
                T comp;
                if(any->UnpackTo(&comp))
                {
                    return comp;
                }
            }
            return std::nullopt;
        }

        template <typename T>
        [[nodiscard]] bool hasComponent(EntityId entity) const noexcept
        {
            return hasComponent(entity, protobuf::getTypeId<T>());
        }

        template <typename T>
        [[nodiscard]] std::vector<std::filesystem::path> getAssetPaths() const noexcept
        {
            return getAssetPaths(protobuf::getTypeId<T>());
        }

        template <typename T>
        [[nodiscard]] [[nodiscard]] [[nodiscard]] std::unordered_map<std::filesystem::path, T> getAssets() const noexcept
        {
            std::unordered_map<std::filesystem::path, T> assets;
            for(auto& [path, any] : getAssets(protobuf::getTypeId<T>()))
            {
                T asset;
                if(any->UnpackTo(&asset))
                {
                    assets[path] = std::move(asset);
                }
            }
            return assets;
        }

        template <typename T>
        [[nodiscard]] [[nodiscard]] std::optional<T> getAsset(const std::filesystem::path& path) const noexcept
        {
            if(auto const any = getAsset(path))
            {
                T asset;
                if(any->UnpackTo(&asset))
                {
                    return asset;
                }
            }
            return std::nullopt;
        }

        template <typename C>
        bool forEachEntity(const C& callback)
        {
            for(auto& entity : getEntities())
            {
                if(callback(entity))
                {
                    return true;
                }
            }
            return false;
        }

        template <typename C>
        bool forEachParent(EntityId entity, const C& callback) const
        {
            if(entity == entt::null)
            {
                return false;
            }
            auto optTrans = getComponent<Transform>(entity);
            if(!optTrans)
            {
                return false;
            }
            auto& trans = optTrans.value();
            if(callback(entity, trans))
            {
                return true;
            }
            auto const parent = trans.parent();
            if(parent == nullEntityId)
            {
                return false;
            }
            return forEachParent(parent, callback);
        }

        template <typename C>
        bool forEachChild(const C& callback)
        {
            for(auto root : getRootEntities())
            {
                if(forEachChild(root, callback))
                {
                    return true;
                }
            }
            return false;
        }

        template <typename C>
        bool forEachChild(EntityId entity, const C& callback)
        {
            if(entity == entt::null)
            {
                return false;
            }
            auto optTrans = getComponent<Transform>(entity);
            if(!optTrans)
            {
                return false;
            }
            auto& trans = optTrans.value();
            if(callback(entity, trans))
            {
                return true;
            }
            for(auto const& entity : getChildren(entity))
            {
                if(forEachChild(entity, callback))
                {
                    return true;
                }
            }
            return false;
        }

      protected:
        static std::optional<std::filesystem::path> getChildPath(const std::filesystem::path& path, const std::filesystem::path& parentPath) noexcept;

      private:
        OptionalRef<const Definition> _def;
    };

    class BX_NO_VTABLE ISceneDefinitionEntityUpdater
    {
      public:
        virtual ~ISceneDefinitionEntityUpdater() = default;
        virtual EntityId createEntity() noexcept = 0;
        virtual bool destroyEntity(EntityId entity) noexcept = 0;
        virtual expected<EntityId, std::string> reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept = 0;
    };

    class BX_NO_VTABLE ISceneDefinitionComponentUpdater
    {
      public:
        using Message = google::protobuf::Message;

        virtual ~ISceneDefinitionComponentUpdater() = default;
        virtual bool setSceneComponent(const Message& def) noexcept = 0;
        virtual bool removeSceneComponent(IdType type) noexcept = 0;
    };

    class BX_NO_VTABLE ISceneDefinitionEntityComponentUpdater
    {
      public:
        using Message = google::protobuf::Message;

        virtual ~ISceneDefinitionEntityComponentUpdater() = default;
        virtual bool setEntityComponent(EntityId entityId, const Message& def) noexcept = 0;
        virtual bool removeEntityComponent(EntityId entityId, IdType type) noexcept = 0;
    };

    class BX_NO_VTABLE ISceneDefinitionCameraComponentUpdater
    {
      public:
        using Message = google::protobuf::Message;

        virtual ~ISceneDefinitionCameraComponentUpdater() = default;
        virtual bool setCameraComponent(EntityId entityId, const Message& def) noexcept = 0;
        virtual bool removeCameraComponent(EntityId entityId, IdType type) noexcept = 0;
    };

    class BX_NO_VTABLE ISceneDefinitionAssetUpdater
    {
      public:
        using Message = google::protobuf::Message;

        virtual ~ISceneDefinitionAssetUpdater() = default;

        virtual std::optional<std::filesystem::path> addAsset(const std::filesystem::path& pathPrefix, const Message& def) noexcept = 0;
        virtual bool setAsset(const std::filesystem::path& path, const Message& def) noexcept = 0;
        virtual bool removeAsset(const std::filesystem::path& path) noexcept = 0;
        virtual bool changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept = 0;
    };

    class BX_NO_VTABLE ISceneDefinitionUpdater : public ISceneDefinitionEntityUpdater, public ISceneDefinitionComponentUpdater, public ISceneDefinitionEntityComponentUpdater, public ISceneDefinitionCameraComponentUpdater, public ISceneDefinitionAssetUpdater
    {
    };

    class BX_NO_VTABLE ISceneDefinitionEntityListener
    {
      public:
        virtual ~ISceneDefinitionEntityListener() = default;
        virtual void onEntityCreated(EntityId entityI) noexcept;
        virtual void onEntityDestroyed(EntityId entityId) noexcept;
        virtual void onEntityReparented(EntityId entityId, EntityId parentId, EntityId oldParentId) noexcept;
    };

    class BX_NO_VTABLE ISceneDefinitionComponentListener
    {
      public:
        using Any = google::protobuf::Any;

        virtual ~ISceneDefinitionComponentListener() = default;
        virtual void onSceneComponentUpdated(const Any& comp) noexcept;
        virtual void onSceneComponentRemoved(const Any& comp) noexcept;
    };

    class BX_NO_VTABLE ISceneDefinitionEntityComponentListener
    {
      public:
        using Any = google::protobuf::Any;

        virtual ~ISceneDefinitionEntityComponentListener() = default;
        virtual void onEntityComponentUpdated(EntityId entityId, const Any& comp) noexcept;
        virtual void onEntityComponentRemoved(EntityId entityId, const Any& comp) noexcept;
    };

    class BX_NO_VTABLE ISceneDefinitionCameraComponentListener
    {
      public:
        using Any = google::protobuf::Any;

        virtual ~ISceneDefinitionCameraComponentListener() = default;
        virtual void onCameraComponentUpdated(EntityId entityId, const Any& comp) noexcept;
        virtual void onCameraComponentRemoved(EntityId entityId, const Any& comp) noexcept;
    };

    class BX_NO_VTABLE ISceneDefinitionAssetListener
    {
      public:
        using Any = google::protobuf::Any;

        virtual ~ISceneDefinitionAssetListener() = default;
        virtual void onAssetAdded(const std::filesystem::path& path, const Any& asset) noexcept;
        virtual void onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept;
        virtual void onAssetPathChanged(const std::filesystem::path& path, const std::filesystem::path& oldPath, const Any& asset) noexcept;
        virtual void onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept;
    };

    class BX_NO_VTABLE ISceneDefinitionListener : public ISceneDefinitionEntityListener, public ISceneDefinitionComponentListener, public ISceneDefinitionEntityComponentListener, public ISceneDefinitionCameraComponentListener, public ISceneDefinitionAssetListener
    {
    };

    class DARMOK_EXPORT SceneDefinitionWrapper final : public ConstSceneDefinitionWrapper, public ISceneDefinitionUpdater
    {
      public:
        using Definition = protobuf::Scene;
        using Message = google::protobuf::Message;
        using Any = google::protobuf::Any;
        using RegistryComponents = protobuf::RegistryComponents;
        using Prefab = protobuf::Prefab;

        SceneDefinitionWrapper(Definition& def) noexcept;
        void setName(std::string_view name) noexcept;
        Definition& getDefinition() noexcept;
        std::vector<std::reference_wrapper<Any>> getSceneComponents() noexcept;
        void clearSceneComponents() noexcept;

        // ISceneDefinitionEntityUpdater
        EntityId createEntity() noexcept override;
        bool destroyEntity(EntityId entity) noexcept override;
        expected<EntityId, std::string> reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept override;

        // ISceneDefinitionComponentUpdater
        bool setSceneComponent(const Message& comp) noexcept override;
        bool removeSceneComponent(IdType typeId) noexcept override;

        // ISceneDefinitionEntityComponentUpdater
        bool setEntityComponent(EntityId entity, const Message& comp) noexcept override;
        bool removeEntityComponent(EntityId entity, IdType typeId) noexcept override;

        // ISceneDefinitionCameraComponentUpdater
        bool setCameraComponent(EntityId entityId, const Message& def) noexcept override;
        bool removeCameraComponent(EntityId entityId, IdType type) noexcept override;

        // ISceneDefinitionAssetUpdater
        std::optional<std::filesystem::path> addAsset(const std::filesystem::path& pathPrefix, const Message& asset) noexcept override;
        bool setAsset(const std::filesystem::path& path, const Message& asset) noexcept override;
        bool removeAsset(const std::filesystem::path& path) noexcept override;
        bool changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept override;

        bool setComponent(EntityId entity, const Message& comp) noexcept;
        bool removeComponent(EntityId entity, IdType typeId) noexcept;
        std::vector<std::reference_wrapper<Any>> getComponents(EntityId entity) noexcept;
        OptionalRef<RegistryComponents> getTypeComponents(IdType typeId) noexcept;
        OptionalRef<Any> getComponent(EntityId entity, IdType typeId) noexcept;

        EntityId removeComponent(const Any& anyComp) noexcept;
        void clearEntities() noexcept;

        std::unordered_map<std::filesystem::path, OptionalRef<Any>> getAssets(IdType typeId = 0) noexcept;
        std::unordered_map<std::filesystem::path, OptionalRef<Any>> getAssets(const std::filesystem::path& parentPath) noexcept;
        OptionalRef<Any> getAsset(const std::filesystem::path& path);
        bool removeAsset(const Any& anyAsset) noexcept;
        void clearAssets() noexcept;

        void applyPrefabs() noexcept;
        void applyPrefab(const Definition& prefab, EntityId parentEntity = nullEntityId) noexcept;

        template <typename T>
        bool removeSceneComponent() noexcept
        {
            return removeSceneComponent(protobuf::getTypeId<T>());
        }

        template <typename T>
        T getOrAddSceneComponent() noexcept
        {
            T comp;
            if(auto any = ConstSceneDefinitionWrapper::getSceneComponent(protobuf::getTypeId<T>()))
            {
                if(any->UnpackTo(&comp))
                {
                    return comp;
                }
            }
            setSceneComponent(comp);
            return comp;
        }

        template <typename T>
        [[nodiscard]] std::unordered_map<EntityId, T> getTypeComponents() const noexcept
        {
            return ConstSceneDefinitionWrapper::getTypeComponents<T>();
        }

        template <typename T>
        std::optional<T> getComponent(EntityId entity) const noexcept
        {
            if(auto any = ConstSceneDefinitionWrapper::getComponent(entity, protobuf::getTypeId<T>()))
            {
                T comp;
                if(any->UnpackTo(&comp))
                {
                    return comp;
                }
            }
            return std::nullopt;
        }

        template <typename T>
        T getOrAddComponent(EntityId entity) noexcept
        {
            T comp;
            if(auto any = ConstSceneDefinitionWrapper::getComponent(entity, protobuf::getTypeId<T>()))
            {
                if(any->UnpackTo(&comp))
                {
                    return comp;
                }
            }
            setComponent(entity, comp);
            return comp;
        }

        template <typename T>
        [[nodiscard]] [[nodiscard]] std::optional<T> getAsset(const std::filesystem::path& path) const noexcept
        {
            return ConstSceneDefinitionWrapper::getAsset<T>(path);
        }

        template <typename T>
        [[nodiscard]] [[nodiscard]] [[nodiscard]] std::unordered_map<std::filesystem::path, T> getAssets() const noexcept
        {
            return ConstSceneDefinitionWrapper::getAssets<T>();
        }

        template <typename T>
        bool removeAsset(const std::filesystem::path& path) noexcept
        {
            return removeAsset(protobuf::getTypeId<T>(), path);
        }

        template <typename T>
        bool removeComponent(EntityId entity) noexcept
        {
            return removeComponent(entity, protobuf::getTypeId<T>());
        }

        using IEntityListener = ISceneDefinitionEntityListener;
        using ISceneComponentListener = ISceneDefinitionComponentListener;
        using IEntityComponentListener = ISceneDefinitionEntityComponentListener;
        using ICameraComponentListener = ISceneDefinitionCameraComponentListener;
        using IAssetListener = ISceneDefinitionAssetListener;

        void addEntityListener(IEntityListener& listener) noexcept;
        void addSceneComponentListener(ISceneComponentListener& listener) noexcept;
        void addEntityComponentListener(IEntityComponentListener& listener) noexcept;
        void addCameraComponentListener(ICameraComponentListener& listener) noexcept;
        void addAssetListener(IAssetListener& listener) noexcept;

        bool removeEntityListener(IEntityListener& listener) noexcept;
        bool removeSceneComponentListener(ISceneComponentListener& listener) noexcept;
        bool removeEntityComponentListener(IEntityComponentListener& listener) noexcept;
        bool removeCameraComponentListener(ICameraComponentListener& listener) noexcept;
        bool removeAssetListener(IAssetListener& listener) noexcept;

      private:
        OptionalRef<Definition> _def;

        std::vector<std::reference_wrapper<IEntityListener>> _entityListeners;
        std::vector<std::reference_wrapper<ISceneComponentListener>> _sceneCompListeners;
        std::vector<std::reference_wrapper<IEntityComponentListener>> _entityCompListeners;
        std::vector<std::reference_wrapper<ICameraComponentListener>> _cameraCompListeners;
        std::vector<std::reference_wrapper<IAssetListener>> _assetListeners;

        bool changeAssetFilePath(const Any& asset, const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept;
        bool changeAssetFolderPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept;
        void notifyAssetPathChanged(const std::filesystem::path& newPath, const std::filesystem::path& oldPath) noexcept;
    };

    class DARMOK_EXPORT BX_NO_VTABLE ISceneDefinitionLoader : public ILoader<protobuf::Scene>
    {
    };

    class App;
    class Scene;
    class IAssetContext;

    class DARMOK_EXPORT BX_NO_VTABLE IComponentLoadContext
    {
      public:
        virtual ~IComponentLoadContext() = default;
        virtual IAssetContext& getAssets() noexcept = 0;
        [[nodiscard]] virtual const Scene& getScene() const noexcept = 0;
        virtual Scene& getScene() noexcept = 0;
        [[nodiscard]] virtual Entity getEntity(EntityId entityId) const noexcept = 0;
    };

    using DataSceneDefinitionLoader = DataProtobufLoader<ISceneDefinitionLoader>;

    class Scene;
    class AssetPack;
    class AssetPackConfig;

    struct ComponentRef final
    {
        Entity entity;
        IdType type;
    };

    template <typename Arg>
    class DARMOK_EXPORT BX_NO_VTABLE IBasicSceneLoader
    {
      public:
        using Error = std::string;
        using Definition = protobuf::Scene;
        using Result = expected<Entity, Error>;
        using Argument = Arg;
        virtual ~IBasicSceneLoader() = default;
        virtual Result operator()(Scene& scene, Argument arg) = 0;
    };

    struct SceneConverterComponentData
    {
        EntityId entityId;
        OptionalRef<const google::protobuf::Any> any;
    };

    class SceneLoaderImpl;

    template <typename T, typename Def = T::Definition>
    concept HasBasicSceneComponentLoad = HasDefinitionLoad<T, Def>;

    template <typename T, typename Def = T::Definition>
    concept HasContextSceneComponentLoad = requires(T& c, const Def& def, IComponentLoadContext& ctx) {
        { c.load(def, ctx) } -> std::same_as<expected<void, std::string>>;
    };

    class SceneArchive final
    {
      public:
        using Result = expected<void, std::string>;
        using LoadFunction = std::function<Result()>;
        using ComponentData = SceneConverterComponentData;
        using Message = protobuf::Message;
        using Any = google::protobuf::Any;

        SceneArchive(SceneLoaderImpl& impl) noexcept;

        void operator()(std::underlying_type_t<Entity>& count) noexcept;
        void operator()(Entity& entity) noexcept;

        template <typename T>
        void operator()(T& /*obj*/) noexcept
        {
            auto data = getComponentData();
            if(!data.any)
            {
                return;
            }
            // we need to delay the load() calls to guarantee that
            // all the components are present before
            addPostLoad([this, data = std::move(data)]
            {
                return doLoad<T>(std::move(data));
            });
        }

        template <typename T, typename Def = T::Definition>
        static expected<void, std::string> loadComponent(T& comp, const Def& def, OptionalRef<IComponentLoadContext> ctxt = nullptr) noexcept
        {
            if constexpr(HasContextSceneComponentLoad<T, Def>)
            {
                if(!ctxt)
                {
                    return unexpected<std::string>{"missing component load context"};
                }
                return comp.load(def, *ctxt);
            }
            else if constexpr(HasBasicSceneComponentLoad<T, Def>)
            {
                return comp.load(def);
            }
            else if constexpr(std::is_assignable_v<T&, Def>)
            {
                comp = def;
                return {};
            }
            else if constexpr(IsConvertible<T, Def> && std::is_assignable_v<T&, T>)
            {
                comp = convert<T>(def);
                return {};
            }
            else
            {
                static_assert(false, "missing component class load implementation");
                // return unexpected<std::string>{ "could not load component" };
            }
        }

        template <typename T, typename Def = T::Definition>
        expected<std::reference_wrapper<T>, std::string> loadSceneComponent(Def def) noexcept
        {
            auto compResult = getScene().getOrAddSceneComponent<T>();
            if(!compResult)
            {
                return compResult;
            }
            auto loadResult = loadComponent<T, Def>((*compResult).get(), def, getComponentLoadContext());
            if(!loadResult)
            {
                return unexpected{std::move(loadResult).error()};
            }
            return compResult;
        }

        template <typename T, typename Def = T::Definition>
        expected<std::reference_wrapper<T>, std::string> loadCameraComponent(Entity entity, Def def) noexcept
        {
            return catchExceptions([&] -> expected<std::reference_wrapper<T>, std::string>
            {
                auto const cam = getScene().getComponent<Camera>(entity);
                if(!cam)
                {
                    return unexpected<std::string>{"missing camera for entity " + std::to_string(entity)};
                }
                auto compResult = cam->getOrAddComponent<T>();
                if(!compResult)
                {
                    return compResult;
                }
                auto loadResult = loadComponent<T, Def>(compResult.value().get(), def, getComponentLoadContext());
                if(!loadResult)
                {
                    return unexpected{std::move(loadResult).error()};
                }
                return compResult;
            });
        }

      private:
        SceneLoaderImpl& _impl;

        template <typename T>
        expected<void, std::string> doLoad(ComponentData data) noexcept
        {
            if(!data.any)
            {
                return unexpected<std::string>{"Empty any when loading component"};
            }
            auto const entity = getEntity(data.entityId);
            auto const comp = getScene().getComponent<T>(entity);
            if(!comp)
            {
                return unexpected<std::string>{"Missing entity component"};
            }

            using Def = T::Definition;
            Def def;
            if(!data.any->UnpackTo(&def))
            {
                return unexpected<std::string>{"Could not unpack component"};
            }

            auto result = SceneArchive::loadComponent(*comp, def, getComponentLoadContext());
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }

            return callComponentListeners(*data.any, entity);
        }

        [[nodiscard]] Entity getEntity(EntityId entityId) const noexcept;
        Scene& getScene() noexcept;
        void addError(std::string_view error) noexcept;
        ComponentData getComponentData() noexcept;
        IComponentLoadContext& getComponentLoadContext() noexcept;
        void addPostLoad(LoadFunction&& func);
        Result callComponentListeners(const Any& compAny, Entity entity) noexcept;
    };

    class SceneLoader final
    {
      public:
        using EntityResult = expected<Entity, std::string>;
        using Result = expected<void, std::string>;
        using LoadFunction = std::function<Result()>;
        using Definition = protobuf::Scene;
        using ComponentData = SceneConverterComponentData;
        using Message = protobuf::Message;
        using Any = google::protobuf::Any;
        using ComponentListener = std::function<expected<void, std::string>(const Any& compAny, Entity entity)>;

        SceneLoader() noexcept;
        ~SceneLoader() noexcept;
        SceneLoader(const SceneLoader& other) = delete;
        SceneLoader& operator=(const SceneLoader& other) = delete;

        template <typename T, typename Def = T::Definition>
        void registerComponent()
        {
            auto func = [this] -> expected<void, std::string>
            {
                return loadComponent<T, Def>();
            };
            addLoad(std::move(func));
        }

        template <typename T, typename Def = T::Definition>
            requires std::is_base_of_v<ISceneComponent, T>
        void registerSceneComponent()
        {
            auto func = [this] -> expected<void, std::string>
            {
                auto result = loadSceneComponent<T, Def>();
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
                return {};
            };
            addLoad(std::move(func));
        }

        template <typename T, typename Def = T::Definition>
            requires std::is_base_of_v<ICameraComponent, T>
        void registerCameraComponent()
        {
            auto func = [this] -> expected<void, std::string>
            {
                return loadCameraComponent<T, Def>();
            };
            addLoad(std::move(func));
        }

        Entity addEntity(EntityId entityId) noexcept;

        [[nodiscard]] Task<EntityResult> loadAsync(std::stop_token stop, const Definition& sceneDef, Scene& scene) noexcept;

        EntityResult load(const Definition& sceneDef, Scene& scene) noexcept;

        IComponentLoadContext& getComponentLoadContext() noexcept;
        [[nodiscard]] const IComponentLoadContext& getComponentLoadContext() const noexcept;
        AssetPack& getAssetPack() noexcept;
        [[nodiscard]] const AssetPack& getAssetPack() const noexcept;

        SceneLoader& setParent(Entity entity) noexcept;
        SceneLoader& setAssetPackConfig(AssetPackConfig assetConfig) noexcept;
        SceneLoader& setWorkCallQueue(OptionalRef<ICallQueue> queue) noexcept;
        [[nodiscard]] LoadProgress& getProgress() noexcept;

        template <typename T>
        SceneLoader& addComponentListener(std::function<void(const typename T::Definition&, Entity)>&& func) noexcept
        {
            return addComponentListener([func = std::move(func)](const Any& compAny, Entity entity)
            {
                typename T::Definition compDef;
                if(compAny.UnpackTo(&compDef))
                {
                    func(static_cast<const T::Definition&>(compDef), entity);
                }
            });
        }

        SceneLoader& addComponentListener(ComponentListener func) noexcept;
        SceneLoader& clearComponentListeners() noexcept;

        static Definition createDefinition(bool empty = true) noexcept;

      private:
        std::unique_ptr<SceneLoaderImpl> _impl;
        SceneArchive _archive;

        template <typename T, typename Def = typename T::Definition>
        Result loadComponent() noexcept
        {
            auto const typeId = protobuf::getTypeId<Def>();
            auto result = beforeLoadComponent(typeId);
            if(!result)
            {
                return result;
            }
            getLoader().get<T>(getArchive());
            return afterLoadComponent(typeId);
        }

        template <typename T, typename Def = typename T::Definition>
        expected<OptionalRef<T>, std::string> loadSceneComponent() noexcept
        {
            ConstSceneDefinitionWrapper const sceneDef{getDefinition()};
            if(auto def = sceneDef.getSceneComponent<Def>())
            {
                auto result = getArchive().loadSceneComponent<T>(std::move(*def));
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
                return (*result).get();
            }
            return OptionalRef<T>{};
        }

        template <typename T, typename Def = typename T::Definition>
        Result loadCameraComponent() noexcept
        {
            ConstSceneDefinitionWrapper const sceneDef{getDefinition()};
            auto const& context = getComponentLoadContext();
            for(auto& [entityId, camDef] : sceneDef.getTypeComponents<typename Camera::Definition>())
            {
                auto const entity = context.getEntity(entityId);
                if(auto compDef = ConstCameraDefinitionWrapper{camDef}.getComponent<Def>())
                {
                    auto result = getArchive().loadCameraComponent<T>(entity, std::move(*compDef));
                    if(!result)
                    {
                        return unexpected{std::move(result).error()};
                    }
                }
            }
            return {};
        }

        void addLoad(LoadFunction&& func);
        Result beforeLoadComponent(IdType typeId) noexcept;
        Result afterLoadComponent(IdType typeId) noexcept;
        entt::continuous_loader& getLoader() noexcept;
        SceneArchive& getArchive() noexcept;
        [[nodiscard]] const Definition& getDefinition() const noexcept;
    };

    struct DARMOK_EXPORT SceneDefinitionCompilerConfig final
    {
        ProgramCompilerConfig progCompiler;
        OptionalRef<bx::AllocatorI> alloc;
        bool generateTextureMips = true;
        std::optional<bgfx::VertexLayout> vertexLayout;
    };

    class DARMOK_EXPORT SceneDefinitionCompiler final
    {
      public:
        using Config = SceneDefinitionCompilerConfig;
        using Definition = protobuf::Scene;

        using Step = std::function<expected<void, std::string>(SceneDefinitionWrapper&)>;

        SceneDefinitionCompiler(Config config = {}, OptionalRef<IProgramDefinitionLoader> progLoader = nullptr) noexcept;
        SceneDefinitionCompiler& addStep(Step step) noexcept;
        expected<void, std::string> operator()(Definition& def);

      private:
        Config _config;
        std::vector<Step> _steps;
        bx::DefaultAllocator _defAlloc;
        OptionalRef<IProgramDefinitionLoader> _progLoader;
    };
} // namespace darmok

template <>
struct std::formatter<darmok::Entity> : public formatter<entt::entt_traits<darmok::Entity>::entity_type>
{
    template <typename FormatContext>
    auto format(const darmok::Entity& v, FormatContext& ctx) const
    {
        return formatter<entt::entt_traits<darmok::Entity>::entity_type>::format(entt::to_integral(v), ctx);
    }
};
