#include <darmok-editor/inspector.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/project.hpp>
#include <darmok-editor/components/transform.hpp>
#include <darmok-editor/components/camera.hpp>
#include <darmok-editor/components/light.hpp>
#include <darmok-editor/components/scene.hpp>
#include <darmok-editor/components/render.hpp>
#include <darmok-editor/components/material.hpp>
#include <darmok-editor/components/program.hpp>
#include <darmok-editor/components/shape.hpp>
#include <darmok-editor/components/mesh.hpp>
#include <darmok-editor/components/texture.hpp>
#include <darmok-editor/components/script.hpp>
#include <darmok-editor/components/scene_component.hpp>
#include <darmok/scene_serialize.hpp>

#include <imgui.h>

namespace darmok::editor
{
    const std::string EditorInspectorView::_windowName = "Inspector";

    EditorInspectorView::EditorInspectorView() noexcept
        : _selected{ nullEntityId }
    {
    }

    expected<void, std::string> EditorInspectorView::addEditor(std::unique_ptr<IObjectEditor> editor) noexcept
    {
        return _editors.add(std::move(editor));
    }

    expected<void, std::string> EditorInspectorView::setup() noexcept
    {
        DARMOK_TRY(addEditor<SceneInspectorEditor>());
        DARMOK_TRY(addEditor<TransformInspectorEditor>());
        DARMOK_TRY(addEditor<CameraInspectorEditor>());
        DARMOK_TRY(addEditor<PointLightInspectorEditor>());
        DARMOK_TRY(addEditor<DirectionalLightInspectorEditor>());
        DARMOK_TRY(addEditor<SpotLightInspectorEditor>());
        DARMOK_TRY(addEditor<AmbientLightInspectorEditor>());
        DARMOK_TRY(addEditor<RenderableInspectorEditor>());
        DARMOK_TRY(addEditor<PrefabInspectorEditor>());
        DARMOK_TRY(addEditor<CubeInspectorEditor>());
        DARMOK_TRY(addEditor<SphereInspectorEditor>());
        DARMOK_TRY(addEditor<CapsuleInspectorEditor>());
        DARMOK_TRY(addEditor<RectangleInspectorEditor>());
        DARMOK_TRY(addEditor<PolygonInspectorEditor>());
        DARMOK_TRY(addEditor<BoundingBoxInspectorEditor>());
        DARMOK_TRY(addEditor<ConeInspectorEditor>());
        DARMOK_TRY(addEditor<CylinderInspectorEditor>());
        DARMOK_TRY(addEditor<MaterialInspectorEditor>());
        DARMOK_TRY(addEditor<ProgramSourceInspectorEditor>());
        DARMOK_TRY(addEditor<ProgramDefinitionInspectorEditor>());
        DARMOK_TRY(addEditor<MeshSourceInspectorEditor>());
        DARMOK_TRY(addEditor<MeshDefinitionInspectorEditor>());
        DARMOK_TRY(addEditor<TextureSourceInspectorEditor>());
        DARMOK_TRY(addEditor<TextureDefinitionInspectorEditor>());
        DARMOK_TRY(addEditor<LuaScriptInspectorEditor>());
        DARMOK_TRY(addEditor<LuaScriptRunnerInspectorEditor>());
        DARMOK_TRY(addEditor<ForwardRendererInspectorEditor>());
        DARMOK_TRY(addEditor<DeferredRendererInspectorEditor>());
        DARMOK_TRY(addEditor<SkyboxRendererInspectorEditor>());
        DARMOK_TRY(addEditor<GridRendererInspectorEditor>());
        DARMOK_TRY(addEditor<ShadowRendererInspectorEditor>());
        DARMOK_TRY(addEditor<ShadowDebugRendererInspectorEditor>());
        DARMOK_TRY(addEditor<FrustumCullerInspectorEditor>());
        DARMOK_TRY(addEditor<OcclusionCullerInspectorEditor>());
        DARMOK_TRY(addEditor<CullingDebugRendererInspectorEditor>());
        DARMOK_TRY(addEditor<LightingRenderComponentInspectorEditor>());
        DARMOK_TRY(addEditor<FreelookControllerInspectorEditor>());
        DARMOK_TRY(addEditor<FrameAnimationUpdaterInspectorEditor>());
        return {};
    }

    expected<void, std::string> EditorInspectorView::init(const ConstSceneDefinitionWrapper& scene) noexcept
    {
		_sceneDef = scene;
        return {};
    }

    expected<void, std::string> EditorInspectorView::shutdown() noexcept
    {
        _sceneDef.reset();
        return _editors.shutdown();
    }

    ObjectEditorContainer& EditorInspectorView::getObjectEditorContainer() noexcept
    {
        return _editors;
    }

    const ObjectEditorContainer& EditorInspectorView::getObjectEditorContainer() const noexcept
    {
        return _editors;
    }

    void EditorInspectorView::selectObject(const SelectableObject& obj) noexcept
    {
        _selected = obj;
    }

    EntityId EditorInspectorView::getSelectedEntity() const noexcept
    {
        auto ptr = std::get_if<EntityId>(&_selected);
        return ptr == nullptr ? nullEntityId : *ptr;
    }

    bool EditorInspectorView::isSceneSelected() const noexcept
    {
        auto ptr = std::get_if<EntityId>(&_selected);
		return ptr != nullptr && *ptr == 0;
    }

    std::optional<std::filesystem::path> EditorInspectorView::getSelectedAssetPath() const noexcept
    {
        if (auto ptr = std::get_if<std::filesystem::path>(&_selected))
        {
            return *ptr;
        }
		return std::nullopt;
    }

    const std::string& EditorInspectorView::getWindowName() noexcept
    {
        return _windowName;
    }

    EditorInspectorView::RenderResult EditorInspectorView::renderEntity(EntityId entityId) noexcept
    {
        if (!_sceneDef)
        {
            return unexpected<std::string>{ "inspector view not initialized" };
        }
        bool changed = false;
        int i = 0;
        for(auto& compRef : _sceneDef->getComponents(entityId))
        {
            ImGui::PushID(i);            
            auto comp = compRef.get(); // component copy on purpose since the editor may modify it
            auto result = _editors.render(comp, {.parentId = entityId, .withTitle = true});
            ImGui::PopID();
            if (!result)
            {
                ImguiUtils::drawProtobufError(comp, result.error());
            }
            else if (*result)
            {
                changed = true;
            }
            ++i;
        }
        return changed;
    }

    EditorInspectorView::RenderResult EditorInspectorView::renderAsset(const std::filesystem::path& path) noexcept
    {
        if (!_sceneDef)
        {
            return unexpected<std::string>{ "inspector view not initialized" };
        }
        auto assetRef = _sceneDef->getAsset(path);
        if(!assetRef)
        {
            return {};
		}
        auto asset = *assetRef; // copy asset on purpose since the editor may modify it
        return _editors.render(asset, {.parentId = path, .withTitle = true});
    }

    EditorInspectorView::RenderResult EditorInspectorView::render() noexcept
    {
        if (!_sceneDef)
        {
            return unexpected<std::string>{ "inspector view not initialized" };
        }
		RenderResult result = false;
        if (ImGui::Begin(_windowName.c_str()))
        {
            if (auto selectedPath = getSelectedAssetPath())
            {
                result = renderAsset(*selectedPath);
            }
            else
            {
                auto entity = getSelectedEntity();
                if (entity != nullEntityId)
                {
                    result = renderEntity(entity);
                }
                else 
                {
                    auto sceneDef = _sceneDef->getDefinition();  // copy scene on purpose since the editor may modify it
                    result = _editors.render(sceneDef, {.withTitle = true});
                }
            }
        }
        ImGui::End();

        return result;
    }
}
