#include <darmok-editor/components/render.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>
#include <darmok/mesh.hpp>

namespace darmok::editor
{
    expected<void, std::string> RenderableEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if (section == MainMenuSection::AddEntityComponent)
        {
            DARMOK_TRY(_app->drawEntityComponentMenu("Prefab", protobuf::Prefab{}));
            DARMOK_TRY(_app->drawEntityComponentMenu("Renderable", Renderable::createDefinition()));
        }
        return {};
    }

    expected<void, std::string> RenderableEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;
        app.getProject().getAssetReferenceUpdater()
            .addFieldDelegate<protobuf::Renderable, protobuf::Material>(EditorSceneElementType::EntityComponent, "material_path")
            .addFieldDelegate<protobuf::Renderable, protobuf::MeshSource, protobuf::Mesh>(EditorSceneElementType::EntityComponent, "mesh_path");

        app.getProject().getEntityComponentUpdater()
            .addDelegate<Renderable>();

        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<RenderableInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<PrefabInspectorEditor>());

        return {};
    }

    expected<void, std::string> RenderableEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

	std::string RenderableInspectorEditor::getTitle() const noexcept
	{
		return "Renderable";
	}

	RenderableInspectorEditor::RenderResult RenderableInspectorEditor::renderType(Renderable::Definition& renderable) noexcept
	{
		auto changed = false;

		auto meshDragType = getApp().getAssetDragType<Mesh::Source>().value_or("");
		auto materialDragType = getApp().getAssetDragType<Material::Definition>().value_or("");

		auto result = ImguiUtils::drawProtobufAssetReferenceInput("Mesh", "mesh_path", renderable, meshDragType.c_str());
		if (result == ReferenceInputAction::Changed)
		{
			changed = true;
		}
		result = ImguiUtils::drawProtobufAssetReferenceInput("Material", "material_path", renderable, materialDragType.c_str());
		if (result == ReferenceInputAction::Changed)
		{
			changed = true;
		}

		return changed;
	}


	std::string PrefabInspectorEditor::getTitle() const noexcept
	{
		return "Prefab";
	}

	PrefabInspectorEditor::RenderResult PrefabInspectorEditor::renderType(Prefab::Definition& prefab) noexcept
	{
		auto changed = false;
		auto sceneDragType = getApp().getAssetDragType<Scene::Definition>().value_or("");
		auto result = ImguiUtils::drawProtobufAssetReferenceInput("Scene", "scene_path", prefab, sceneDragType.c_str());
		if (result == ReferenceInputAction::Changed)
		{
			changed = true;
		}
		return changed;
	}
}
