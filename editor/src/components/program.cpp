#include <darmok-editor/components/program.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/program.hpp>

#include <imgui.h>
#include <imgui_stdlib.h>

namespace darmok::editor
{
    expected<void, std::string> ProgramEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if (section == MainMenuSection::AddAsset)
        {
            DARMOK_TRY(_app->drawAssetComponentMenu("Program", Program::createSource()));
        }
        return {};
    }

    expected<void, std::string> ProgramEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;

        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<ProgramSourceInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<ProgramDefinitionInspectorEditor>());

        app.getProject().getAssetUpdater()
            .addType<Program>()
            .addType<Program, Program::Source>();

        return {};
    }

    expected<void, std::string> ProgramEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }


    std::string ProgramSourceInspectorEditor::getTitle() const noexcept
    {
        return "Program Source";
    }

    const std::string ProgramSourceInspectorEditor::_shaderFilter = "*.txt *.sc";

    ProgramSourceInspectorEditor::RenderResult ProgramSourceInspectorEditor::renderType(protobuf::ProgramSource& src) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Name", "name", src))
        {
            changed = true;
        }
        if (ImGui::InputTextMultiline("Vertex Shader", src.mutable_vertex_shader(), ImVec2{ -FLT_MIN, 200 }, ImGuiInputTextFlags_AllowTabInput))
        {
            changed = true;
        }
        if (ImGui::InputTextMultiline("Fragment Shader", src.mutable_fragment_shader(), ImVec2{ -FLT_MIN, 200 }, ImGuiInputTextFlags_AllowTabInput))
        {
            changed = true;
        }
        return changed;
    }

    std::string ProgramDefinitionInspectorEditor::getTitle() const noexcept
    {
        return "Program";
    }

    ProgramDefinitionInspectorEditor::RenderResult ProgramDefinitionInspectorEditor::renderType(Program::Definition& def) noexcept
    {
        auto changed = false;
        if(ImguiUtils::drawProtobufInput("Name", "name", def))
        {
            changed = true;
        }
        return changed;
    }
}
