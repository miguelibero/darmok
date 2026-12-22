#include <darmok-editor/components/scene_component.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>

#include <imgui.h>

namespace darmok::editor
{
    std::string FreelookControllerInspectorEditor::getTitle() const noexcept
    {
        return "Freelook Controller";
    }

    FreelookControllerInspectorEditor::RenderResult FreelookControllerInspectorEditor::renderType(FreelookController::Definition& def) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Look Sensitivity", "look_sensitivity", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Move Sensitivity", "move_sensitivity", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Max Look Angle", "max_look_angle", def))
        {
            changed = true;
        }
        auto& sceneDef = getProject().getSceneDefinition();
        auto result = ImguiUtils::drawProtobufEntityReferenceInput("Camera", "camera", def, sceneDef);
        if (result == ReferenceInputAction::Changed)
        {
            changed = true;
        }
        if (ImguiUtils::beginFrame("Enable Events"))
        {
            if (ImguiUtils::drawInputEvents("Events", *def.mutable_enable_events()))
            {
                changed = true;
            }
        }
        ImguiUtils::endFrame();
        if (ImguiUtils::beginFrame("Move"))
        {
            auto& move = *def.mutable_move();
            if (ImguiUtils::drawInputDirs("Left", *move.mutable_left()))
            {
                changed = true;
            }
            if (ImguiUtils::drawInputDirs("Right", *move.mutable_right()))
            {
                changed = true;
            }
            if (ImguiUtils::drawInputDirs("Forward", *move.mutable_forward()))
            {
                changed = true;
            }
            if (ImguiUtils::drawInputDirs("Backward", *move.mutable_backward()))
            {
                changed = true;
            }
        }
        ImguiUtils::endFrame();
        if (ImguiUtils::beginFrame("Look"))
        {
            auto& look = *def.mutable_look();
            if (ImguiUtils::drawInputDirs("Left", *look.mutable_left()))
            {
                changed = true;
            }
            if (ImguiUtils::drawInputDirs("Right", *look.mutable_right()))
            {
                changed = true;
            }
            if (ImguiUtils::drawInputDirs("Up", *look.mutable_up()))
            {
                changed = true;
            }
            if (ImguiUtils::drawInputDirs("Down", *look.mutable_down()))
            {
                changed = true;
            }
        }
        ImguiUtils::endFrame();
        return changed;
    }

    std::string FrameAnimationUpdaterInspectorEditor::getTitle() const noexcept
    {
        return "Frame Animation Updater";
    }

    FrameAnimationUpdaterInspectorEditor::RenderResult FrameAnimationUpdaterInspectorEditor::renderType(FrameAnimationUpdater::Definition& def) noexcept
    {
        return false;
    }
}
