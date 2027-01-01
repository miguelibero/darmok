#pragma once

#include <darmok-editor/project.hpp>
#include <darmok-editor/utils.hpp>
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

    struct ObjectEditorRenderOptions final
    {
        SelectableObject parentId = nullEntityId;
        bool withTitle = false;
        bool standalone = false;
    };

    class BX_NO_VTABLE IObjectEditorDelegate : public IScenePreviewDelegate
    {
    public:
        using Message = google::protobuf::Message;
        using RenderOptions = ObjectEditorRenderOptions;
        using RenderResult = expected<bool, std::string>;

        virtual ~IObjectEditorDelegate() = default;
        virtual Scene& getScene() noexcept = 0;
        virtual OptionalRef<Camera> getEditorCamera() noexcept = 0;
        virtual Camera::Definition& getEditorCameraDefinition() noexcept = 0;
        virtual expected<void, std::string> updateEditorCameraComponent(const google::protobuf::Any& def) noexcept = 0;
        virtual const Scene& getScene() const noexcept = 0;
        virtual SceneDefinitionWrapper& getSceneDefinition() noexcept = 0;
        virtual const ConstSceneDefinitionWrapper& getSceneDefinition() const noexcept = 0;
        virtual expected<void, std::string> updateSceneDefinition(const Scene::Definition& def, bool reload) noexcept = 0;
        virtual IAssetContext& getAssets() noexcept = 0;
        virtual std::optional<std::string> getAssetDragType(uint32_t assetType) const noexcept = 0;
        virtual bool drawFileInput(const std::string& label, std::filesystem::path& path, FileDialogOptions options) noexcept = 0;
        virtual std::filesystem::path getScriptRootPath() const noexcept = 0;
        virtual std::filesystem::path getProjectPath() const noexcept = 0;
        virtual void openScriptView(EntityId entityId) noexcept = 0;
        virtual EntityId getSelectedEntity() const noexcept = 0;
        virtual void showError(const std::string& error) noexcept = 0;
        virtual RenderResult renderObjectEditor(Message& msg, const RenderOptions& options = {}) noexcept = 0;

        template<typename T>
        std::optional<std::string> getAssetDragType() const noexcept
        {
            return getAssetDragType(protobuf::getTypeId<T>());
        }
    };

    class BX_NO_VTABLE IObjectEditor
    {
    public:
        using Message = google::protobuf::Message;
        using RenderResult = expected<bool, std::string>;

        using RenderOptions = ObjectEditorRenderOptions;

        virtual ~IObjectEditor() = default;
        virtual expected<void, std::string> init(IObjectEditorDelegate& delegate) noexcept { return {}; }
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

        expected<void, std::string> init(IObjectEditorDelegate& delegate) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        bool canRender(const Message& msg) const noexcept override;
    private:
        OptionalRef<IObjectEditorDelegate> _delegate;

    protected:
        IObjectEditorDelegate& getDelegate() noexcept;
        const IObjectEditorDelegate& getDelegate() const noexcept;
        Scene& getScene() noexcept;
        const Scene& getScene() const noexcept;
        const ConstSceneDefinitionWrapper& getSceneDefinition() const noexcept;
        SceneDefinitionWrapper& getSceneDefinition() noexcept;

        RenderResult renderChildEditor(google::protobuf::Message& msg, const RenderOptions& options = {}) noexcept;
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
            return BaseObjectEditor::canRender(msg) && protobuf::getTypeUrl(msg) == getObjectTypeUrl();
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
            auto& sceneDef = BaseObjectEditor::getSceneDefinition();
            if(ImGui::Button("Remove Component"))
            {
                if(!sceneDef.removeSceneComponent(protobuf::getTypeId(def)))
                {
                    return unexpected{"failed to remove scene definition component"};
                }
                changed = true;
            }
            else if(changed)
            {
                if(!sceneDef.setSceneComponent(def))
                {
                    return unexpected{"failed to update scene definition component"};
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
            if(options.standalone)
            {
                return ObjectEditor<Definition>::afterRender(def, options, changed);
            }
            auto entityIdPtr = std::get_if<EntityId>(&options.parentId);
            if(!entityIdPtr)
            {
                return unexpected{ "missing entity id" };
            }
            auto entityId = *entityIdPtr;
            auto& sceneDef = BaseObjectEditor::getSceneDefinition();
            if (ImGui::Button("Remove Component"))
            {
                if(!sceneDef.removeEntityComponent(entityId, protobuf::getTypeId(def)))
                {
                    return unexpected{"failed to remove scene definition entity component"};
                }
                changed = true;
            }
            else if (changed)
            {
                if(!sceneDef.setEntityComponent(entityId, def))
                {
                    return unexpected{"failed to update scene definition entity component"};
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
            if(options.standalone)
            {
                return ObjectEditor<Definition>::afterRender(def, options, changed);
            }
            auto entityIdPtr = std::get_if<EntityId>(&options.parentId);
            if(!entityIdPtr)
            {
                return unexpected{"missing entity id"};
            }
            auto entityId = *entityIdPtr;
            auto& sceneDef = BaseObjectEditor::getSceneDefinition();
            if (ImGui::Button("Remove Component"))
            {
                if(!sceneDef.removeCameraComponent(entityId, protobuf::getTypeId(def)))
                {
                    return unexpected{"failed to remove camera component"};
                }
                changed = true;
            }
            else if (changed)
            {
                if(!sceneDef.setCameraComponent(entityId, def))
                {
                    return unexpected{"failed to update camera component"};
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
            auto& sceneDef = BaseObjectEditor::getSceneDefinition();

            if (ImGui::Button("Remove Asset"))
            {
                if(!sceneDef.removeAsset(path))
                {
                    return unexpected{"failed to remove scene definition asset" };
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
                if(!sceneDef.setAsset(path, def))
                {
                    return unexpected{"failed to update scene definition asset"};
                }
            }
            return ObjectEditor<Definition>::afterRender(def, options, changed);
        }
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
        expected<void, std::string> init(IObjectEditorDelegate& delegate) noexcept;
        expected<void, std::string> shutdown() noexcept;

    private:
        OptionalRef<IObjectEditorDelegate> _delegate;
        std::unordered_map<std::string, std::vector<std::unique_ptr<IObjectEditor>>> _editors;
    };
}
