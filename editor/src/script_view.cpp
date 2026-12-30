#include <darmok-editor/script_view.hpp>
#include <darmok/lua_script.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/transform.hpp>

#include <darmok/data.hpp>
#include <imgui.h>

#include <fstream>

namespace darmok::editor
{
    EditorScriptView::EditorScriptView(IEditorScriptViewDelegate& delegate, SceneDefinitionWrapper& sceneDef) noexcept
        : _delegate{ delegate }
        , _sceneDef{ sceneDef }
        , _entity{ nullEntityId }
        , _dirty{ false }
        , _focusRequested{ false }
        , _lastChangeTime{ 0.0 }
    {
        _textEditor.SetLanguage(TextEditor::LookupLanguage("Lua"));
        _textEditor.SetTabSize(4);
        _textEditor.SetInsertSpacesOnTabs(true);
    }

    const char* EditorScriptView::getWindowName() noexcept
    {
        return "Script Editor";
    }

    void EditorScriptView::open(EntityId entityId) noexcept
    {
        select(entityId);
        _focusRequested = true;
    }

    std::string EditorScriptView::getEntityName(EntityId entityId) const noexcept
    {
        std::string name;
        if (auto trans = std::as_const(_sceneDef).getComponent<Transform::Definition>(entityId))
        {
            name = trans->name();
        }
        if (name.empty())
        {
            name = "Entity";
        }
        return name;
    }

    std::optional<std::filesystem::path> EditorScriptView::getFilePath(EntityId entityId) const noexcept
    {
        auto def = std::as_const(_sceneDef).getComponent<LuaScript::Definition>(entityId);
        if (!def || !def->has_script_path())
        {
            return std::nullopt;
        }
        return LuaScript::getFullPath(getRootPath(), def->script_path());
    }

    std::filesystem::path EditorScriptView::getRootPath() const noexcept
    {
        std::filesystem::path path;
        if (auto runner = std::as_const(_sceneDef).getSceneComponent<LuaScriptRunner::Definition>())
        {
            path = runner->script_path();
        }
        if (path.is_relative())
        {
            path = _delegate.getScriptRootPath() / path;
        }
        return path;
    }

    void EditorScriptView::updateTreeEntities() noexcept
    {
        _treeEntities.clear();
        for (auto entityId : _sceneDef.getEntities())
        {
            if (!_sceneDef.hasComponent<LuaScript::Definition>(entityId))
            {
                continue;
            }
            _treeEntities.insert(entityId);
            _sceneDef.forEachParent(entityId, [this](EntityId parentId, const auto&)
            {
                _treeEntities.insert(parentId);
                return false;
            });
        }
    }

    void EditorScriptView::select(EntityId entityId) noexcept
    {
        if (entityId == _entity)
        {
            return;
        }
        apply();
        _entity = entityId;
        load();
    }

    void EditorScriptView::load() noexcept
    {
        _dirty = false;
        _appliedContent.clear();
        _filePath.reset();
        if (_entity != nullEntityId)
        {
            if (auto def = std::as_const(_sceneDef).getComponent<LuaScript::Definition>(_entity))
            {
                _filePath = getFilePath(_entity);
                if (_filePath)
                {
                    if (auto data = Data::fromFile(*_filePath))
                    {
                        _appliedContent = std::string{ data.value().stringView() };
                    }
                }
                else
                {
                    _appliedContent = def->content();
                }
            }
            else
            {
                _entity = nullEntityId;
            }
        }
        _textEditor.SetText(_appliedContent);
    }

    void EditorScriptView::apply() noexcept
    {
        if (!_dirty || _entity == nullEntityId)
        {
            _dirty = false;
            return;
        }
        _dirty = false;
        auto def = _sceneDef.getComponent<LuaScript::Definition>(_entity);
        if (!def)
        {
            return;
        }
        _appliedContent = _textEditor.GetText();
        if (_filePath)
        {
            std::ofstream out{ *_filePath, std::ios::binary | std::ios::trunc };
            out << _appliedContent;
            return;
        }
        def->set_content(_appliedContent);
        _sceneDef.setEntityComponent(_entity, *def);
    }

    void EditorScriptView::renderTreeBranch(EntityId entityId) noexcept
    {
        auto const hasScript = _sceneDef.hasComponent<LuaScript::Definition>(entityId);
        std::vector<EntityId> children;
        for (auto child : _sceneDef.getChildren(entityId))
        {
            if (_treeEntities.contains(child))
            {
                children.push_back(child);
            }
        }

        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (children.empty())
        {
            flags |= ImGuiTreeNodeFlags_Leaf;
        }
        if (entityId == _entity)
        {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        auto const name = getEntityName(entityId) + "##" + std::to_string(entityId);

        if (!hasScript)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        }
        auto const expanded = ImGui::TreeNodeEx(name.c_str(), flags);
        if (!hasScript)
        {
            ImGui::PopStyleColor();
        }
        if (hasScript && ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
        {
            select(entityId);
            _delegate.onScriptEntitySelected(entityId);
        }
        if (expanded)
        {
            for (auto child : children)
            {
                renderTreeBranch(child);
            }
            ImGui::TreePop();
        }
    }

    void EditorScriptView::renderTree() noexcept
    {
        if (_treeEntities.empty())
        {
            ImGui::TextDisabled("No scripts in the scene");
            return;
        }
        for (auto entityId : _sceneDef.getRootEntities())
        {
            if (_treeEntities.contains(entityId))
            {
                renderTreeBranch(entityId);
            }
        }
    }

    void EditorScriptView::renderEditor() noexcept
    {
        if (_entity == nullEntityId)
        {
            ImGui::TextDisabled("Select a script from the tree");
            return;
        }

        if (!_dirty)
        {
            auto def = std::as_const(_sceneDef).getComponent<LuaScript::Definition>(_entity);
            if (!def)
            {
                _entity = nullEntityId;
                load();
                return;
            }
            if (getFilePath(_entity) != _filePath || (!_filePath && def->content() != _appliedContent))
            {
                load();
            }
        }

        ImGui::TextUnformatted(getEntityName(_entity).c_str());
        ImGui::Separator();
        if (_focusRequested)
        {
            _textEditor.SetFocus();
            _focusRequested = false;
        }
        if (_textEditor.Render("##scriptText", ImVec2{ -FLT_MIN, -FLT_MIN }))
        {
            _dirty = true;
            _lastChangeTime = ImGui::GetTime();
        }
        if (_dirty && (ImGui::GetTime() - _lastChangeTime > _applyDelay || !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)))
        {
            apply();
        }
    }

    expected<void, std::string> EditorScriptView::render() noexcept
    {
        if (_focusRequested)
        {
            ImGui::SetNextWindowFocus();
        }
        if (ImGui::Begin(getWindowName()))
        {
            updateTreeEntities();
            if (_entity != nullEntityId && !_treeEntities.contains(_entity))
            {
                _dirty = false;
                _entity = nullEntityId;
                load();
            }
            if (ImGui::BeginChild("##scriptTree", ImVec2{ _defaultTreeWidth, 0.F }, ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX))
            {
                renderTree();
            }
            ImGui::EndChild();
            ImGui::SameLine();
            if (ImGui::BeginChild("##scriptEditor", ImVec2{ 0.F, 0.F }))
            {
                renderEditor();
            }
            ImGui::EndChild();
        }
        ImGui::End();
        return {};
    }
}
