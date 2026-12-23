#include <darmok-editor/components/text.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>
#include <darmok/text_freetype.hpp>
#include <darmok/physics3d_debug.hpp>

namespace darmok::editor
{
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

    FontAssetReferenceUpdater::FontAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept
        : EditorAssetReferenceUpdater{ scene, std::vector<IdType>{ protobuf::getTypeId<protobuf::FreetypeFont>() } }
    {
    }

    void FontAssetReferenceUpdater::updateReferences(const std::string& oldStr, const std::string& newStr) noexcept
    {
        auto& scene = getScene();
        for(auto& [entity, t] : scene.getTypeComponents<protobuf::Text>())
        {
            if(t.font_path() == oldStr)
            {
                t.set_font_path(newStr);
                scene.setComponent(entity, t);
            }
        }
#ifdef _DEBUG
        for(auto& [entity, cam] : scene.getTypeComponents<protobuf::Camera>())
        {
            CameraDefinitionWrapper camWrap{ cam };
            if(auto c = camWrap.getComponent<physics3d::protobuf::PhysicsDebugRenderer>(); c && c->font_path() == oldStr)
            {
                c->set_font_path(newStr);
                camWrap.setComponent(*c);
                scene.setComponent(entity, cam);
            }
        }
#endif
    }
}
