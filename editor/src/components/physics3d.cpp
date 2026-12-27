#include <darmok-editor/components/physics3d.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>
#include <darmok/text_freetype.hpp>
#include <imgui_stdlib.h>

namespace darmok::editor
{
    expected<void, std::string> Physics3dEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;
        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<Physics3dShapeInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<Physics3dBodyInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<Physics3dCharacterControllerInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<Physics3dSystemInspectorEditor>());
#ifdef _DEBUG
        DARMOK_TRY(inspector.addEditor<Physics3dDebugRendererInspectorEditor>());
#endif
        DARMOK_TRY(app.getSceneView().addGizmo<Physics3dShapeGizmo>());

        app.getProject().getEntityComponentUpdater()
            .addDelegate<physics3d::PhysicsBody>()
            .addDelegate<physics3d::PhysicsBody, physics3d::PhysicsBody::CharacterDefinition>()
            .addDelegate<physics3d::CharacterController>();

        app.getProject().getSceneComponentUpdater()
            .addDelegate<physics3d::PhysicsSystem>();

#ifdef _DEBUG
        app.getProject().getCameraComponentUpdater()
            .addDelegate<physics3d::PhysicsDebugRenderer>();
#endif

        auto& assetRefUpdater = app.getProject().getAssetReferenceUpdater();
#ifdef _DEBUG
        assetRefUpdater.addFieldDelegate<physics3d::protobuf::PhysicsDebugRenderer, protobuf::FreetypeFont>(EditorSceneElementType::CameraComponent, "font_path");
#endif

        return {};
    }

    expected<void, std::string> Physics3dEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if(section == MainMenuSection::AddEntityComponent)
        {
            if(ImGui::BeginMenu("Physics3d"))
            {
                DARMOK_TRY(_app->drawEntityComponentMenu("Body", physics3d::PhysicsBody::createDefinition()));
                DARMOK_TRY(_app->drawEntityComponentMenu("Character", physics3d::PhysicsBody::createCharacterDefinition()));
                DARMOK_TRY(_app->drawEntityComponentMenu("Character Controller", physics3d::CharacterController::createDefinition()));
                ImGui::EndMenu();
            }
        }
        else if(section == MainMenuSection::AddSceneComponent)
        {
            DARMOK_TRY(_app->drawSceneComponentMenu("Physics3d System", physics3d::PhysicsSystem::createDefinition()));
        }
        else if(section == MainMenuSection::AddCameraComponent)
        {
#ifdef _DEBUG
            DARMOK_TRY(_app->drawCameraComponentMenu("Physics3d Debug", physics3d::PhysicsDebugRenderer::createDefinition()));
#endif
        }
        return {};
    }

    expected<void, std::string> Physics3dEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

    expected<void, std::string> Physics3dShapeGizmo::init(Camera& cam, Scene& scene, ISceneGizmoDelegate& delegate) noexcept
    {
        _scene = scene;
        _delegate = delegate;
        return {};
    }

    expected<void, std::string> Physics3dShapeGizmo::shutdown() noexcept
    {
        _scene.reset();
        _delegate.reset();
        return {};
    }

    expected<void, std::string> Physics3dShapeGizmo::render(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept
    {
        if(!_delegate)
        {
            return unexpected<std::string>{"delegate not initialized"};
        }
        auto layout = _delegate->getGizmoVertexLayout();
        if(layout.getStride() == 0)
        {
            return unexpected<std::string>{"empty vertex layout"};
        }
        using namespace physics3d;
        auto entity = _delegate->getSelectedEntity();
        std::optional<PhysicsShape> shape;
        if(auto body = _scene->getComponent<PhysicsBody>(entity))
        {
            shape = body->getShape();
        }
        if(auto ctrl = _scene->getComponent<CharacterController>(entity))
        {
            shape = ctrl->getShape();
        }
        if(!shape)
        {
            return {};
        }
        MeshData meshData;
        static constexpr unsigned int lod = 8;
        if(auto cube = std::get_if<Cube>(&*shape))
        {
            meshData = MeshData{*cube, Mesh::Definition::FillOutline};
        }
        else if(auto sphere = std::get_if<Sphere>(&*shape))
        {
            meshData = MeshData{*sphere, lod};
        }
        else if(auto capsule = std::get_if<Capsule>(&*shape))
        {
            meshData = MeshData{*capsule, lod};
        }
        else if(auto polygon = std::get_if<Polygon>(&*shape))
        {
            meshData = MeshData{*polygon};
        }
        else if(auto bbox = std::get_if<BoundingBox>(&*shape))
        {
            meshData = MeshData{*bbox, Mesh::Definition::FillOutline};
        }

        auto meshResult = meshData.createMesh(layout, {.type = Mesh::Definition::Transient});
        if(!meshResult)
        {
            return unexpected{std::move(meshResult).error()};
        }
        return _delegate->renderMesh(entity, meshResult.value(), Colors::red(), Material::Definition::Line);
    }

    std::string Physics3dShapeInspectorEditor::getTitle() const noexcept
    {
        return "Physics3d Shape";
    }
    
    Physics3dShapeInspectorEditor::RenderResult Physics3dShapeInspectorEditor::renderType(physics3d::PhysicsBody::ShapeDefinition& shape) noexcept
    {
        auto changed = false;

        Physics3dShapeType type = Physics3dShapeType::Sphere;
        if (shape.has_capsule())
        {
            type = Physics3dShapeType::Capsule;
        }
        else if (shape.has_cube())
        {
            type = Physics3dShapeType::Cube;
        }
        else if (shape.has_sphere())
        {
            type = Physics3dShapeType::Sphere;
        }
        else if (shape.has_polygon())
        {
            type = Physics3dShapeType::Polygon;
        }
        else if (shape.has_bounding_box())
        {
            type = Physics3dShapeType::BoundingBox;
        }
        if (ImguiUtils::drawEnumCombo("Type", type))
        {
            changed = true;
        }

        RenderResult result;
        if (type == Physics3dShapeType::Sphere)
        {
            result = renderSphere(shape);
        }
        else if (type == Physics3dShapeType::Cube)
        {
            result = renderCube(shape);
        }
        else if (type == Physics3dShapeType::Capsule)
        {
            result = renderCapsule(shape);
        }
        else if (type == Physics3dShapeType::Polygon)
        {
            result = renderPolygon(shape);
        }
        else if (type == Physics3dShapeType::BoundingBox)
        {
            result = renderBoundingBox(shape);
        }
        if (!result)
        {
            return result;
        }
        changed |= *result;
        return changed;
    }

    Physics3dShapeInspectorEditor::RenderResult Physics3dShapeInspectorEditor::renderCube(Object& shape) noexcept
    {
        auto create = !shape.has_cube();
        auto& cube = *shape.mutable_cube();
        auto changed = false;
        if (create)
        {
            cube = Cube::createDefinition();
        }
        return renderChild(cube);
    }

    Physics3dShapeInspectorEditor::RenderResult Physics3dShapeInspectorEditor::renderSphere(Object& shape) noexcept
    {
        auto create = !shape.has_sphere();
        auto& sphere = *shape.mutable_sphere();
        auto changed = false;
        if (create)
        {
            sphere = Sphere::createDefinition();
        }
        return renderChild(sphere);
    }

    Physics3dShapeInspectorEditor::RenderResult Physics3dShapeInspectorEditor::renderCapsule(Object& shape) noexcept
    {
        auto create = !shape.has_capsule();
        auto& capsule = *shape.mutable_capsule();
        auto changed = false;
        if (create)
        {
            capsule = Capsule::createDefinition();
        }
        return renderChild(capsule);
    }

    Physics3dShapeInspectorEditor::RenderResult Physics3dShapeInspectorEditor::renderPolygon(Object& shape) noexcept
    {
        auto create = !shape.has_polygon();
        auto& polygon = *shape.mutable_polygon();
        auto changed = false;
        if (create)
        {
            polygon = Polygon::createDefinition();
        }
        return renderChild(polygon);
    }

    Physics3dShapeInspectorEditor::RenderResult Physics3dShapeInspectorEditor::renderBoundingBox(Object& shape) noexcept
    {
        auto create = !shape.has_bounding_box();
        auto& bbox = *shape.mutable_bounding_box();
        auto changed = false;
        if (create)
        {
            bbox = BoundingBox::createDefinition();
        }
        return renderChild(bbox);
    }

    std::string Physics3dBodyInspectorEditor::getTitle() const noexcept
    {
        return "Physics3d Body";
    }

    Physics3dBodyInspectorEditor::RenderResult Physics3dBodyInspectorEditor::renderType(physics3d::PhysicsBody::Definition& def) noexcept
    {
        auto changed = false;
        auto result = renderChild(*def.mutable_shape(), {.withTitle = true});
        if (!result)
        {
            return result;
        }
        changed |= *result;
        if (ImguiUtils::drawProtobufInput("Motion", "motion", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Mass", "mass", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Inertia factor", "inertia_factor", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Friction", "friction", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Gravity Factor", "gravity_factor", def))
        {
            changed = true;
        }
		// TODO: Layer mask editor
        if (ImguiUtils::drawProtobufInput("Layer", "layer", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Trigger", "trigger", def))
        {
            changed = true;
        }
        return changed;
    }

    std::string Physics3dCharacterControllerInspectorEditor::getTitle() const noexcept
    {
        return "Physics3d Character Controller";
    }

    Physics3dCharacterControllerInspectorEditor::RenderResult Physics3dCharacterControllerInspectorEditor::renderType(physics3d::CharacterController::Definition& def) noexcept
    {
        auto changed = false;
        auto result = renderChild(*def.mutable_shape(), {.withTitle = true});
        if (!result)
        {
            return result;
        }
        changed |= *result;
        if (ImguiUtils::drawProtobufInput("Up", "up", def))
        {
            changed = true;
        }
        if (ImguiUtils::beginFrame("Supporting Plane"))
        {
            auto& plane = *def.mutable_supporting_plane();
            if (ImguiUtils::drawProtobufInput("Normal", "normal", plane))
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Distance", "distance", plane))
            {
                changed = true;
            }
        }
        ImguiUtils::endFrame();
        if (ImguiUtils::drawProtobufInput("Max Slope Angle", "max_slope_angle", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Layer", "layer", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Max Strength", "max_strength", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufEnumInput("Back Face Mode", "back_face_mode", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Padding", "padding", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Penetration Recovery Speed", "penetration_recovery_speed", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Predictive Contact Distance", "predictive_contact_distance", def))
        {
            changed = true;
        }
        return changed;
    }

    std::string Physics3dSystemInspectorEditor::getTitle() const noexcept
    {
        return "Physics3d System";
    }

    Physics3dSystemInspectorEditor::RenderResult Physics3dSystemInspectorEditor::renderType(physics3d::PhysicsSystem::Definition& def) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Max Bodies", "max_bodies", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Body Mutexes", "num_body_mutexes", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Max Body Pairs", "max_body_pairs", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Max Contact Constraints", "max_contact_constraints", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Fixed Delta Time", "fixed_delta_time", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Collision Steps", "collision_steps", def))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Gravity", "gravity", def))
        {
            changed = true;
        }

        if (ImguiUtils::beginFrame("Layers"))
        {
            auto& layers = *def.mutable_layers();
            std::optional<std::string> removeLayer;
            for (auto& [name, value] : layers)
            {
                ImGui::PushID(name.c_str());
                ImGui::Text("%s", name.c_str());
                ImGui::SameLine();
                if (ImGui::SmallButton("Remove"))
                {
                    removeLayer = name;
                }
                ImGui::PopID();
            }
            if (removeLayer)
            {
                layers.erase(*removeLayer);
                changed = true;
            }
            ImGui::InputText("New Layer", &_newLayerName);
            ImGui::SameLine();
            if (ImGui::SmallButton("Add") && !_newLayerName.empty() && !layers.contains(_newLayerName))
            {
                layers[_newLayerName] = static_cast<uint32_t>(layers.size());
                _newLayerName.clear();
                changed = true;
            }
        }
        ImguiUtils::endFrame();
        return changed;
    }

#ifdef _DEBUG
    std::string Physics3dDebugRendererInspectorEditor::getTitle() const noexcept
    {
        return "Physics3d Debug Renderer";
    }

    Physics3dDebugRendererInspectorEditor::RenderResult Physics3dDebugRendererInspectorEditor::renderType(physics3d::PhysicsDebugRenderer::Definition& def) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawInputEvents("Enable Events", *def.mutable_enable_events()))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Mesh Batch Size", "mesh_batch_size", def))
        {
            changed = true;
        }
        auto fontDragType = getApp().getAssetDragType<protobuf::FreetypeFont>().value_or("");
        auto result = ImguiUtils::drawProtobufAssetReferenceInput("Font", "font_path", def, fontDragType.c_str());
        if (result == ReferenceInputAction::Changed)
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufSliderInput("Alpha", "alpha", def, 0.0, 1.0))
        {
            changed = true;
        }
        return changed;
    }
#endif
}
