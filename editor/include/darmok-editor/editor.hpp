#pragma once

#include <darmok-editor/project.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_serialize.hpp>

#include <vector>

#include <bx/bx.h>
#include <imgui.h>
#include <google/protobuf/any.pb.h>

namespace darmok::editor
{
    class ObjectEditorContainer;
    class EditorApp;

    struct ObjectEditorRenderOptions final
    {
        SelectableObject parentId = nullEntityId;
        bool withTitle = false;
    };

    class BX_NO_VTABLE IObjectEditor
    {
    public:
        using Message = google::protobuf::Message;
        using RenderResult = expected<bool, std::string>;

        using RenderOptions = ObjectEditorRenderOptions;

        virtual ~IObjectEditor() = default;
        virtual expected<void, std::string> init(EditorApp& app, ObjectEditorContainer& container) noexcept { return {}; }
        virtual expected<void, std::string> shutdown() noexcept { return {}; }
        virtual std::string getTitle() const noexcept = 0;
        virtual std::string getObjectTypeUrl() const noexcept = 0;
        virtual bool canRender(const Message& msg) const noexcept = 0;
        virtual RenderResult render(Message& msg, const RenderOptions& options = {}) noexcept { return false; }
    };

    class BaseObjectEditor : public IObjectEditor
    {
    public:
        using Any = google::protobuf::Any;

        expected<void, std::string> init(EditorApp& app, ObjectEditorContainer& container) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
    private:
        OptionalRef<EditorApp> _app;
        OptionalRef<ObjectEditorContainer> _container;

    protected:
        EditorProject& getProject() noexcept;
        const EditorProject& getProject() const noexcept;
		EditorApp& getApp() noexcept;
        const EditorApp& getApp() const noexcept;
        Scene& getScene() noexcept;
        const Scene& getScene() const noexcept;
        const ConstSceneDefinitionWrapper& getSceneDefinition() const noexcept;
		IComponentLoadContext& getComponentLoadContext() noexcept;

        RenderResult renderChild(google::protobuf::Message& msg, const RenderOptions& options = {}) noexcept;
        EntityId getEntityId(const Any& anyComp) const noexcept;
        Entity getEntity(EntityId entityId) const noexcept;
        std::optional<std::filesystem::path> getAssetPath(const Any& anyAsset) const noexcept;
    };

    template<typename T>
    class ObjectEditor : public BaseObjectEditor
    {
    public:
        using Object = T;
		using Any = BaseObjectEditor::Any;
    protected:
        virtual RenderResult renderType(T& obj) noexcept { return false; };
		virtual RenderResult beforeRender(T& obj, const RenderOptions& options) noexcept { return false; }
        virtual RenderResult afterRender(T& obj, const RenderOptions& options, bool changed) noexcept { return changed; }

    private:
        RenderResult doRender(T& obj, const RenderOptions& options) noexcept
        {
            auto changed = false;
            auto result = beforeRender(obj, options);
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            changed |= *result;
            result = renderType(obj);
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            changed |= *result;
            return afterRender(obj, options, changed);
        };
    public:

        std::string getTitle() const noexcept override
        {
            return std::string{ T::descriptor()->name() };
        }

        std::string getObjectTypeUrl() const noexcept override
        {
            return protobuf::getTypeUrl<T>();
        }

        bool canRender(const Message& msg) const noexcept override
        {
            return protobuf::getTypeUrl(msg) == getObjectTypeUrl();
        }

        RenderResult render(Message& msg, const RenderOptions& options) noexcept override
        {
            if (!protobuf::isAny(msg))
            {
                return doRender(static_cast<T&>(msg), options);
            }

            T obj;
            auto& any = static_cast<Any&>(msg);
            if (!any.UnpackTo(&obj))
            {
                return unexpected<std::string>{"failed to unpack any"};
            }

            auto result = doRender(obj, options);
            if (!result)
            {
                return unexpected{std::move(result).error()};
            }
            auto changed = *result;
            if(changed)
            {
                if(!any.PackFrom(obj))
                {
                    return unexpected<std::string>{"failed to pack any"};
                }
            }
            return changed;
        }
    };

    template<typename T, typename Def = T::Definition>
        requires std::is_base_of_v<ISceneComponent, T>
    class BX_NO_VTABLE SceneComponentObjectEditor : public ObjectEditor<Def>
    {
    public:
        using Definition = Def;
        using RenderResult = ObjectEditor<Definition>::RenderResult;
        using Message = ObjectEditor<Definition>::Message;
        using RenderOptions = ObjectEditor<Definition>::RenderOptions;
    private:

        RenderResult afterRender(Definition& def, const RenderOptions& options, bool changed) noexcept override
        {
            auto& proj = BaseObjectEditor::getProject();
            if (ImGui::Button("Remove Component"))
            {
                auto removeResult = proj.removeSceneComponent(protobuf::getTypeId(def));
                if (!removeResult)
                {
                    return unexpected{ std::move(removeResult).error() };
                }
                changed = true;
            }
            else if (changed)
            {
                auto updateResult = proj.updateSceneComponent(def);
                if (!updateResult)
                {
					return unexpected{ std::move(updateResult).error() };
                }
            }
            return ObjectEditor<Definition>::afterRender(def, options, changed);
        }
    };

    template<typename T, typename Def = T::Definition>
    class BX_NO_VTABLE EntityComponentObjectEditor : public ObjectEditor<Def>
    {
    public:
        using Definition = Def;
        using RenderResult = ObjectEditor<Definition>::RenderResult;
        using Message = ObjectEditor<Definition>::Message;
        using RenderOptions = ObjectEditor<Definition>::RenderOptions;

    private:
        RenderResult afterRender(Definition& def, const RenderOptions& options, bool changed) noexcept override
        {
            auto entityIdPtr = std::get_if<EntityId>(&options.parentId);
            if(!entityIdPtr)
            {
                return unexpected{ "missing entity id" };
            }
            auto entityId = *entityIdPtr;
            auto& proj = BaseObjectEditor::getProject();
            if (ImGui::Button("Remove Component"))
            {
                auto removeResult = proj.removeEntityComponent(entityId, protobuf::getTypeId(def));
                if (!removeResult)
                {
                    return unexpected{ std::move(removeResult).error() };
                }
                changed = true;
            }
            else if (changed)
            {
                auto updateResult = proj.updateEntityComponent(entityId, def);
                if (!updateResult)
                {
                    return unexpected{ std::move(updateResult).error() };
                }
            }
            return ObjectEditor<Definition>::afterRender(def, options, changed);
        }
    };

    template<typename T, typename Def = T::Definition>
        requires std::is_base_of_v<ICameraComponent, T>
    class BX_NO_VTABLE CameraComponentObjectEditor : public ObjectEditor<Def>
    {
    public:
        using Definition = Def;
        using RenderResult = ObjectEditor<Definition>::RenderResult;
        using Message = ObjectEditor<Definition>::Message;
        using RenderOptions = ObjectEditor<Definition>::RenderOptions;

    private:
        RenderResult afterRender(Definition& def, const RenderOptions& options, bool changed) noexcept override
        {
            auto entityIdPtr = std::get_if<EntityId>(&options.parentId);
            if(!entityIdPtr)
            {
                return unexpected{"missing entity id"};
            }
            auto entityId = *entityIdPtr;
            auto& proj = BaseObjectEditor::getProject();
            if (ImGui::Button("Remove Component"))
            {
                auto removeResult = proj.removeCameraComponent(entityId, protobuf::getTypeId(def));
                if (!removeResult)
                {
                    return unexpected{ std::move(removeResult).error() };
                }
                changed = true;
            }
            else if (changed)
            {
                auto updateResult = proj.updateCameraComponent(entityId, def);
                if (!updateResult)
                {
                    return unexpected{ std::move(updateResult).error() };
                }
            }

            return ObjectEditor<Definition>::afterRender(def, options, changed);
        }
    };

    template <typename T, typename Def = T::Definition>
    class BX_NO_VTABLE AssetObjectEditor : public ObjectEditor<Def>
    {
    public:
        using Definition = Def;
        using RenderResult = ObjectEditor<Definition>::RenderResult;
        using Message = ObjectEditor<Definition>::Message;
        using RenderOptions = ObjectEditor<Definition>::RenderOptions;

    protected:
        virtual expected<void, std::string> afterAssetRemoved(const std::filesystem::path& path) noexcept
        {
            return {};
        }

    private:
        RenderResult afterRender(Definition& def, const RenderOptions& options, bool changed) noexcept override
        {
            auto pathPtr = std::get_if<std::filesystem::path>(&options.parentId);
            if(!pathPtr)
            {
                return unexpected{"missing path"};
            }
            auto path = *pathPtr;
            auto& proj = BaseObjectEditor::getProject();

            if (ImGui::Button("Remove Asset"))
            {
                auto result = proj.removeAsset(path);
                if(!result)
                {
                    return unexpected{"failed to remove scene definition asset: " + result.error() };
                }
                result = afterAssetRemoved(path);
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
                changed = true;
            }
            else if (changed)
            {
                auto result = proj.updateAsset(path, def);
                if (!result)
                {
                    return unexpected{ std::move(result).error() };
                }
            }
            return ObjectEditor<Definition>::afterRender(def, options, changed);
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

        bool updatePathRefsForAsset(const std::string& newPath, const std::string& oldPath, IdType assetType) noexcept;

        using DelegateRefs = std::vector<std::reference_wrapper<IDelegate<>>>;

        bool updateSceneComponentPathRefs(const std::string& newPath, const std::string& oldPath, IdType typeId, const DelegateRefs& delegates) noexcept;
        bool updateEntityComponentPathRefs(const std::string& newPath, const std::string& oldPath, IdType typeId, const DelegateRefs& delegates) noexcept;
        bool updateCameraComponentPathRefs(const std::string& newPath, const std::string& oldPath, IdType typeId, const DelegateRefs& delegates) noexcept;
        bool updateAssetPathRefs(const std::string& newPath, const std::string& oldPath, IdType typeId, const DelegateRefs& delegates) noexcept;

        // IEditorAssetListener
        void onAssetPathChanged(const std::filesystem::path& path, const std::filesystem::path& oldPath, const Any& asset) noexcept override;
        void onAssetRemoved(const std::filesystem::path& path, const Any& asset) noexcept override;
    };

    class ObjectEditorContainer final
    {
    public:
        using RenderOptions = IObjectEditor::RenderOptions;

        template<typename T, typename... A>
        expected<std::reference_wrapper<T>, std::string> add(A&&... args) noexcept
        {
            auto ptr = std::make_unique<T>(std::forward<A>(args)...);
            auto& ref = *ptr;
            auto result = add(std::move(ptr));
            if (!result)
            {
                return unexpected{ std::move(result).error() };
            }
            return std::ref(ref);
        }

        using RenderResult = expected<bool, std::string>;
        using ParentId = SelectableObject;

        RenderResult render(google::protobuf::Message& obj, const RenderOptions& options = {}) const noexcept;
        expected<void, std::string> add(std::unique_ptr<IObjectEditor> editor) noexcept;
        expected<void, std::string> init(EditorApp& app) noexcept;
        expected<void, std::string> shutdown() noexcept;

    private:
        OptionalRef<EditorApp> _app;
        std::unordered_map<std::string, std::vector<std::unique_ptr<IObjectEditor>>> _editors;
    };
}
