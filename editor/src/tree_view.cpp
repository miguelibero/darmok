#include <darmok-editor/tree_view.hpp>

#include <darmok-editor/utils.hpp>
#include <darmok/transform.hpp>
#include <darmok/scene_serialize.hpp>

#include <imgui.h>

namespace darmok::editor
{
    EditorTreeView::EditorTreeView(IEditorTreeViewDelegate& delegate, const ConstSceneDefinitionWrapper& sceneDef) noexcept
        : _delegate{ delegate }
        , _sceneDef{ sceneDef }
        , _revealEntity{ nullEntityId }
    {
    }

    const char* EditorTreeView::getWindowName() noexcept
    {
        return "Scene Tree";
    }

    void EditorTreeView::reveal(EntityId entityId) noexcept
    {
        _revealEntity = entityId;
    }

    expected<bool, std::string> EditorTreeView::render() noexcept
    {
        expected<bool, std::string> result = false;
        auto& sceneDef = _sceneDef;
        if (ImGui::Begin(getWindowName()))
        {
            ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen;
            if (_delegate.isSceneSelected())
            {
                flags |= ImGuiTreeNodeFlags_Selected;
            }
            std::string sceneName = sceneDef.getName();
            if (sceneName.empty())
            {
                sceneName = "Scene";
            }
            if (_revealEntity != nullEntityId)
            {
                ImGui::SetNextItemOpen(true);
            }
            auto sceneExpanded = ImGui::TreeNodeEx(sceneName.c_str(), flags);
            if (auto popup = ImguiUtils::beginPopupContextItem())
            {
                if (ImGui::MenuItem("Add Child"))
                {
                    result = _delegate.addEntity(nullEntityId);
                }
            }
            if (sceneExpanded)
            {
                if (result)
                {
                    result = renderEntityDragDropTarget(nullEntityId);
                }
                if (result)
                {
                    if (ImGui::IsItemClicked())
                    {
                        _delegate.onTreeEntitySelected(nullEntityId);
                    }
                    for (auto entityId : sceneDef.getRootEntities())
                    {
                        result = renderBranch(entityId);
                        if (!result)
                        {
                            break;
                        }
                    }
                }

                ImGui::TreePop();
            }
            if (result && ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Delete))
            {
                auto entity = _delegate.getSelectedEntity();
                result = _delegate.destroyEntity(entity);
                if (result && *result)
                {
                    _delegate.onTreeEntitySelected(nullEntityId);
                }
            }
            _revealEntity = nullEntityId;
        }
        ImGui::End();
        return result;
    }

    expected<bool, std::string> EditorTreeView::renderBranch(EntityId entityId) noexcept
    {
        auto& scene = _sceneDef;
        std::string name;
        if (auto trans = scene.getComponent<Transform::Definition>(entityId))
        {
            name = trans->name();
        }
        if (name.empty())
        {
            name = "Entity";
        }

        name += "##" + std::to_string(entityId);

        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen;
        auto children = scene.getChildren(entityId);
        if (children.empty())
        {
            flags |= ImGuiTreeNodeFlags_Leaf;
        }
        if (_delegate.getSelectedEntity() == entityId)
        {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        auto revealed = _revealEntity == entityId;
        if (!revealed && _revealEntity != nullEntityId)
        {
            auto isAncestor = scene.forEachParent(_revealEntity, [entityId](EntityId parentId, const auto&)
            {
                return parentId == entityId;
            });
            if (isAncestor)
            {
                ImGui::SetNextItemOpen(true);
            }
        }

        auto treeExpanded = ImGui::TreeNodeEx(name.c_str(), flags);
        expected<bool, std::string> result = false;
        if (revealed)
        {
            ImGui::SetScrollHereY();
        }

        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
        {
            ImGui::TextUnformatted(name.c_str());
            ImGui::SetDragDropPayload(entityDragType, &entityId, sizeof(Entity));
            ImGui::EndDragDropSource();
        }
        else
        {
            result = renderEntityDragDropTarget(entityId);
        }
        if (treeExpanded)
        {
            if (ImGui::IsItemClicked())
            {
                _delegate.onTreeEntitySelected(entityId);
            }
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
            {
                _delegate.onTreeEntityFocused(entityId);
            }
            for (auto& child : children)
            {
                result = renderBranch(child);
                if (!result)
                {
                    break;
                }
            }
            ImGui::TreePop();
        }

        if (auto popup = ImguiUtils::beginPopupContextItem())
        {
            if (ImGui::MenuItem("Delete Entity", "Del"))
            {
                result = _delegate.destroyEntity(entityId);
                if (result && entityId == _delegate.getSelectedEntity())
                {
                    _delegate.onTreeEntitySelected(nullEntityId);
                }
            }

            if (ImGui::MenuItem("Add Child"))
            {
                result = _delegate.addEntity(entityId);
            }

            if (result)
            {
                auto menuResult = _delegate.renderEntityContextMenu(entityId);
                if (!menuResult)
                {
                    result = unexpected{ std::move(menuResult).error() };
                }
            }
        }

        return result;
    }

    expected<bool, std::string> EditorTreeView::renderEntityDragDropTarget(EntityId entityId) noexcept
    {
        expected<bool, std::string> result = false;
        if (!ImGui::BeginDragDropTarget())
        {
            return result;
        }
        const ImGuiPayload* payload = ImGui::GetDragDropPayload();
        if (payload)
        {
            IM_ASSERT(payload->DataSize == sizeof(EntityId));
            auto droppedEntity = *static_cast<EntityId*>(payload->Data);
            if (!_sceneDef.isDescendant(entityId, droppedEntity))
            {
                if (ImGui::AcceptDragDropPayload(entityDragType))
                {
                    result = _delegate.reparentEntity(droppedEntity, entityId);
                }
            }
        }
        ImGui::EndDragDropTarget();
        return result;
    }
}
