#pragma once

#include <darmok/scene_serialize.hpp>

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

    
    template <typename T = google::protobuf::Any>
    class IEditorObjectUpdater
    {
      public:
        virtual ~IEditorObjectUpdater() = default;
        virtual bool check(const T& obj, const std::string& value) const noexcept = 0;
        virtual bool update(T& obj, const std::string& oldValue, const std::string& newValue) noexcept = 0;
    };

    template <typename T>
    class ReflectionFieldProtobufUpdater final : public IEditorObjectUpdater<>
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

    template <typename T>
    class AnyPackProtobufUpdater final : public IEditorObjectUpdater<>
    {
      public:
        AnyPackProtobufUpdater(std::unique_ptr<IEditorObjectUpdater<T>> updater)
            : _updater{std::move(updater)}
        {
        }

        bool check(const google::protobuf::Any& any, const std::string& value) const noexcept override
        {
            if(auto message = getMessage(any))
            {
                return _updater->check(*message, value);
            }
            return false;
        }

        bool update(google::protobuf::Any& any, const std::string& oldValue, const std::string& newValue) noexcept override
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
        std::unique_ptr<IEditorObjectUpdater<T>> _updater;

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

    enum class EditorSceneElementType
    {
        SceneComponent,
        EntityComponent,
        CameraComponent,
        Asset
    };

    class EditorSceneComponentUpdater : public IEditorSceneComponentListener
    {
      public:
        using Delegate = std::function<void(const Any& def)>;

        EditorSceneComponentUpdater(IComponentLoadContext& loadContext) noexcept;

        EditorSceneComponentUpdater& addUpdateDelegate(IdType type, Delegate&& delegate);
        EditorSceneComponentUpdater& addRemoveDelegate(IdType type, Delegate&& delegate);

        template <typename T, typename Def = T::Definition>
        EditorSceneComponentUpdater& addDelegate()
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

        // IEditorSceneComponentListener
        void onSceneComponentUpdated(const Any& comp) noexcept override;
        void onSceneComponentRemoved(const Any& comp) noexcept override;
    };

    class EditorEntityComponentUpdater : public IEditorEntityComponentListener
    {
    public:
        using Delegate = std::function<void(EntityId entityId, const Any& def)>;

        EditorEntityComponentUpdater(IComponentLoadContext& loadContext) noexcept;

        EditorEntityComponentUpdater& addUpdateDelegate(IdType type, Delegate&& delegate);
        EditorEntityComponentUpdater& addRemoveDelegate(IdType type, Delegate&& delegate);

        template<typename T, typename Def = T::Definition>
        EditorEntityComponentUpdater& addDelegate()
        {
            static const auto typeId = protobuf::getTypeId<Def>();
            addUpdateDelegate(typeId, [this](EntityId entityId, const Any& any)
            {
                Def def;
                if (!any.UnpackTo(&def))
                {
                    return;
                }
                auto entity = _loadContext.getEntity(entityId);
                auto& comp = _loadContext.getScene().getOrAddComponent<T>(entity);
                auto result = SceneArchive::loadComponent(comp, def, _loadContext);
                DARMOK_LOG_TRY_PREFIX(result, "loading entity component");
            });
            addRemoveDelegate(typeId, [this](EntityId entityId, const Any& any)
            {
                auto entity = _loadContext.getEntity(entityId);
                (void)_loadContext.getScene().removeComponent<T>(entity);
            });

            return *this;
        }

      private:
        IComponentLoadContext& _loadContext;
        std::unordered_map<IdType, std::vector<Delegate>> _updateDelegates;
        std::unordered_map<IdType, std::vector<Delegate>> _removeDelegates;

        // IEditorEntityComponentListener
        void onEntityComponentUpdated(EntityId entityId, const Any& comp) noexcept override;
        void onEntityComponentRemoved(EntityId entityId, const Any& comp) noexcept override;
    };

    class EditorCameraComponentUpdater : public IEditorCameraComponentListener
    {
      public:
        using Delegate = std::function<void(EntityId entityId, const Any& def)>;

        EditorCameraComponentUpdater(IComponentLoadContext& loadContext) noexcept;

        EditorCameraComponentUpdater& addUpdateDelegate(IdType type, Delegate&& delegate);
        EditorCameraComponentUpdater& addRemoveDelegate(IdType type, Delegate&& delegate);

        template <typename T, typename Def = T::Definition>
        EditorCameraComponentUpdater& addDelegate()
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

        // IEditorCameraComponentListener
        void onCameraComponentUpdated(EntityId entityId, const Any& comp) noexcept override;
        void onCameraComponentRemoved(EntityId entityId, const Any& comp) noexcept override;
    };

    class EditorAssetUpdater : public IEditorAssetListener
    {
      public:
        using Delegate = std::function<void(const std::filesystem::path& path, const Any& def)>;

        EditorAssetUpdater(IComponentLoadContext& loadContex) noexcept;

        EditorAssetUpdater& addUpdateDelegate(IdType type, Delegate&& delegate);
        EditorAssetUpdater& addRemoveDelegate(IdType type, Delegate&& delegate);

        template <typename T, typename Def = T::Definition>
        EditorAssetUpdater& addDelegate()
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

        // IEditorAssetListener
        void onAssetUpdated(const std::filesystem::path& path, const Any& asset) noexcept override;
        void onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept override;
    };

    class EditorAssetReferenceUpdater : public IEditorAssetListener
    {
    public:
        using ElementType = EditorSceneElementType;

        template<typename T = google::protobuf::Any>
        using IDelegate = IEditorObjectUpdater<T>;

        struct DelegateConfig final
        {
            std::unique_ptr<IDelegate<>> delegate;
            ElementType elementType;
            IdType typeId;
            std::unordered_set<IdType> assetTypeIds;
        };

        EditorAssetReferenceUpdater(ConstSceneDefinitionWrapper& scene, IEditorSceneUpdater& updater) noexcept;

        EditorAssetReferenceUpdater& addDelegate(DelegateConfig config) noexcept;

        template <typename Def>
        EditorAssetReferenceUpdater& addDelegate(ElementType type, const std::unordered_set<IdType>& assetTypeIds, std::unique_ptr<IDelegate<Def>> delegate) noexcept
        {
            return addDelegate(DelegateConfig{
                .delegate = std::make_unique<AnyPackProtobufUpdater<Def>>(std::move(delegate)),
                .elementType = type,
                .typeId = protobuf::getTypeId<Def>(),
                .assetTypeIds = assetTypeIds,
            });
        }

        template <typename Def, typename... Assets>
        EditorAssetReferenceUpdater& addDelegate(ElementType type, std::unique_ptr<IDelegate<Def>> delegate) noexcept
        {
            const std::unordered_set<IdType> assetTypeIds{protobuf::getTypeId<Assets>()...};
            return addDelegate<Def>(type, assetTypeIds, std::move(delegate));
        }

        template <typename Def>
        EditorAssetReferenceUpdater& addFieldDelegate(ElementType type, const std::unordered_set<IdType>& assetTypeIds, const std::string& fieldName) noexcept
        {
            return addDelegate(DelegateConfig{
                .delegate = std::make_unique<ReflectionFieldProtobufUpdater<Def>>(fieldName),
                .elementType = type,
                .typeId = protobuf::getTypeId<Def>(),
                .assetTypeIds = assetTypeIds,
            });
        }

        template <typename Def>
        EditorAssetReferenceUpdater& addFieldDelegate(ElementType type, const IdType& assetTypeId, const std::string& fieldName) noexcept
        {
            return addFieldDelegate<Def>(type, std::unordered_set<IdType>{assetTypeId}, fieldName);
        }

        template <typename Def, typename... Assets>
        EditorAssetReferenceUpdater& addFieldDelegate(ElementType type, const std::string& fieldName) noexcept
        {
            const std::unordered_set<IdType> assetTypeIds{protobuf::getTypeId<Assets>()...};
            return addFieldDelegate<Def>(type, assetTypeIds, fieldName);
        }

    private:
        ConstSceneDefinitionWrapper& _scene;
        IEditorSceneUpdater& _updater;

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
}
