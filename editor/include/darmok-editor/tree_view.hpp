#pragma once

#include <darmok/expected.hpp>
#include <darmok/scene_fwd.hpp>

#include <bx/bx.h>

#include <string>

namespace darmok
{
    class ConstSceneDefinitionWrapper;
}

namespace darmok::editor
{
    class BX_NO_VTABLE IEditorTreeViewDelegate
    {
    public:
        virtual ~IEditorTreeViewDelegate() = default;
        virtual bool isSceneSelected() const noexcept = 0;
        virtual EntityId getSelectedEntity() const noexcept = 0;
        virtual void onTreeEntitySelected(EntityId entityId) noexcept = 0;
        virtual void onTreeEntityFocused(EntityId entityId) noexcept = 0;
        virtual expected<EntityId, std::string> addEntity(EntityId parentEntity) noexcept = 0;
        virtual bool destroyEntity(EntityId entityId) noexcept = 0;
        virtual expected<void, std::string> renderEntityContextMenu(EntityId entityId) noexcept = 0;
        virtual expected<EntityId, std::string> reparentEntity(EntityId childEntity, EntityId parentEntity) noexcept = 0;
    };

    class EditorTreeView final
    {
    public:
        static constexpr const char* entityDragType = "Entity";

        EditorTreeView(IEditorTreeViewDelegate& delegate, const ConstSceneDefinitionWrapper& sceneDef) noexcept;

        static const char* getWindowName() noexcept;

        expected<bool, std::string> render() noexcept;
        void reveal(EntityId entityId) noexcept;

    private:
        IEditorTreeViewDelegate& _delegate;
        const ConstSceneDefinitionWrapper& _sceneDef;
        EntityId _revealEntity;

        expected<bool, std::string> renderBranch(EntityId entityId) noexcept;
        expected<bool, std::string> renderEntityDragDropTarget(EntityId entityId) noexcept;
    };
}
