#include <darmok-editor/components/light.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/light.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/scene.hpp>
#include <darmok/shape.hpp>
#include <darmok/mesh.hpp>
#include <darmok/color.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

namespace darmok::editor
{
    namespace LightEditorUtils
    {
        static const std::vector<std::string> shadowTypeLabels =
        {
            "No Shadows",
            "Hard Shadows",
            "Soft Shadows"
        };;
    };

    expected<void, std::string> LightEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if (section == MainMenuSection::AddEntityComponent)
        {
            if(ImGui::BeginMenu("Light"))
            {
                DARMOK_TRY(_app->drawEntityComponentMenu("Point Light", PointLight::createDefinition()));
                DARMOK_TRY(_app->drawEntityComponentMenu("Directional Light", DirectionalLight::createDefinition()));
                DARMOK_TRY(_app->drawEntityComponentMenu("Spot Light", SpotLight::createDefinition()));
                DARMOK_TRY(_app->drawEntityComponentMenu("Ambient Light", AmbientLight::createDefinition()));
                ImGui::EndMenu();
            }
        }

        return {};
    }

    expected<void, std::string> LightEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;

        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<PointLightInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<DirectionalLightInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<SpotLightInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<AmbientLightInspectorEditor>());

        app.getProject().getEntityComponentUpdater()
            .addDelegate<PointLight>()
            .addDelegate<DirectionalLight>()
            .addDelegate<SpotLight>()
            .addDelegate<AmbientLight>();

        return {};
    }

    expected<void, std::string> LightEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

    std::string PointLightInspectorEditor::getTitle() const noexcept
    {
		return "Point Light";
    }

    PointLightInspectorEditor::RenderResult PointLightInspectorEditor::renderType(PointLight::Definition& light) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Intensity", "intensity", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Range", "range", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Color", "color", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufEnumInput("Shadow", "shadow_type", light, LightEditorUtils::shadowTypeLabels))
        {
            changed = true;
        }
        return changed;
    }

    std::string DirectionalLightInspectorEditor::getTitle() const noexcept
    {
        return "Directional Light";
    }

    DirectionalLightInspectorEditor::RenderResult DirectionalLightInspectorEditor::renderType(DirectionalLight::Definition& light) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Intensity", "intensity", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Color", "color", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufEnumInput("Shadow", "shadow_type", light, LightEditorUtils::shadowTypeLabels))
        {
            changed = true;
        }
        return changed;
    }

    std::string SpotLightInspectorEditor::getTitle() const noexcept
    {
        return "Spot Light";
    }

    SpotLightInspectorEditor::RenderResult SpotLightInspectorEditor::renderType(SpotLight::Definition& light) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Intensity", "intensity", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Range", "range", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Inner Cone Angle", "inner_cone_angle", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Cone Angle", "cone_angle", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Color", "color", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufEnumInput("Shadow", "shadow_type", light, LightEditorUtils::shadowTypeLabels))
        {
            changed = true;
        }
        return changed;
    }

    std::string AmbientLightInspectorEditor::getTitle() const noexcept
    {
        return "Ambient Light";
    }

    AmbientLightInspectorEditor::RenderResult AmbientLightInspectorEditor::renderType(AmbientLight::Definition& light) noexcept
    {
        auto changed = false;
        if (ImguiUtils::drawProtobufInput("Intensity", "intensity", light))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Color", "color", light))
        {
            changed = true;
        }
        return changed;
    }

    expected<void, std::string> LightGizmo::init(Camera& cam, Scene& scene, ISceneGizmoDelegate& delegate) noexcept
    {
        _scene = scene;
        _delegate = delegate;
        return {};
    }

    expected<void, std::string> LightGizmo::shutdown() noexcept
    {
        _scene.reset();
        _delegate.reset();
        return {};
    }

    expected<void, std::string> LightGizmo::renderMeshData(Entity entity, const MeshData& data, const Color& color, const glm::mat4& transform) noexcept
    {
        auto layout = _delegate->getGizmoVertexLayout();
        if (layout.getStride() == 0)
        {
            return unexpected<std::string>{"empty vertex layout"};
        }
        auto meshResult = data.createMesh(layout, { .type = Mesh::Definition::Transient });
        if (!meshResult)
        {
            return unexpected{ std::move(meshResult).error() };
        }
        return _delegate->renderMesh(entity, meshResult.value(), color, Material::Definition::Line, transform);
    }

    expected<void, std::string> LightGizmo::render(bgfx::ViewId viewId, bgfx::Encoder& encoder) noexcept
    {
        if (!_delegate)
        {
            return unexpected<std::string>{"delegate not initialized"};
        }
        if (!_scene)
        {
            return unexpected<std::string>{"scene not initialized"};
        }
        auto entity = _delegate->getSelectedEntity();
        static constexpr unsigned int lod = 16;
        static const glm::mat4 identity{ 1.F };

        if (auto point = _scene->getComponent<PointLight>(entity))
        {
            auto color = Color{ point->getColor(), 255 };
            return renderMeshData(entity, MeshData{ Sphere{ point->getRange() }, lod, Mesh::Definition::FillOutline }, color, identity);
        }
        if (auto spot = _scene->getComponent<SpotLight>(entity))
        {
            auto color = Color{ spot->getColor(), 255 };
            auto range = spot->getRange();
            auto toLocal = [range](float angle)
            {
                auto radius = range * std::tan(angle);
                auto trans = glm::translate(glm::mat4{ 1.F }, glm::vec3{ 0, 0, range * 0.5F });
                trans = glm::rotate(trans, -glm::half_pi<float>(), glm::vec3{ 1, 0, 0 });
                return std::pair{ Cone{ range, radius }, trans };
            };
            auto [outer, outerTrans] = toLocal(spot->getConeAngle());
            DARMOK_TRY(renderMeshData(entity, MeshData{ outer, lod, Mesh::Definition::FillOutline }, color, outerTrans));
            if (spot->getInnerConeAngle() > 0.F)
            {
                auto [inner, innerTrans] = toLocal(spot->getInnerConeAngle());
                auto innerColor = color;
                innerColor.a = 128;
                DARMOK_TRY(renderMeshData(entity, MeshData{ inner, lod, Mesh::Definition::FillOutline }, innerColor, innerTrans));
            }
            return {};
        }
        if (auto dir = _scene->getComponent<DirectionalLight>(entity))
        {
            auto color = Color{ dir->getColor(), 255 };
            static constexpr float length = 2.F;
            static constexpr float headLength = 0.4F;
            static constexpr float headRadius = 0.15F;
            const glm::vec3 tip{ 0, 0, length };
            MeshData arrow{ Line{ glm::vec3{0}, tip } };
            for (auto offset : { glm::vec3{ headRadius, 0, 0 }, glm::vec3{ -headRadius, 0, 0 }, glm::vec3{ 0, headRadius, 0 }, glm::vec3{ 0, -headRadius, 0 } })
            {
                arrow += MeshData{ Line{ tip, tip + offset - glm::vec3{ 0, 0, headLength } } };
            }
            return renderMeshData(entity, arrow, color, identity);
        }
        return {};
    }
}
