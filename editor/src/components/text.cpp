#include <darmok-editor/components/text.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>
#include <darmok/text_freetype.hpp>

namespace darmok::editor
{
    expected<void, std::string> TextEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if(section == MainMenuSection::AddAsset)
        {
            DARMOK_TRY(_app->drawAssetComponentMenu("Freetype Font", FreetypeFontLoader::createDefinition()));
        }
        else if(section == MainMenuSection::AddEntityComponent)
        {
            DARMOK_TRY(_app->drawEntityComponentMenu("Text", Text::createDefinition()));
        }
        else if(section == MainMenuSection::AddCameraComponent)
        {
            DARMOK_TRY(_app->drawCameraComponentMenu("Text Renderer", TextRenderer::createDefinition()));
        }
        return {};
    }

    expected<void, std::string> TextEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;
        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<TextInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<TextRendererInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<FreetypeFontInspectorEditor>());

        app.getProject().getAssetReferenceUpdater()
            .addFieldDelegate<protobuf::Text, protobuf::FreetypeFont>(EditorSceneElementType::EntityComponent, "font_path");

        app.getProject().getAssetUpdater().addDelegate<IFont, protobuf::FreetypeFont>();

        app.getProject().getEntityComponentUpdater().addDelegate<Text>();
        app.getProject().getCameraComponentUpdater().addDelegate<TextRenderer>();

        return {};
    }

    expected<void, std::string> TextEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

    std::string FreetypeFontInspectorEditor::getTitle() const noexcept
    {
        return "Freetype Font";
    }

    FreetypeFontInspectorEditor::RenderResult FreetypeFontInspectorEditor::renderType(protobuf::FreetypeFont& font) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Font Size", "font_size", font))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Distance Field", "distance_field", font))
        {
            changed = true;
        }
        return changed;
    }

    std::string TextInspectorEditor::getTitle() const noexcept
    {
        return "Text";
    }

    TextInspectorEditor::RenderResult TextInspectorEditor::renderType(Text::Definition& text) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Content", "content", text))
        {
            changed = true;
        }

        auto fontDragType = getApp().getAssetDragType<protobuf::FreetypeFont>().value_or("");
        auto result = ImguiUtils::drawProtobufAssetReferenceInput("Font", "font_path", text, fontDragType.c_str());
        if (result == ReferenceInputAction::Changed)
        {
            changed = true;
        }

        if (ImguiUtils::drawProtobufInput("Color", "color", text))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Axis", "axis", text))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Direction", "direction", text))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Line Direction", "line_direction", text))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Orientation", "orientation", text))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Content Size", "content_size", text))
        {
            changed = true;
        }
        // only used by distance field fonts
        if (ImguiUtils::drawProtobufInput("Border Color", "border_color", text))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Border Width", "border_width", text))
        {
            changed = true;
        }

        return changed;
    }

    std::string TextRendererInspectorEditor::getTitle() const noexcept
    {
        return "Text Renderer";
    }

    TextRendererInspectorEditor::RenderResult TextRendererInspectorEditor::renderType(TextRenderer::Definition& text) noexcept
    {
        auto changed = false;
        return false;
    }
}
