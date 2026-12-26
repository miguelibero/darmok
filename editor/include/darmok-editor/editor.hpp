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
                auto removeResult = proj.template removeSceneComponent<T, Def>();
                if (!removeResult)
                {
                    return unexpected{ std::move(removeResult).error() };
                }
                changed = true;
            }
            else if (changed)
            {
                auto updateResult = proj.template updateSceneComponent<T, Def>(def);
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
                auto removeResult = proj.template removeEntityComponent<T, Def>(entityId);
                if (!removeResult)
                {
                    return unexpected{ std::move(removeResult).error() };
                }
                changed = true;
            }
            else if (changed)
            {
                auto updateResult = proj.template updateEntityComponent<T, Def>(entityId, def);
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
                auto removeResult = proj.template removeCameraComponent<T, Def>(entityId);
                if (!removeResult)
                {
                    return unexpected{ std::move(removeResult).error() };
                }
                changed = true;
            }
            else if (changed)
            {
                auto updateResult = proj.template updateCameraComponent<T, Def>(entityId, def);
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
                if(!proj.template removeAsset<T, Def>(path))
                {
                    return unexpected{ "failed to remove scene definition asset" };
                }
                auto result = afterAssetRemoved(path);
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
                changed = true;
            }
            else if (changed)
            {
                auto result = proj.template updateAsset<T, Def>(path, def);
                if (!result)
                {
                    return unexpected{ std::move(result).error() };
                }
            }
            return ObjectEditor<Definition>::afterRender(def, options, changed);
        }
    };

    class EditorAssetReferenceUpdater : public IEditorAssetListener
    {
    public:
        using Any = google::protobuf::Any;

        template<typename T>
        using TypeDelegate = std::function<bool(T& msg, const std::string& oldPath, const std::string& newPath)>;
        using Delegate = TypeDelegate<Any>;

        enum class MessageType
        {
            SceneComponent,
            EntityComponent,
            CameraComponent,
            Asset
        };

        EditorAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept;

        void addDelegate(MessageType type, IdType typeId, IdType assetTypeId, Delegate&& delegate) noexcept;

        template <typename Def>
        void addDelegate(MessageType type, const IdType& assetTypeId, TypeDelegate<Def>&& delegate)
        {
            auto typeId = protobuf::getTypeId<Def>();
            addDelegate(type, typeId, assetTypeId,
                        [delegate = std::move(delegate)](Any& any, const std::string& oldPath, const std::string& newPath)
            {
                Def message;
                if(!any.UnpackTo(&message))
                {
                    return false;
                }
                auto changed = delegate(message, oldPath, newPath);
                return changed && any.PackFrom(message);
            });
        }

        template <typename Def>
        void addDelegate(MessageType type, const std::vector<IdType>& assetTypeIds, TypeDelegate<Def>&& delegate)
        {
            for (auto& assetTypeId : assetTypeIds)
            {
                addDelegate(type, assetTypeId, TypeDelegate<Def>{delegate});
            }
        }

        template <typename Def, typename... Assets>
        void addDelegate(MessageType type, TypeDelegate<Def>&& delegate)
        {
            const std::vector<IdType> assetTypeIds{protobuf::getTypeId<Assets>()...};
            addDelegate(type, assetTypeIds, std::move(delegate));
        }

        template <typename T>
        static bool fieldDelegate(const std::string& fieldName, Any& any, const std::string& oldPath, const std::string& newPath)
        {
            const auto* descriptor = T::GetDescriptor();

            const auto* field = descriptor->FindFieldByName(fieldName);
            if(!field)
            {
                return false;
            }

            T message;
            if(!any.UnpackTo(&message))
            {
                return false;
            }

            const auto* reflection = T::GetReflection();
            if(reflection->GetString(message, field) != oldPath)
            {
                return false;
            }

            reflection->SetString(&message, field, newPath);
            return any.PackFrom(message);
        }

        template <typename Def>
        void addFieldDelegate(MessageType type, const IdType& assetTypeId, const std::string& fieldName)
        {
            auto typeId = protobuf::getTypeId<Def>();
            addDelegate(type, typeId, assetTypeId,
                        [fieldName](Any& any, const std::string& oldPath, const std::string& newValue)
            {
                return fieldDelegate<Def>(fieldName, any, oldPath, newValue);
            });
        }

        template <typename Def>
        void addFieldDelegate(MessageType type, const std::vector<IdType>& assetTypeIds, const std::string& fieldName)
        {
            for(auto& assetTypeId : assetTypeIds)
            {
                addFieldDelegate<Def>(type, assetTypeId, fieldName);
            }
        }

        template <typename Def, typename... Assets>
        void addFieldDelegate(MessageType type, const std::string& fieldName)
        {
            const std::vector<IdType> assetTypeIds{protobuf::getTypeId<Assets>()...};
            addFieldDelegate<Def>(type, assetTypeIds, fieldName);
        }

    private:
        SceneDefinitionWrapper& _scene;

        using MessageKey = std::pair<MessageType, IdType>;
        using DelegateContainer = std::unordered_map<MessageKey, std::vector<Delegate>>;
        std::unordered_map<IdType, DelegateContainer> _delegates;

        bool updatePathRefs(IdType assetType, const std::string& oldValue, const std::string& newValue) noexcept;
        bool updateSceneComponentPathRefs(IdType typeId, const std::string& oldValue, const std::string& newValue, const std::vector<Delegate>& delegates) noexcept;
        bool updateEntityComponentPathRefs(IdType typeId, const std::string& oldValue, const std::string& newValue, const std::vector<Delegate>& delegates) noexcept;
        bool updateCameraComponentPathRefs(IdType typeId, const std::string& oldValue, const std::string& newValue, const std::vector<Delegate>& delegates) noexcept;
        bool updateAssetPathRefs(IdType typeId, const std::string& oldValue, const std::string& newValue, const std::vector<Delegate>& delegates) noexcept;

        // IEditorAssetListener
        void onAssetUpdated(const Message& asset, const std::filesystem::path& path) noexcept override;
        void onAssetDeleted(const Descriptor& desc, const std::filesystem::path& path) noexcept override;
        void onAssetPathChanged(const Message& asset, const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept override;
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
