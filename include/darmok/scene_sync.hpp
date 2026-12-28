#pragma once

#include <darmok/scene_serialize.hpp>

namespace darmok
{
    template <typename T = google::protobuf::Any, typename V = std::string>
    class IObjectValueUpdater
    {
      public:
        virtual ~IObjectValueUpdater() = default;
        virtual bool check(const T& obj, const V& value) const noexcept = 0;
        virtual bool update(T& obj, const V& oldValue, const V& newValue) noexcept = 0;
    };

    template <typename T>
    class ReflectionFieldProtobufUpdater final : public IObjectValueUpdater<>
    {
      public:
        ReflectionFieldProtobufUpdater(const std::string& fieldName)
            : _fieldName{fieldName}
        {
        }

        bool check(const google::protobuf::Any& any, const std::string& value) const noexcept override
        {
            const auto* field = T::GetDescriptor()->FindFieldByName(_fieldName);
            if(!field)
            {
                return false;
            }
            if(auto message = getMessage(any))
            {

                return T::GetReflection()->GetString(*message, field) == value;
            }
            return false;
        }

        bool update(google::protobuf::Any& any, const std::string& oldValue, const std::string& newValue) noexcept override
        {
            const auto* field = T::GetDescriptor()->FindFieldByName(_fieldName);
            if(!field)
            {
                return false;
            }
            if(auto message = getMessage(any))
            {
                auto refl = T::GetReflection();
                if(refl->GetString(*message, field) == oldValue)
                {
                    refl->SetString(&*message, field, newValue);
                    return any.PackFrom(*message);
                }
            }
            return false;
        }

      private:
        std::string _fieldName;

        static std::optional<T> getMessage(const google::protobuf::Any& any)
        {
            T message;
            if(any.UnpackTo(&message))
            {
                return message;
            }
            return std::nullopt;
        }
    };

    template <typename T, typename V = std::string>
    class AnyPackProtobufUpdater final : public IObjectValueUpdater<google::protobuf::Any, V>
    {
      public:
        AnyPackProtobufUpdater(std::unique_ptr<IObjectValueUpdater<T, V>> updater)
            : _updater{std::move(updater)}
        {
        }

        bool check(const google::protobuf::Any& any, const V& value) const noexcept override
        {
            if(auto message = getMessage(any))
            {
                return _updater->check(*message, value);
            }
            return false;
        }

        bool update(google::protobuf::Any& any, const V& oldValue, const V& newValue) noexcept override
        {
            if(auto message = getMessage(any))
            {
                if(_updater->update(*message, oldValue, newValue))
                {
                    return any.PackFrom(*message);
                }
            }
            return false;
        }

      private:
        std::unique_ptr<IObjectValueUpdater<T, V>> _updater;

        static std::optional<T> getMessage(const google::protobuf::Any& any)
        {
            T message;
            if(any.UnpackTo(&message))
            {
                return message;
            }
            return std::nullopt;
        }
    };

    enum class SceneElementType
    {
        SceneComponent,
        EntityComponent,
        CameraComponent,
        Asset
    };

    class SceneDefinitionComponentUpdater : public ISceneDefinitionComponentListener
    {
      public:
        using Delegate = std::function<void(const Any& def)>;

        SceneDefinitionComponentUpdater(IComponentLoadContext& loadContext) noexcept;

        SceneDefinitionComponentUpdater& addUpdateDelegate(IdType type, Delegate&& delegate);
        SceneDefinitionComponentUpdater& addRemoveDelegate(IdType type, Delegate&& delegate);

        template <typename T, typename Def = T::Definition>
        SceneDefinitionComponentUpdater& addType()
        {
            static const auto typeId = protobuf::getTypeId<Def>();
            addUpdateDelegate(typeId, [this](const Any& any)
            {
                Def def;
                if(!any.UnpackTo(&def))
                {
                    return;
                }

                auto compResult = _loadContext.getScene().getOrAddSceneComponent<T>();
                if(!compResult)
                {
                    DARMOK_LOG_TRY_PREFIX(compResult, "adding scene component");
                    return;
                }
                auto& comp = compResult.value().get();
                auto loadResult = SceneArchive::loadComponent(comp, def, _loadContext);
                DARMOK_LOG_TRY_PREFIX(loadResult, "loading scene component");
            });
            addRemoveDelegate(typeId, [this](const Any& any)
            {
                (void)_loadContext.getScene().removeSceneComponent<T>();
            });

            return *this;
        }

      private:
        IComponentLoadContext& _loadContext;
        std::unordered_map<IdType, std::vector<Delegate>> _updateDelegates;
        std::unordered_map<IdType, std::vector<Delegate>> _removeDelegates;

        // ISceneDefinitionComponentListener
        void onSceneComponentUpdated(const Any& comp) noexcept override;
        void onSceneComponentRemoved(const Any& comp) noexcept override;
    };

    class SceneDefinitionEntityComponentUpdater : public ISceneDefinitionEntityComponentListener
    {
      public:
        using Delegate = std::function<void(EntityId entityId, const Any& def)>;

        SceneDefinitionEntityComponentUpdater(SceneLoader& loader) noexcept;

        SceneDefinitionEntityComponentUpdater& addUpdateDelegate(IdType type, Delegate&& delegate);
        SceneDefinitionEntityComponentUpdater& addRemoveDelegate(IdType type, Delegate&& delegate);

        template <typename T, typename Def = T::Definition>
        SceneDefinitionEntityComponentUpdater& addType()
        {
            static const auto typeId = protobuf::getTypeId<Def>();
            addUpdateDelegate(typeId, [this](EntityId entityId, const Any& any)
            {
                Def def;
                if(!any.UnpackTo(&def))
                {
                    return;
                }
                auto& context = getLoadContext();
                auto entity = context.getEntity(entityId);
                if(entity == entt::null)
                {
                    entity = _loader.addEntity(entityId);
                }
                if(entity == entt::null)
                {
                    logError("failed to create scene entity");
                    return;
                }
                auto& comp = context.getScene().getOrAddComponent<T>(entity);
                auto result = SceneArchive::loadComponent(comp, def, context);
                DARMOK_LOG_TRY_PREFIX(result, "loading entity component");
            });
            addRemoveDelegate(typeId, [this](EntityId entityId, const Any& any)
            {
                auto& context = getLoadContext();
                auto entity = context.getEntity(entityId);
                if(entity != entt::null)
                {
                    (void)context.getScene().removeComponent<T>(entity);
                }
            });

            return *this;
        }

      private:
        SceneLoader& _loader;
        std::unordered_map<IdType, std::vector<Delegate>> _updateDelegates;
        std::unordered_map<IdType, std::vector<Delegate>> _removeDelegates;

        IComponentLoadContext& getLoadContext() noexcept;

        // ISceneDefinitionEntityComponentListener
        void onEntityComponentUpdated(EntityId entityId, const Any& comp) noexcept override;
        void onEntityComponentRemoved(EntityId entityId, const Any& comp) noexcept override;
    };

    class SceneDefinitionCameraComponentUpdater : public ISceneDefinitionCameraComponentListener
    {
      public:
        using Delegate = std::function<void(EntityId entityId, const Any& def)>;

        SceneDefinitionCameraComponentUpdater(IComponentLoadContext& loadContext) noexcept;

        SceneDefinitionCameraComponentUpdater& addUpdateDelegate(IdType type, Delegate&& delegate);
        SceneDefinitionCameraComponentUpdater& addRemoveDelegate(IdType type, Delegate&& delegate);

        template <typename T, typename Def = T::Definition>
        SceneDefinitionCameraComponentUpdater& addType()
        {
            static const auto typeId = protobuf::getTypeId<Def>();
            addUpdateDelegate(typeId, [this](EntityId entityId, const Any& any)
            {
                Def def;
                if(!any.UnpackTo(&def))
                {
                    return;
                }

                auto entity = _loadContext.getEntity(entityId);
                auto& cam = _loadContext.getScene().getOrAddComponent<Camera>(entity);
                auto compResult = cam.getOrAddComponent<T>();
                if(!compResult)
                {
                    DARMOK_LOG_TRY_PREFIX(compResult, "adding camera component");
                    return;
                }
                auto& comp = compResult.value().get();
                auto loadResult = SceneArchive::loadComponent(comp, def, _loadContext);
                DARMOK_LOG_TRY_PREFIX(loadResult, "loading camera component");
            });

            addRemoveDelegate(typeId, [this](EntityId entityId, const Any& any)
            {
                auto entity = _loadContext.getEntity(entityId);
                if(auto cam = _loadContext.getScene().getComponent<Camera>(entity))
                {
                    (void)cam->removeComponent<T>();
                }
            });

            return *this;
        }

      private:
        IComponentLoadContext& _loadContext;
        std::unordered_map<IdType, std::vector<Delegate>> _updateDelegates;
        std::unordered_map<IdType, std::vector<Delegate>> _removeDelegates;

        // ISceneDefinitionCameraComponentListener
        void onCameraComponentUpdated(EntityId entityId, const Any& comp) noexcept override;
        void onCameraComponentRemoved(EntityId entityId, const Any& comp) noexcept override;
    };

    class SceneDefinitionAssetUpdater : public ISceneDefinitionAssetListener
    {
      public:
        using Delegate = std::function<void(const std::filesystem::path& path, const Any& def)>;

        SceneDefinitionAssetUpdater(IComponentLoadContext& loadContex) noexcept;

        SceneDefinitionAssetUpdater& addUpdateDelegate(IdType type, Delegate&& delegate);
        SceneDefinitionAssetUpdater& addRemoveDelegate(IdType type, Delegate&& delegate);

        template <typename T, typename Def = T::Definition>
        SceneDefinitionAssetUpdater& addType()
        {
            static const auto typeId = protobuf::getTypeId<Def>();
            addUpdateDelegate(typeId, [this](const std::filesystem::path& path, const Any& any)
            {
                auto result = _loadContext.getAssets().reloadAsset<T>(path);
                DARMOK_LOG_TRY_PREFIX(result, "reloading asset");
            });

            addRemoveDelegate(typeId, [this](const std::filesystem::path& path, const Any& any)
            {
                _loadContext.getAssets().removeAsset<T>(path);
            });

            return *this;
        }

      private:
        IComponentLoadContext& _loadContext;
        std::unordered_map<IdType, std::vector<Delegate>> _updateDelegates;
        std::unordered_map<IdType, std::vector<Delegate>> _removeDelegates;

        // ISceneDefinitionAssetListener
        void onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept override;
        void onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept override;
    };

    class SceneDefinitionAssetReferenceUpdater : public ISceneDefinitionAssetListener
    {
      public:
        using ElementType = SceneElementType;

        template <typename T = google::protobuf::Any>
        using IDelegate = IObjectValueUpdater<T>;

        struct DelegateConfig final
        {
            std::unique_ptr<IDelegate<>> delegate;
            ElementType elementType;
            IdType typeId;
            std::unordered_set<IdType> assetTypeIds;
        };

        SceneDefinitionAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept;
        SceneDefinitionAssetReferenceUpdater(ConstSceneDefinitionWrapper& scene, ISceneDefinitionUpdater& updater) noexcept;

        SceneDefinitionAssetReferenceUpdater& addDelegate(DelegateConfig config) noexcept;

        template <typename Def>
        SceneDefinitionAssetReferenceUpdater& addTypeDelegate(ElementType type, const std::unordered_set<IdType>& assetTypeIds, std::unique_ptr<IDelegate<Def>> delegate) noexcept
        {
            return addDelegate(DelegateConfig{
                .delegate = std::make_unique<AnyPackProtobufUpdater<Def>>(std::move(delegate)),
                .elementType = type,
                .typeId = protobuf::getTypeId<Def>(),
                .assetTypeIds = assetTypeIds,
            });
        }

        template <typename Def, typename... Assets>
        SceneDefinitionAssetReferenceUpdater& addTypeDelegate(ElementType type, std::unique_ptr<IDelegate<Def>> delegate) noexcept
        {
            const std::unordered_set<IdType> assetTypeIds{protobuf::getTypeId<Assets>()...};
            return addTypeDelegate<Def>(type, assetTypeIds, std::move(delegate));
        }

        template <typename Def>
        SceneDefinitionAssetReferenceUpdater& addTypeField(ElementType type, const std::unordered_set<IdType>& assetTypeIds, const std::string& fieldName) noexcept
        {
            return addDelegate(DelegateConfig{
                .delegate = std::make_unique<ReflectionFieldProtobufUpdater<Def>>(fieldName),
                .elementType = type,
                .typeId = protobuf::getTypeId<Def>(),
                .assetTypeIds = assetTypeIds,
            });
        }

        template <typename Def>
        SceneDefinitionAssetReferenceUpdater& addTypeField(ElementType type, const IdType& assetTypeId, const std::string& fieldName) noexcept
        {
            return addTypeField<Def>(type, std::unordered_set<IdType>{assetTypeId}, fieldName);
        }

        template <typename Def, typename... Assets>
        SceneDefinitionAssetReferenceUpdater& addTypeField(ElementType type, const std::string& fieldName) noexcept
        {
            const std::unordered_set<IdType> assetTypeIds{protobuf::getTypeId<Assets>()...};
            return addTypeField<Def>(type, assetTypeIds, fieldName);
        }

      private:
        ConstSceneDefinitionWrapper& _scene;
        ISceneDefinitionUpdater& _updater;

        std::vector<DelegateConfig> _delegates;

        using DelegateRefs = std::vector<std::reference_wrapper<IDelegate<>>>;
        using DelegateKey = std::pair<ElementType, IdType>;
        using DelegateRefsMap = std::unordered_map<DelegateKey, DelegateRefs>;
        using ForeachPredicate = std::function<bool(Any& any, IDelegate<>& delegate)>;
        DelegateRefsMap getDelegates(IdType assetType) const noexcept;

        bool foreachAssetRefElement(const ForeachPredicate& pred, IdType assetType) noexcept;
        bool foreachAssetRefSceneComponent(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept;
        bool foreachAssetRefEntityComponent(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept;
        bool foreachAssetRefCameraComponent(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept;
        bool foreachAssetRefAsset(const ForeachPredicate& pred, IdType typeId, const DelegateRefs& delegates) noexcept;

        bool updateEntitiesWithAssetRef(const std::string& path, IdType assetType) noexcept;
        bool updateAssetRefs(const std::string& oldPath, const std::string& newPath, IdType assetType) noexcept;

        // IEditorAssetListener
        void onAssetPathChanged(const std::filesystem::path& newPath, const std::filesystem::path& oldPath, const Any& asset) noexcept override;
        void onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept override;
        void onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept override;
    };
} // namespace darmok
