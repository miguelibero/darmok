#include <darmok-editor/components/program.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/program.hpp>

#include <imgui.h>
#include <imgui_stdlib.h>

namespace darmok::editor
{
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
