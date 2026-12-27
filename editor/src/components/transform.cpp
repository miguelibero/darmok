#include <darmok-editor/components/transform.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/project.hpp>

#include <darmok/glm.hpp>
#include <darmok/transform.hpp>
#include <darmok/protobuf/scene.pb.h>

#include <imgui.h>

namespace darmok::editor
{
    expected<void, std::string> TransformEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if(section == MainMenuSection::AddEntityComponent)
        {
            DARMOK_TRY(_app->drawEntityComponentMenu("Transform", Transform::createDefinition()));
        }
        return {};
    }

    expected<void, std::string> TransformEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;

        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<TransformInspectorEditor>());

        app.getProject().getEntityComponentUpdater().addDelegate<Transform>();

        return {};
    }

    expected<void, std::string> TransformEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

    std::string TransformInspectorEditor::getTitle() const noexcept
    {
		return "Transform";
    }

    TransformInspectorEditor::RenderResult TransformInspectorEditor::renderType(Transform::Definition& trans) noexcept
    {
        static const std::unordered_map<std::string, std::string> labels
        {
            {"name", "Name"},
            {"position", "Position"},
            {"rotation", "Rotation"},
            {"scale", "Scale"},
        };

        auto changed = false;
        if (ImguiUtils::drawProtobufInputs(labels, trans))
        {
            changed = true;
        }
        auto& sceneDef = getProject().getSceneDefinition();
        auto result = ImguiUtils::drawProtobufEntityReferenceInput("Parent", "parent", trans, sceneDef);
        if (result == ReferenceInputAction::Changed)
        {
            changed = true;
        }
        return changed;
    }
}
