#include <darmok-editor/tree_view.hpp>
#include <darmok-editor/app.hpp>

#include <darmok/transform.hpp>

#include <imgui.h>

namespace darmok::editor
{
    EditorTreeView::EditorTreeView(EditorApp& app) noexcept
        : _app{ app }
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
        auto& proj = _app.getProject();
        auto& inspector = _app.getInspectorView();
        auto& sceneDef = proj.getSceneDefinition();
        if (ImGui::Begin(getWindowName()))
        {
            ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen;
            if (inspector.isSceneSelected())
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
            if (ImGui::TreeNodeEx(sceneName.c_str(), flags))
            {
                result = renderEntityDragDropTarget(nullEntityId);
                if (result)
                {
                    if (ImGui::IsItemClicked())
                    {
                        _app.onObjectSelected(nullEntityId);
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
                auto entity = inspector.getSelectedEntity();
                result = proj.destroyEntity(entity);
                if (result && *result)
                {
                    _app.onObjectSelected(nullEntityId);
                }
            }
            _revealEntity = nullEntityId;
        }
        ImGui::End();
        return result;
    }

    expected<bool, std::string> EditorTreeView::renderBranch(EntityId entityId) noexcept
    {
        auto& proj = _app.getProject();
        auto& scene = proj.getSceneDefinition();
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
        if (_app.getSelectedEntity() == entityId)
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
            ImGui::SetDragDropPayload(EditorApp::entityDragType, &entityId, sizeof(Entity));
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
                _app.onObjectSelected(entityId);
            }
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
            {
                auto entity = proj.getComponentLoadContext().getEntity(entityId);
                _app.getSceneView().focusEntity(entity);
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

        if (ImGui::BeginPopupContextItem())
        {
            if (ImGui::MenuItem("Delete Entity", "Del"))
            {
                result = proj.destroyEntity(entityId);
                if (result && entityId == _app.getSelectedEntity())
                {
                    _app.onObjectSelected(nullEntityId);
                }
            }

            if (ImGui::MenuItem("Add Child"))
            {
                result = proj.addEntity(entityId);
            }

            ImGui::EndPopup();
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
            if (!_app.getProject().getSceneDefinition().isDescendant(entityId, droppedEntity))
            {
                if (ImGui::AcceptDragDropPayload(EditorApp::entityDragType))
                {
                    result = _app.getProject().reparentEntity(droppedEntity, entityId);
                }
            }
        }
        ImGui::EndDragDropTarget();
        return result;
    }
}
