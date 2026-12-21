#pragma once

#include <darmok-editor/project.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/scene.hpp>
#include <darmok/scene_serialize.hpp>

#include <bx/bx.h>
#include <imgui.h>
#include <google/protobuf/any.pb.h>

namespace darmok::editor
{
    class ObjectEditorContainer;
    class EditorApp;

    class BX_NO_VTABLE IObjectEditor
    {
    public:
        using Message = google::protobuf::Message;
        using RenderResult = expected<bool, std::string>;
        using ParentId = SelectableObject;
        virtual ~IObjectEditor() = default;
        virtual expected<void, std::string> init(EditorApp& app, ObjectEditorContainer& container) noexcept { return {}; }
        virtual expected<void, std::string> shutdown() noexcept { return {}; }
        virtual std::string getTitle() const noexcept = 0;
        virtual std::string getObjectTypeUrl() const noexcept = 0;
        virtual bool canRender(const Message& msg) const noexcept = 0;
        virtual RenderResult render(Message& msg) noexcept { return false; }
        virtual void setParentId(const ParentId& id = nullEntityId) noexcept {};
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

        expected<void, std::string> reloadAsset(const std::filesystem::path& path) noexcept;
        expected<void, std::string> removeAsset(const std::filesystem::path& path) noexcept;
        RenderResult renderChild(google::protobuf::Message& msg, bool withTitle = false) noexcept;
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
		virtual RenderResult beforeRender(T& obj) noexcept { return false; }
        virtual RenderResult afterRender(T& obj, bool changed) noexcept { return changed; }

    private:
        RenderResult doRender(T& obj) noexcept
        {
            auto changed = false;
            auto result = beforeRender(obj);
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
            return afterRender(obj, changed);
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

        RenderResult render(Message& msg) noexcept override
        {
            if (!protobuf::isAny(msg))
            {
                return doRender(static_cast<T&>(msg));
            }

            T obj;
            auto& any = static_cast<Any&>(msg);
            if (!any.UnpackTo(&obj))
            {
                return unexpected<std::string>{"failed to unpack any"};
            }

            auto result = doRender(obj);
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
    private:

        RenderResult afterRender(Definition& def, bool changed) noexcept override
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
            return ObjectEditor<Definition>::afterRender(def, changed);
        }
    };

    template<typename T, typename Def = T::Definition>
    class BX_NO_VTABLE EntityComponentObjectEditor : public ObjectEditor<Def>
    {
    public:
        using Definition = Def;
        using RenderResult = ObjectEditor<Definition>::RenderResult;
        using Message = ObjectEditor<Definition>::Message;
        using ParentId = ObjectEditor<Definition>::ParentId;

        void setParentId(const ParentId& id) noexcept override
        {
            _entityId.reset();
            if (auto entityId = std::get_if<EntityId>(&id))
            {
                _entityId = *entityId;
            }
        }

    private:
        std::optional<EntityId> _entityId;

        RenderResult afterRender(Definition& def, bool changed) noexcept override
        {
            if (!_entityId)
            {
                return unexpected{ "missing entity" };
            }
            auto entityId = *_entityId;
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
            return ObjectEditor<Definition>::afterRender(def, changed);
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
        using ParentId = ObjectEditor<Definition>::ParentId;

        void setParentId(const ParentId& id) noexcept override
        {
            _entityId.reset();
            if(auto entityId = std::get_if<EntityId>(&id))
            {
                _entityId = *entityId;
            }
        }

    private:
        std::optional<EntityId> _entityId;

        RenderResult afterRender(Definition& def, bool changed) noexcept override
        {
            if (!_entityId)
            {
                return unexpected{ "missing entity" };
            }
            auto entityId = *_entityId;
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

            return ObjectEditor<Definition>::afterRender(def, changed);
        }
    };

    template<typename T>
        requires std::is_base_of_v<google::protobuf::Message, T>
    class BX_NO_VTABLE AssetObjectEditor : public ObjectEditor<T>
    {
    public:
        using RenderResult = ObjectEditor<T>::RenderResult;
        using Message = ObjectEditor<T>::Message;
        using ParentId = ObjectEditor<T>::ParentId;

        void setParentId(const ParentId& id) noexcept override
        {
            _path.reset();
            if(auto path = std::get_if<std::filesystem::path>(&id))
            {
                _path = *path;
            }
        }

    protected:
        virtual expected<void, std::string> afterAssetRemoved(const std::filesystem::path& path) noexcept
        {
            return {};
        }

    private:
        std::optional<std::filesystem::path> _path;

        RenderResult afterRender(T& def, bool changed) noexcept override
        {
            if (!_path)
            {
                return unexpected{ "missing path" };
            }
            auto& path = *_path;
            if (ImGui::Button("Remove Asset"))
            {
                auto& proj = BaseObjectEditor::getProject();
                if(!proj.removeAsset(path))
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
                auto result = BaseObjectEditor::reloadAsset(path);
                if (!result)
                {
                    return unexpected{ std::move(result).error() };
                }
            }
            return ObjectEditor<T>::afterRender(def, changed);
        }
    };

    class ObjectEditorContainer final
    {
    public:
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

        RenderResult render(google::protobuf::Message& obj, const ParentId& parentId = nullEntityId, bool withTitle = false) const noexcept;
        expected<void, std::string> add(std::unique_ptr<IObjectEditor> editor) noexcept;
        expected<void, std::string> init(EditorApp& app) noexcept;
        expected<void, std::string> shutdown() noexcept;

    private:
        OptionalRef<EditorApp> _app;
        std::unordered_map<std::string, std::vector<std::unique_ptr<IObjectEditor>>> _editors;
    };
}
