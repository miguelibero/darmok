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

    ProgramAssetReferenceUpdater::ProgramAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept
        : EditorAssetReferenceUpdater{ scene, std::vector<IdType>{ protobuf::getTypeId<protobuf::Program>(), protobuf::getTypeId<protobuf::ProgramSource>() } }
    {
    }

    void ProgramAssetReferenceUpdater::updateReferences(const std::string& oldStr, const std::string& newStr) noexcept
    {
        auto& scene = getScene();
        for(auto& [entity, cam] : scene.getTypeComponents<protobuf::Camera>())
        {
            CameraDefinitionWrapper camWrap{ cam };
            auto changed = false;
            if(auto c = camWrap.getComponent<protobuf::SkyboxRenderer>(); c && c->has_program_path() && c->program_path() == oldStr)
            {
                c->set_program_path(newStr);
                changed |= camWrap.setComponent(*c);
            }
            if(auto c = camWrap.getComponent<protobuf::ForwardRenderer>(); c && c->has_program_path() && c->program_path() == oldStr)
            {
                c->set_program_path(newStr);
                changed |= camWrap.setComponent(*c);
            }
            if(auto c = camWrap.getComponent<protobuf::DeferredRenderer>())
            {
                auto compChanged = false;
                if(c->has_geo_program_path() && c->geo_program_path() == oldStr)
                {
                    c->set_geo_program_path(newStr);
                    compChanged = true;
                }
                if(c->has_light_program_path() && c->light_program_path() == oldStr)
                {
                    c->set_light_program_path(newStr);
                    compChanged = true;
                }
                if(c->has_trans_program_path() && c->trans_program_path() == oldStr)
                {
                    c->set_trans_program_path(newStr);
                    compChanged = true;
                }
                if(compChanged)
                {
                    changed |= camWrap.setComponent(*c);
                }
            }
            if(changed)
            {
                scene.setComponent(entity, cam);
            }
        }
    }
}
