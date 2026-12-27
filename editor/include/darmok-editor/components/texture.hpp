#pragma once

#include <darmok-editor/app.hpp>
#include <darmok-editor/editor.hpp>
#include <darmok/texture.hpp>

#include <memory>
#include <unordered_map>

namespace darmok::editor
{
    class TextureEditorAppComponent final : public IEditorAppComponent
    {
      public:
        expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept override;
        expected<void, std::string> init(EditorApp& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;

      private:
        OptionalRef<EditorApp> _app;
    };

    struct TextureFileInput final
    {
        TextureFileInput(const std::string& label = "Load Texture from file", glm::vec2 maxPreviewSize = glm::vec2{200.F}) noexcept;
        expected<bool, std::string> draw(EditorApp& app) noexcept;

        bool setSource(Texture::Source src) noexcept;
        const Texture::Source& getSource() const noexcept;

        bool setDefinition(Texture::Definition def) noexcept;
        const Texture::Definition& getDefinition() const noexcept;

        void clear() noexcept;
      private:
        std::string _label;
        glm::vec2 _maxPreviewSize;
        std::shared_ptr<Texture> _texture;
        Texture::Source _source;
        Texture::Definition _definition;
        bool _changedSource = false;
    };

    class TextureSourceInspectorEditor final : public AssetObjectEditor<Texture, Texture::Source>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Texture::Source& def) noexcept override;
        expected<void, std::string> afterAssetRemoved(const std::filesystem::path& path) noexcept override;
      private:
        TextureFileInput _fileInput;
    };

    class TextureDefinitionInspectorEditor final : public AssetObjectEditor<Texture>
    {
      public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Texture::Definition& def) noexcept override;
        expected<void, std::string> afterAssetRemoved(const std::filesystem::path& path) noexcept override;
      private:
        TextureFileInput _fileInput;
    };

    class TextureAssetReferenceUpdater final : public EditorAssetReferenceUpdater
    {
    public:
        TextureAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept;
    };
}
