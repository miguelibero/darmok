#include <darmok-editor/components/script.hpp>
#include <imgui_stdlib.h>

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

    expected<void, std::string> ScriptEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;

        auto& inspector = app.getInspectorView();

        DARMOK_TRY(inspector.addEditor<LuaScriptInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<LuaScriptRunnerInspectorEditor>());

        app.getProject().getEntityComponentUpdater().addDelegate<LuaScript>();
        app.getProject().getSceneComponentUpdater().addDelegate<LuaScriptRunner>();

        return {};
    }

    expected<void, std::string> ScriptEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

    std::string LuaScriptInspectorEditor::getTitle() const noexcept
    {
        return "Lua Script";
    }

    LuaScriptInspectorEditor::RenderResult LuaScriptInspectorEditor::renderType(LuaScript::Definition& text) noexcept
    {
        auto changed = false;
        if (ImGui::InputTextMultiline(
            "##textarea",
            text.mutable_content(),
            ImVec2{ -FLT_MIN, 200 },
            ImGuiInputTextFlags_AllowTabInput
        ))
        {
            changed = true;
        }

        return changed;
    }

    std::string LuaScriptRunnerInspectorEditor::getTitle() const noexcept
    {
        return "Lua Script Runner";
    }

    LuaScriptRunnerInspectorEditor::RenderResult LuaScriptRunnerInspectorEditor::renderType(LuaScriptRunner::Definition& def) noexcept
    {
        return false;
    }
}
