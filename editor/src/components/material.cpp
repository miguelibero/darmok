#include <darmok-editor/components/material.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>
#include <darmok/color.hpp>
#include <darmok/mesh.hpp>
#include <darmok/program.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/scene.hpp>
#include <darmok/shape.hpp>
#include <darmok/texture.hpp>
#include <darmok/transform.hpp>

#include <imgui.h>

namespace darmok::editor
{
    expected<void, std::string> MaterialEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }

        if (section == MainMenuSection::AddAsset)
        {
            DARMOK_TRY(_app->drawAssetComponentMenu("Material", Material::createDefinition()));
        }

        return {};
    }

    class MaterialTexturesEditorUpdater : public IObjectValueUpdater<protobuf::Material>
    {
    public:
        bool check(const protobuf::Material& material, const std::string& path) const noexcept override
        {
            for(auto& tex : material.textures())
            {
                if(tex.texture_path() == path)
                {
                    return true;
                }
            }
            return false;
        }

        bool update(protobuf::Material& material, const std::string& oldPath, const std::string& newPath) noexcept override
        {
            auto changed = false;
            for(auto& tex : *material.mutable_textures())
            {
                if(tex.texture_path() == oldPath)
                {
                    tex.set_texture_path(newPath);
                    changed = true;
                }
            }
            return changed;
        }
    };

    expected<void, std::string> MaterialEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;

        app.getProject().getAssetReferenceUpdater()
            .addTypeDelegate<protobuf::Material, protobuf::TextureSource, protobuf::Texture>(SceneElementType::Asset, std::make_unique<MaterialTexturesEditorUpdater>());

        app.getProject().getAssetUpdater().addType<Material>();

        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<MaterialInspectorEditor>());
        return {};
    }

    expected<void, std::string> MaterialEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

	MaterialTextureEditor::MaterialTextureEditor(std::string_view label, Material::TextureDefinition::Type type)
		: _label{ label }
		, _type{ type }
	{
	}

	bool MaterialTextureEditor::render(Material::Definition& mat, ITextureLoader& loader) noexcept
	{
		static const glm::vec2 maxPreviewSize{ 100.F };

		bool changed = false;
		MaterialDefinitionWrapper wrapper{ mat };
		std::string assetPath = wrapper.getTexturePath(_type).value_or("");
		auto tex = _textures[assetPath];
		auto action = ImguiUtils::drawTextureReferenceInput(_label.c_str(), assetPath, tex, loader, maxPreviewSize);
		if (action == ReferenceInputAction::Changed)
		{
			wrapper.setTexturePath(_type, assetPath);
			changed = true;
		}
		return changed;
	}

    MaterialPreview::MaterialPreview(const glm::uvec2& size) noexcept
        : ScenePreview{"Material Preview", size}
    {
    }

    expected<void, std::string> MaterialPreview::shutdown() noexcept
    {
        clear();
        return ScenePreview::shutdown();
    }

    expected<void, std::string> MaterialPreview::setDefinition(const Material::Definition& def) noexcept
    {
        auto hash = protobuf::getHash(def);
        if (_hash != hash)
        {
            _result = load(def);
            _hash = hash;
        }
        return _result;
    }

    expected<void, std::string> MaterialPreview::load(const Material::Definition& def) noexcept
    {
        auto assets = getAssets();
        if (!assets)
        {
            return unexpected<std::string>{"assets not set"};
        }
        auto material = std::make_shared<Material>();
        DARMOK_TRY(material->load(def, assets->getTextureLoader()));
        DARMOK_TRY(ensureScene());
        auto& scene = getScene();
        if (!_mesh)
        {
            bgfx::VertexLayout layout;
            DARMOK_TRY_VALUE(layout, StandardProgramLoader::loadDefaultVertexLayout());
            DARMOK_TRY_VALUE(_mesh, MeshData{ Sphere{ 0.5F } }.createSharedMesh(layout));
            setBounds(BoundingBox{ glm::vec3{ -0.5F }, glm::vec3{ 0.5F } });
        }
        if (_entity == entt::null)
        {
            _entity = scene.createEntity();
            scene.addComponent<Transform>(_entity).setName("Material Preview");
            scene.addComponent<Renderable>(_entity, _mesh, material);
        }
        else if (auto renderable = scene.getComponent<Renderable>(_entity))
        {
            renderable->setMaterial(material);
        }
        setActive(true);
        return {};
    }

    void MaterialPreview::clear() noexcept
    {
        _hash.reset();
        _result = {};
        if (hasScene() && _entity != entt::null)
        {
            getScene().destroyEntity(_entity);
        }
        _entity = entt::null;
        _mesh.reset();
        setActive(false);
    }

	expected<void, std::string> MaterialInspectorEditor::init(EditorApp& app, ObjectEditorContainer& container) noexcept
	{		
		for(auto [val, name] : StringUtils::getEnumValues<Material::TextureDefinition::Type>())
		{
			StringUtils::camelCaseToHumanReadable(name);
			name = name + " Texture";
			_textureEditors.emplace(val, MaterialTextureEditor{ name, val });
		}
		DARMOK_TRY(_preview.init(app));
		return AssetObjectEditor<Material>::init(app, container);
	}

	expected<void, std::string> MaterialInspectorEditor::shutdown() noexcept
	{
		_textureEditors.clear();
		auto result = _preview.shutdown();
		auto baseResult = AssetObjectEditor<Material>::shutdown();
		if (!result)
		{
			return result;
		}
		return baseResult;
	}

	std::string MaterialInspectorEditor::getTitle() const noexcept
	{
		return "Material";
	}

	bool MaterialInspectorEditor::renderTextureInput(Material::Definition& mat, Material::TextureDefinition::Type type) noexcept
	{
		auto itr = _textureEditors.find(type);
		if(itr == _textureEditors.end())
		{
			return false;
		}
		return itr->second.render(mat, getProject().getAssets().getTextureLoader());
	}

	MaterialInspectorEditor::RenderResult MaterialInspectorEditor::renderType(Material::Definition& mat) noexcept
	{
		auto changed = false;

		if (ImguiUtils::drawProtobufInput("Name", "name", mat))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufEnumInput("Shading Model", "shading_model", mat))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufInput("Base color", "base_color", mat))
		{
			changed = true;
		}
		if(renderTextureInput(mat, Material::TextureDefinition::BaseColor))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufSliderInput("Metallic factor", "metallic_factor", mat, 0.f, 1.f))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufSliderInput("Roughness factor", "roughness_factor", mat, 0.f, 1.f))
		{
			changed = true;
		}
		if (renderTextureInput(mat, Material::TextureDefinition::MetallicRoughness))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufInput("Emissive color", "emissive_color", mat))
		{
			changed = true;
		}
		if (renderTextureInput(mat, Material::TextureDefinition::Emissive))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufSliderInput("Normal scale", "normal_scale", mat, 0.f, 1.f))
		{
			changed = true;
		}
		if (renderTextureInput(mat, Material::TextureDefinition::Normal))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufSliderInput("Occlusion Strength", "occlusion_strength", mat, 0.f, 1.f))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufInput("Multiple scattering", "multiple_scattering", mat))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufSliderInput("White Furnace Factor", "white_furnance_factor", mat, 0.f, 1.f))
		{
			changed = true;
		}
		if (renderTextureInput(mat, Material::TextureDefinition::Occlusion))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufInput("Specular", "specular_color", mat))
		{
			changed = true;
		}
		if (renderTextureInput(mat, Material::TextureDefinition::Specular))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufSliderInput("Shininess", "shininess", mat, 2, 500))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufInput("Primitive Type", "primitive_type", mat))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufInput("Opacity Type", "opacity_type", mat))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufSliderInput("Alpha Cutoff", "alpha_cutoff", mat, 0.f, 1.f))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufEnumInput("Depth Test", "depth_test", mat))
		{
			changed = true;
		}
		if (ImguiUtils::drawProtobufInput("Two Sided", "twoSided", mat))
		{
			changed = true;
		}
        if(renderTextureInput(mat, Material::TextureDefinition::EnvironmentIrradiance))
        {
            changed = true;
        }
        if(renderTextureInput(mat, Material::TextureDefinition::EnvironmentPrefiltered))
        {
            changed = true;
        }
        if (auto previewResult = _preview.setDefinition(mat); !previewResult)
        {
            ImGui::TextWrapped("No preview: %s", previewResult.error().c_str());
        }
        else if (auto drawResult = _preview.draw(); !drawResult)
        {
            ImGui::TextWrapped("Preview failed: %s", drawResult.error().c_str());
        }
		return changed;
	}
}
