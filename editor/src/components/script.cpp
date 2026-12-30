#include <darmok-editor/components/script.hpp>

namespace darmok::editor
{

    expected<void, std::string> ScriptEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if (section == MainMenuSection::AddEntityComponent)
        {
            DARMOK_TRY(_app->drawEntityComponentMenu("Lua Script", LuaScript::createDefinition()));
        }
        else if (section == MainMenuSection::AddSceneComponent)
        {
            DARMOK_TRY(_app->drawSceneComponentMenu("Lua Script Runner", LuaScriptRunner::createDefinition()));
        }

        return {};
    }

    expected<void, std::string> ScriptEditorAppComponent::renderContextMenu(EntityId entityId) noexcept
    {
        if (!_app)
        {
            return unexpected{"not initialized"};
        }
        auto& scene = _app->getSceneDefinition();
        if (scene.hasComponent<LuaScript::Definition>(entityId) && ImGui::MenuItem("Edit Script"))
        {
            _app->getScriptView().open(entityId);
        }
        return {};
    }

    expected<void, std::string> ScriptEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;

        auto& inspector = app.getInspectorView();

        DARMOK_TRY(inspector.addEditor<LuaScriptInspectorEditor>(app));
        DARMOK_TRY(inspector.addEditor<LuaScriptRunnerInspectorEditor>());

        app.getProject().getEntityComponentUpdater().addType<LuaScript>();
        app.getProject().getSceneComponentUpdater().addType<LuaScriptRunner>();

        return {};
    }

    expected<void, std::string> ScriptEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

    LuaScriptInspectorEditor::LuaScriptInspectorEditor(EditorApp& app) noexcept
        : _app{ app }
    {
    }

    std::string LuaScriptInspectorEditor::getTitle() const noexcept
    {
        return "Lua Script";
    }

    LuaScriptInspectorEditor::RenderResult LuaScriptInspectorEditor::renderType(LuaScript::Definition& def) noexcept
    {
        auto changed = false;
        auto const root = _app.getProject().getScriptRootPath();
        if (ImguiUtils::drawProtobufInput("Script Path", "script_path", def))
        {
            if (def.script_path().empty())
            {
                def.clear_script_path();
            }
            changed = true;
        }
        std::filesystem::path path = def.script_path();
        FileDialogOptions dialogOptions;
        dialogOptions.filters = { "*.lua" };
        dialogOptions.filterDesc = "Lua Scripts";
        dialogOptions.defaultPath = root;
        if (_app.drawFileInput("Select Script", path, dialogOptions) && path != def.script_path())
        {
            std::error_code ec;
            auto rel = std::filesystem::relative(path, root, ec);
            if (!ec && !rel.empty() && *rel.begin() != "..")
            {
                path = rel;
            }
            def.set_script_path(path.generic_string());
            changed = true;
        }
        if (ImGui::Button("Edit Script"))
        {
            _app.getScriptView().open(_app.getInspectorView().getSelectedEntity());
        }
        return changed;
    }

    std::string LuaScriptRunnerInspectorEditor::getTitle() const noexcept
    {
        return "Lua Script Runner";
    }

    LuaScriptRunnerInspectorEditor::RenderResult LuaScriptRunnerInspectorEditor::renderType(LuaScriptRunner::Definition& def) noexcept
    {
        return ImguiUtils::drawProtobufInput("Script Path", "script_path", def);
    }
}
