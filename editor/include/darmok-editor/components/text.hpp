#pragma once

#include <darmok-editor/app.hpp>
#include <darmok-editor/editor.hpp>
#include <darmok/text.hpp>
#include <darmok/text_freetype.hpp>

namespace darmok::editor
{
    class TextEditorAppComponent final : public IEditorAppComponent
    {
        expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept override;
        expected<void, std::string> init(EditorApp& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;

        OptionalRef<EditorApp> _app;
    };

    class FreetypeFontInspectorEditor final : public AssetObjectEditor<IFont, protobuf::FreetypeFont>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(protobuf::FreetypeFont& font) noexcept override;
    };

    class TextInspectorEditor final : public EntityComponentObjectEditor<Text>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Text::Definition& text) noexcept override;
    };

    class TextRendererInspectorEditor final : public CameraComponentObjectEditor<TextRenderer>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(TextRenderer::Definition& text) noexcept override;
    };

    class TextAssetReferenceUpdater final : public EditorAssetReferenceUpdater
    {
    public:
        TextAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept;
    };
}
