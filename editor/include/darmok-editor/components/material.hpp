#pragma once

#include <darmok-editor/editor.hpp>
#include <darmok/material.hpp>

#include <unordered_map>
#include <memory>

namespace darmok
{
    class ITextureLoader;
}

namespace darmok::editor
{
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

    class MaterialInspectorEditor final : public AssetObjectEditor<Material>
    {
    public:
        expected<void, std::string> init(EditorApp& app, ObjectEditorContainer& container) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        std::string getTitle() const noexcept override;
        RenderResult renderType(Material::Definition& mat) noexcept override;
    private:
		std::unordered_map<Material::TextureDefinition::Type, MaterialTextureEditor> _textureEditors;
        bool renderTextureInput(Material::Definition& mat, Material::TextureDefinition::Type type) noexcept;
    };

    class MaterialAssetReferenceUpdater final : public EditorAssetReferenceUpdater
    {
    public:
        MaterialAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept;
    protected:
        void updateReferences(const std::string& oldPath, const std::string& newPath) noexcept override;
    };
}
