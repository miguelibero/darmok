#include <darmok-editor/components/camera.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/program.hpp>
#include <darmok/texture.hpp>
#include <darmok/transform.hpp>

#include <imgui.h>
#include <imgui_stdlib.h>
#include <array>

namespace darmok::editor
{
    namespace CameraEditorUtils
    {
        bool drawOptionalProgramInput(IObjectEditorDelegate& app, const char* label, const char* fieldName, google::protobuf::Message& msg) noexcept
        {
            auto dragType = app.getAssetDragType<Program::Source>().value_or("");
            auto result = ImguiUtils::drawProtobufAssetReferenceInput(label, fieldName, msg, dragType.c_str());
            if (result != ReferenceInputAction::Changed)
            {
                return false;
            }
            auto field = msg.GetDescriptor()->FindFieldByName(fieldName);
            if (field && msg.GetReflection()->GetString(msg, field).empty())
            {
                msg.GetReflection()->ClearField(&msg, field);
            }
            return true;
        }

        bool drawGridConfig(protobuf::GridRenderer::Config& config) noexcept
        {
            auto changed = false;
            if (ImguiUtils::drawProtobufInput("Separation", "separation", config))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Color", "color", config))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Width", "width", config))
            {
                changed = true;
            }
            return changed;
        }
    }

    expected<void, std::string> CameraEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if(section == MainMenuSection::AddEntityComponent)
        {
            DARMOK_TRY(_app->drawEntityComponentMenu("Camera", Camera::createDefinition()));
        }
        if (section == MainMenuSection::AddCameraComponent)
        {
            if(auto menu = ImguiUtils::beginMenu("Renderer"))
            {
                DARMOK_TRY(_app->drawCameraComponentMenu("Forward", ForwardRenderer::createDefinition()));
                DARMOK_TRY(_app->drawCameraComponentMenu("Deferred", DeferredRenderer::createDefinition()));
                DARMOK_TRY(_app->drawCameraComponentMenu("Skybox", SkyboxRenderer::createDefinition()));
                DARMOK_TRY(_app->drawCameraComponentMenu("Shadow", ShadowRenderer::createDefinition()));
            }
            if(auto menu = ImguiUtils::beginMenu("Culling"))
            {
                DARMOK_TRY(_app->drawCameraComponentMenu("Frustum Culler", FrustumCuller::createDefinition()));
                DARMOK_TRY(_app->drawCameraComponentMenu("Occlusion Culler", OcclusionCuller::createDefinition()));
            }
            if(auto menu = ImguiUtils::beginMenu("Debug"))
            {
                DARMOK_TRY(_app->drawCameraComponentMenu("Culling Debug", CullingDebugRenderer::createDefinition()));
                DARMOK_TRY(_app->drawCameraComponentMenu("Shadow Debug", ShadowDebugRenderer::createDefinition()));
                DARMOK_TRY(_app->drawCameraComponentMenu("Grid", GridRenderer::createDefinition()));
            }
            DARMOK_TRY(_app->drawCameraComponentMenu("Lighting", LightingRenderComponent::createDefinition()));
        }
        return {};
    }

    expected<void, std::string> CameraEditorAppComponent::renderContextMenu(EntityId entityId) noexcept
    {
        if (!_app)
        {
            return unexpected{ "not initialized" };
        }
        auto& proj = _app->getProject();
        auto editorCam = proj.getCamera();
        auto entity = proj.getComponentLoadContext().getEntity(entityId);
        auto& scene = _app->getScene();
        auto cam = scene.getComponent<Camera>(entity);
        auto editorTrans = editorCam ? editorCam->getTransform() : OptionalRef<Transform>{};
        if (!cam || !editorTrans)
        {
            return {};
        }
        auto trans = scene.getComponent<Transform>(entity);
        if (ImGui::MenuItem("Align View to Selected"))
        {
            DARMOK_TRY(editorCam->load(cam->getDefinition()));
            if (trans)
            {
                Transform world{ trans->getWorldMatrix() };
                world.setName(editorTrans->getName()).setScale(editorTrans->getScale());
                *editorTrans = world;
            }
        }
        if (ImGui::MenuItem("Align with View"))
        {
            auto& sceneDef = _app->getSceneDefinition();
            auto def = sceneDef.getComponent<Transform::Definition>(entityId);
            if (!def)
            {
                return {};
            }
            auto mat = editorTrans->getWorldMatrix();
            if (auto parent = trans ? trans->getParent() : OptionalRef<Transform>{})
            {
                mat = parent->getWorldInverse() * mat;
            }
            auto viewDef = Transform{ mat }.getDefinition();
            *def->mutable_position() = viewDef.position();
            *def->mutable_rotation() = viewDef.rotation();
            if (!sceneDef.setEntityComponent(entityId, *def))
            {
                return unexpected{ "failed to update entity transform" };
            }
        }
        return {};
    }

    expected<void, std::string> CameraEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;

        static const std::unordered_set<IdType> progTypeIds{protobuf::getTypeId<protobuf::ProgramSource>(), protobuf::getTypeId<protobuf::Program>()};
        static const std::unordered_set<IdType> texTypeIds{protobuf::getTypeId<protobuf::TextureSource>(), protobuf::getTypeId<protobuf::Texture>()};

        app.getProject().getAssetReferenceUpdater()
            .addTypeField<protobuf::SkyboxRenderer>(SceneElementType::CameraComponent, progTypeIds, "program_path")
            .addTypeField<protobuf::SkyboxRenderer>(SceneElementType::CameraComponent, texTypeIds, "texture_path")
            .addTypeField<protobuf::DeferredRenderer>(SceneElementType::CameraComponent, progTypeIds, "geo_program_path")
            .addTypeField<protobuf::DeferredRenderer>(SceneElementType::CameraComponent, progTypeIds, "light_program_path")
            .addTypeField<protobuf::DeferredRenderer>(SceneElementType::CameraComponent, progTypeIds, "trans_program_path");

        app.getProject().getEntityComponentUpdater()
            .addType<Camera>();

        app.getProject().getCameraComponentUpdater()
            .addType<ForwardRenderer>()
            .addType<DeferredRenderer>()
            .addType<SkyboxRenderer>()
            .addType<GridRenderer>()
            .addType<ShadowRenderer>()
            .addType<FrustumCuller>()
            .addType<OcclusionCuller>()
            .addType<LightingRenderComponent>();

        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<CameraInspectorEditor>());

        DARMOK_TRY(inspector.addEditor<ForwardRendererInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<DeferredRendererInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<SkyboxRendererInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<GridRendererInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<ShadowRendererInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<FrustumCullerInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<OcclusionCullerInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<LightingRenderComponentInspectorEditor>());

#ifdef _DEBUG

        app.getProject().getCameraComponentUpdater()
            .addType<ShadowDebugRenderer>()
            .addType<CullingDebugRenderer>();

        DARMOK_TRY(inspector.addEditor<ShadowDebugRendererInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<CullingDebugRendererInspectorEditor>());
#endif

        return {};
    }

    expected<void, std::string> CameraEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

    std::string CameraInspectorEditor::getTitle() const noexcept
    {
        return "Camera";
    }

    CameraInspectorEditor::RenderResult CameraInspectorEditor::renderType(Camera::Definition& cam) noexcept
    {
        return renderCamera(cam, true);
    }

    CameraInspectorEditor::RenderResult CameraInspectorEditor::renderCamera(Camera::Definition& cam, bool withComponents) noexcept
    {
        static const std::array<std::string, 2> projOptions
        {
            "Perspective",
            "Orthographic"
        };

        auto changed = false;

        size_t currentProj = cam.has_ortho_center() ? 1 : 0;
        if (ImguiUtils::drawListCombo("Projection", currentProj, projOptions))
        {
            switch (currentProj)
            {
            case 0:
                cam.set_perspective_fovy(glm::radians(60.f));
                break;
            case 1:
                *cam.mutable_ortho_center() = convert<protobuf::Vec2>(glm::vec2{ 0.f });
                break;
            }
            changed = true;
        }
        if (auto frame = ImguiUtils::beginFrame("Projection Data"))
        {
            if (cam.has_perspective_fovy())
            {
                auto fovy = glm::degrees(cam.perspective_fovy());
                if (ImGui::SliderFloat("Field Of View", &fovy, 0.f, 360.f))
                {
                    changed = true;
                    cam.set_perspective_fovy(glm::radians(fovy));
                }
            }
            else if (cam.has_ortho_center())
            {
                if (ImguiUtils::drawProtobufInput("Center", "ortho_center", cam))
                {
                    changed = true;
                }
            }

            if (ImguiUtils::drawProtobufInput("Near Plane", "near", cam))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Far Plane", "far", cam))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Viewport", "viewport", cam))
            {
                changed = true;
            }
        }

        if (withComponents && cam.components_size() > 0)
        {
            if (auto frame = ImguiUtils::beginFrame("Components"))
            {
                for (auto& compRef : CameraDefinitionWrapper{ cam }.getComponents())
                {
                    auto& comp = compRef.get();
                    auto result = renderChildEditor(comp, { .withTitle = true });
                    if (!result)
                    {
                        ImguiUtils::drawProtobufError(comp, result.error());
                    }
                    else if (result.value())
                    {
                        changed = true;
                    }
                }
            }
        }

        return changed;
    }

    std::string ForwardRendererInspectorEditor::getTitle() const noexcept
    {
        return "Forward Renderer";
    }

    ForwardRendererInspectorEditor::RenderResult ForwardRendererInspectorEditor::renderType(ForwardRenderer::Definition& def) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("PBR", "pbr", def))
        {
            changed = true;
        }
        if (CameraEditorUtils::drawOptionalProgramInput(getDelegate(), "Program", "program_path", def))
        {
            changed = true;
        }
        return changed;
    }

    std::string DeferredRendererInspectorEditor::getTitle() const noexcept
    {
        return "Deferred Renderer";
    }

    DeferredRendererInspectorEditor::RenderResult DeferredRendererInspectorEditor::renderType(DeferredRenderer::Definition& def) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("PBR", "pbr", def))
        {
            changed = true;
        }
        if (CameraEditorUtils::drawOptionalProgramInput(getDelegate(), "Geometry Program", "geo_program_path", def))
        {
            changed = true;
        }
        if (CameraEditorUtils::drawOptionalProgramInput(getDelegate(), "Light Program", "light_program_path", def))
        {
            changed = true;
        }
        if (CameraEditorUtils::drawOptionalProgramInput(getDelegate(), "Transparent Program", "trans_program_path", def))
        {
            changed = true;
        }
        return changed;
    }

    std::string SkyboxRendererInspectorEditor::getTitle() const noexcept
    {
        return "Skybox Renderer";
    }

    SkyboxRendererInspectorEditor::RenderResult SkyboxRendererInspectorEditor::renderType(SkyboxRenderer::Definition& def) noexcept
    {
        auto changed = false;
        auto texDragType = getDelegate().getAssetDragType<Texture::Definition>().value_or("");
        auto result = ImguiUtils::drawProtobufAssetReferenceInput("Texture", "texture_path", def, texDragType.c_str());
        if (result == ReferenceInputAction::Changed)
        {
            changed = true;
        }
        if (CameraEditorUtils::drawOptionalProgramInput(getDelegate(), "Program", "program_path", def))
        {
            changed = true;
        }
        return changed;
    }

    std::string GridRendererInspectorEditor::getTitle() const noexcept
    {
        return "Grid Renderer";
    }

    GridRendererInspectorEditor::RenderResult GridRendererInspectorEditor::renderType(GridRenderer::Definition& def) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("X Axis Color", "x_color", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Z Axis Color", "z_color", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Axis Width", "axis_width", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Fade Start", "fade_start", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Fade End", "fade_end", def))
        {
            changed = true;
        }
        if (auto frame = ImguiUtils::beginFrame("Grid 1"))
        {
            if (CameraEditorUtils::drawGridConfig(*def.mutable_grid1()))
            {
                changed = true;
            }
        }
        if(auto frame = ImguiUtils::beginFrame("Grid 2"))
        {
            if (CameraEditorUtils::drawGridConfig(*def.mutable_grid2()))
            {
                changed = true;
            }
        }
        return changed;
    }

    std::string ShadowRendererInspectorEditor::getTitle() const noexcept
    {
        return "Shadow Renderer";
    }

    ShadowRendererInspectorEditor::RenderResult ShadowRendererInspectorEditor::renderType(ShadowRenderer::Definition& def) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Map Size", "map_size", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Cascade Amount", "cascade_amount", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Cascade Margin", "cascade_margin", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufEnumInput("Cascade Easing", "cascade_easing", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Max Pass Amount", "max_pass_amount", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Bias", "bias", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Normal Bias", "normal_bias", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Near Plane", "near_plane", def))
        {
            changed = true;
        }
        return changed;
    }

    std::string ShadowDebugRendererInspectorEditor::getTitle() const noexcept
    {
        return "Shadow Debug Renderer";
    }

    ShadowDebugRendererInspectorEditor::RenderResult ShadowDebugRendererInspectorEditor::renderType(ShadowDebugRenderer::Definition& def) noexcept
    {
        return false;
    }

    std::string FrustumCullerInspectorEditor::getTitle() const noexcept
    {
        return "Frustum Culler";
    }

    FrustumCullerInspectorEditor::RenderResult FrustumCullerInspectorEditor::renderType(FrustumCuller::Definition& def) noexcept
    {
        return false;
    }

    std::string OcclusionCullerInspectorEditor::getTitle() const noexcept
    {
        return "Occlusion Culler";
    }

    OcclusionCullerInspectorEditor::RenderResult OcclusionCullerInspectorEditor::renderType(OcclusionCuller::Definition& def) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Occluder Scale", "occluder_scale", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Grace Period", "grace_period", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Hide Delay", "hide_delay", def))
        {
            changed = true;
        }
        return changed;
    }

    std::string CullingDebugRendererInspectorEditor::getTitle() const noexcept
    {
        return "Culling Debug Renderer";
    }

    CullingDebugRendererInspectorEditor::RenderResult CullingDebugRendererInspectorEditor::renderType(CullingDebugRenderer::Definition& def) noexcept
    {
        return false;
    }

    std::string LightingRenderComponentInspectorEditor::getTitle() const noexcept
    {
        return "Lighting";
    }

    LightingRenderComponentInspectorEditor::RenderResult LightingRenderComponentInspectorEditor::renderType(LightingRenderComponent::Definition& def) noexcept
    {
        return false;
    }
}
