#include <darmok-editor/components/rmlui.hpp>
#include <darmok-editor/utils.hpp>

namespace darmok::editor
{
    std::string RmluiRendererInspectorEditor::getTitle() const noexcept
    {
        return "Rmlui Renderer";
    }

    RmluiRendererInspectorEditor::RenderResult RmluiRendererInspectorEditor::renderType(RmluiRenderer::Definition& text) noexcept
    {
        auto changed = false;
        return changed;
    }

    std::string RmluiCanvasInspectorEditor::getTitle() const noexcept
    {
        return "Rmlui Canvas";
    }

    RmluiCanvasInspectorEditor::RenderResult RmluiCanvasInspectorEditor::renderType(RmluiCanvas::Definition& def) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Name", "name", def))
        {
            changed = true;
        }
        auto customSize = def.has_size();
        if (ImGui::Checkbox("Custom Size", &customSize))
        {
            if (customSize)
            {
                def.mutable_size();
            }
            else
            {
                def.clear_size();
            }
            changed = true;
        }
        if (customSize && ImguiUtils::drawProtobufInput("Size", "size", def))
        {
            changed = true;
        }
        return changed;
    }

    std::string RmluiSceneComponentInspectorEditor::getTitle() const noexcept
    {
        return "Rmlui";
    }

    RmluiSceneComponentInspectorEditor::RenderResult RmluiSceneComponentInspectorEditor::renderType(RmluiSceneComponent::Definition& def) noexcept
    {
        return false;
    }

    expected<void, std::string> RmluiEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if (!_app)
        {
            return unexpected{ "not initialized" };
        }
        else if (section == MainMenuSection::AddEntityComponent)
        {
            DARMOK_TRY(_app->drawEntityComponentMenu("Rmlui Canvas", RmluiCanvas::createDefinition()));
        }
        else if (section == MainMenuSection::AddSceneComponent)
        {
            DARMOK_TRY(_app->drawSceneComponentMenu("Rmlui", RmluiSceneComponent::createDefinition()));
        }
        else if (section == MainMenuSection::AddCameraComponent)
        {
            DARMOK_TRY(_app->drawCameraComponentMenu("Rmlui", RmluiRenderer::createDefinition()));
        }
        return {};
    }

    expected<void, std::string> RmluiEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;
        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<RmluiRendererInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<RmluiCanvasInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<RmluiSceneComponentInspectorEditor>());

        app.getProject().getEntityComponentUpdater().addDelegate<RmluiCanvas>();
        app.getProject().getSceneComponentUpdater().addDelegate<RmluiSceneComponent>();
        app.getProject().getCameraComponentUpdater().addDelegate<RmluiRenderer>();
        return {};
    }

    expected<void, std::string> RmluiEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }
}
