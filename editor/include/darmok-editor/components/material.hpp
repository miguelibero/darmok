#pragma once

#include <darmok-editor/app.hpp>
#include <darmok-editor/editor.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/material.hpp>

#include <unordered_map>
#include <memory>
#include <optional>

namespace darmok
{
    class ITextureLoader;
    class Mesh;
}

namespace darmok::editor
{
    class MaterialEditorAppComponent final : public IEditorAppComponent
    {
      public:
        expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept override;
        expected<void, std::string> init(EditorApp& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;

      private:
        OptionalRef<EditorApp> _app;
    };

    class MaterialTextureEditor final
    {
    public:
        MaterialTextureEditor(std::string_view label, Material::TextureDefinition::Type type);
        bool render(Material::Definition& mat, ITextureLoader& loader) noexcept;
    private:
		std::string _label;
		Material::TextureDefinition::Type _type;
        std::unordered_map<std::string, std::shared_ptr<Texture>> _textures;
    };

    class MaterialPreview final : public ScenePreview
    {
    public:
        MaterialPreview(const glm::uvec2& size = glm::uvec2{200}) noexcept;

        expected<void, std::string> shutdown() noexcept override;

        expected<void, std::string> setDefinition(const Material::Definition& def, ITextureLoader& texLoader) noexcept;
        void clear() noexcept;

    private:
        Entity _entity = entt::null;
        std::shared_ptr<Mesh> _mesh;
        std::optional<std::size_t> _hash;
        expected<void, std::string> _result;

        expected<void, std::string> load(const Material::Definition& def, ITextureLoader& texLoader) noexcept;
    };

    class MaterialInspectorEditor final : public AssetObjectEditor<Material>
    {
    public:
        expected<void, std::string> init(EditorApp& app, ObjectEditorContainer& container) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        std::string getTitle() const noexcept override;
        RenderResult renderType(Material::Definition& mat) noexcept override;
    private:
		std::unordered_map<Material::TextureDefinition::Type, MaterialTextureEditor> _textureEditors;
        MaterialPreview _preview;
        bool renderTextureInput(Material::Definition& mat, Material::TextureDefinition::Type type) noexcept;
    };
}
