#pragma once

#include <darmok-editor/editor.hpp>
#include <darmok/freelook.hpp>
#include <darmok/anim.hpp>

namespace darmok::editor
{
    class FreelookControllerInspectorEditor final : public SceneComponentObjectEditor<FreelookController>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(FreelookController::Definition& def) noexcept override;
    };

    class FrameAnimationUpdaterInspectorEditor final : public SceneComponentObjectEditor<FrameAnimationUpdater>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(FrameAnimationUpdater::Definition& def) noexcept override;
    };
}
