#include <darmok-editor/components/mesh.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/assimp.hpp>
#include <darmok/mesh_assimp.hpp>
#include <darmok/shape.hpp>

#include <imgui.h>
#include <assimp/scene.h>

namespace darmok::editor
{
    MeshFileInput::MeshFileInput(const std::string& label) noexcept
        : SceneFileInput(label), _meshIndex{0}
    {
    }

    expected<bool, std::string> MeshFileInput::draw(EditorApp& app) noexcept
    {
        auto sceneResult = SceneFileInput::draw(app);
        if(!sceneResult)
        {
            return unexpected{std::move(sceneResult).error()};
        }
        auto changed = sceneResult.value();
        if(!scene)
        {
            return changed;
        }

        std::vector<std::string> meshNames;
        meshNames.reserve(scene->mNumMeshes);

        for(size_t i = 0; i < scene->mNumMeshes; i++)
        {
            auto& name = scene->mMeshes[i]->mName;
            meshNames.push_back(convert<std::string>(name));
        }

        if(ImguiUtils::drawListCombo("Mesh Name", _meshIndex, meshNames))
        {
            changed = true;
        }
        if(_meshIndex < 0 || _meshIndex >= meshNames.size())
        {
            return unexpected{"invalid mesh index"};
        }
        auto& meshName = meshNames[_meshIndex];

        for(size_t i = 0; i < scene->mNumMeshes; i++)
        {
            auto& m = scene->mMeshes[i];
            if(convert<std::string_view>(m->mName) == meshName)
            {
                mesh = m;
                return true;
            }
        }
        return unexpected{"selected mesh not found in scene"};
    }



    enum class MeshSourceValueType
    {
        Cube,
        Sphere,
        Capsule,
        Rectangle,
        Cone,
        Cylinder,
        Data,
    };

    std::string MeshSourceInspectorEditor::getTitle() const noexcept
    {
        return "Mesh Source";
    }

    MeshSourceInspectorEditor::RenderResult MeshSourceInspectorEditor::renderType(Mesh::Source& src) noexcept
    {
        auto changed = false;

        if (ImguiUtils::drawProtobufInput("Name", "name", src))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufEnumInput("Mesh Type", "type", src))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("32-bit Indices", "index32", src))
        {
            changed = true;
        }

        MeshSourceValueType type = MeshSourceValueType::Data;
        if (src.has_capsule())
        {
            type = MeshSourceValueType::Capsule;
        }
        else if (src.has_cube())
        {
            type = MeshSourceValueType::Cube;
        }
        else if (src.has_sphere())
        {
            type = MeshSourceValueType::Sphere;
        }
        else if (src.has_rectangle())
        {
            type = MeshSourceValueType::Rectangle;
        }
        else if (src.has_cone())
        {
            type = MeshSourceValueType::Cone;
        }
        else if (src.has_cylinder())
        {
            type = MeshSourceValueType::Cylinder;
        }
        else if (src.has_data())
        {
            type = MeshSourceValueType::Data;
        }
        if (ImguiUtils::drawEnumCombo("Type", type))
        {
            changed = true;
        }
		RenderResult result;
        if (type == MeshSourceValueType::Sphere)
        {
			result = renderSphere(src);
        }
        else if (type == MeshSourceValueType::Cube)
        {
            result = renderCube(src);
        }
        else if (type == MeshSourceValueType::Capsule)
        {
            result = renderCapsule(src);
        }
        else if (type == MeshSourceValueType::Rectangle)
        {
            result = renderRectangle(src);
        }
        else if (type == MeshSourceValueType::Cone)
        {
            result = renderCone(src);
        }
        else if (type == MeshSourceValueType::Cylinder)
        {
            result = renderCylinder(src);
        }
        else if (type == MeshSourceValueType::Data)
        {
            result = renderData(src);
        }
        if (!result)
        {
            return result;
        }
        changed |= *result;
        return changed;
    }

    MeshSourceInspectorEditor::RenderResult MeshSourceInspectorEditor::renderData(Mesh::Source& src) noexcept
    {
        auto create = !src.has_data();
        auto& dataSrc = *src.mutable_data();

        auto meshResult = _meshInput.draw(getApp());
        if (!meshResult)
        {
            return unexpected{ std::move(meshResult).error() };
        }
        auto changed = meshResult.value();
        if (!_meshInput.mesh)
        {
            return changed;
        }
        if (changed)
        {
            AssimpMeshSourceConverter converter{ *_meshInput.mesh, dataSrc };
            auto convertResult = converter();
            if (!convertResult)
            {
                return unexpected{ std::move(convertResult).error() };
            }
        }
        
        if (dataSrc.vertices_size() > 0)
        {
            auto desc = StringUtils::format("{} vertices, {} indices, {} bones",
                dataSrc.vertices_size(),
                dataSrc.indices_size(),
                dataSrc.bones_size());
            ImGui::Text("%s", desc.c_str());
        }

		return changed;
    }

    MeshSourceInspectorEditor::RenderResult MeshSourceInspectorEditor::renderSphere(Mesh::Source& src) noexcept
    {
        auto create = !src.has_sphere();
        auto& sphereSrc = *src.mutable_sphere();
        auto& sphere = *sphereSrc.mutable_shape();
		auto changed = false;
        if (create)
        {
            sphereSrc.set_lod(32);
            sphere = Sphere::createDefinition();
        }
        if (ImguiUtils::beginFrame("Sphere"))
        {
            auto result = renderChild(sphere);
            if (!result)
            {
                return result;
            }
            if (*result)
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Level of Detail", "lod", sphereSrc))
            {
                changed = true;
            }
        }
        ImguiUtils::endFrame();


        return changed;
    }

    MeshSourceInspectorEditor::RenderResult MeshSourceInspectorEditor::renderCube(Mesh::Source& src) noexcept
    {
        auto changed = false;
        auto create = !src.has_cube();
        auto& cubeSrc = *src.mutable_cube();
        auto& cube = *cubeSrc.mutable_shape();
        if (create)
        {
            cube = Cube::createDefinition();
        }
        if (ImguiUtils::beginFrame("Cube"))
        {
            auto result = renderChild(cube);
            if (!result)
            {
                return result;
            }
            if (*result)
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Fill Type", "type", cubeSrc))
            {
                changed = true;
            }
        }
        ImguiUtils::endFrame();

        return changed;
    }

    MeshSourceInspectorEditor::RenderResult MeshSourceInspectorEditor::renderCapsule(Mesh::Source& src) noexcept
    {
        auto create = !src.has_capsule();
        auto& capSrc = *src.mutable_capsule();
        auto& capsule = *capSrc.mutable_shape();
        if (create)
        {
            capSrc.set_lod(32);
            capsule = Capsule::createDefinition();
        }
        auto changed = false;
        if (ImguiUtils::beginFrame("Capsule"))
        {
            auto result = renderChild(capsule);
            if (!result)
            {
                return result;
            }
            if (*result)
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Level of Detail", "lod", capSrc))
            {
                changed = true;
            }
        }
        ImguiUtils::endFrame();

        return changed;
    }

    MeshSourceInspectorEditor::RenderResult MeshSourceInspectorEditor::renderRectangle(Mesh::Source& src) noexcept
    {
        auto create = !src.has_rectangle();
        auto& rectSrc = *src.mutable_rectangle();
        auto& rect = *rectSrc.mutable_shape();
        if (create)
        {
            rect = Rectangle::createDefinition();
        }
        auto changed = false;
        if (ImguiUtils::beginFrame("Rectangle"))
        {
            auto result = renderChild(rect);
            if (!result)
            {
                return result;
            }
            if (*result)
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Fill Type", "type", rectSrc))
            {
                changed = true;
            }
        }
        ImguiUtils::endFrame();

        return changed;
    }

    MeshSourceInspectorEditor::RenderResult MeshSourceInspectorEditor::renderCone(Mesh::Source& src) noexcept
    {
        auto create = !src.has_cone();
        auto& coneSrc = *src.mutable_cone();
        auto& cone = *coneSrc.mutable_shape();
        auto changed = false;
        if (create)
        {
            coneSrc.set_lod(32);
            cone = Cone::createDefinition();
        }
        if (ImguiUtils::beginFrame("Cone"))
        {
            auto result = renderChild(cone);
            if (!result)
            {
                return result;
            }
            if (*result)
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Level of Detail", "lod", coneSrc))
            {
                changed = true;
            }
        }
        ImguiUtils::endFrame();

        return changed;
    }

    MeshSourceInspectorEditor::RenderResult MeshSourceInspectorEditor::renderCylinder(Mesh::Source& src) noexcept
    {
        auto create = !src.has_cylinder();
        auto& cylinderSrc = *src.mutable_cylinder();
        auto& cylinder = *cylinderSrc.mutable_shape();
        auto changed = false;
        if (create)
        {
            cylinderSrc.set_lod(32);
            cylinder = Cylinder::createDefinition();
        }
        if (ImguiUtils::beginFrame("Cylinder"))
        {
            auto result = renderChild(cylinder);
            if (!result)
            {
                return result;
            }
            if (*result)
            {
                changed = true;
            }
            if (ImguiUtils::drawProtobufInput("Level of Detail", "lod", cylinderSrc))
            {
                changed = true;
            }
        }
        ImguiUtils::endFrame();

        return changed;
    }


    std::string MeshDefinitionInspectorEditor::getTitle() const noexcept
    {
        return "Mesh";
    }

    std::expected<Mesh::Definition, std::string> MeshDefinitionInspectorEditor::loadDefinition() const noexcept
    {
        if (_vertexLayout.getStride() == 0)
        {
            return unexpected{"no vertex layout"};
        }
        if (!_meshInput.mesh)
        {
            return unexpected{"no input"};
        }
        AssimpMeshSourceConverter::Definition src;
        AssimpMeshSourceConverter converter{*_meshInput.mesh, src};
        auto convertResult = converter();
        if(!convertResult)
        {
            return unexpected{std::move(convertResult).error()};
        }

        MeshConfig const config{.index32 = _index32};
        return MeshData{src}.createDefinition(_vertexLayout, config);
    }

    MeshDefinitionInspectorEditor::RenderResult MeshDefinitionInspectorEditor::renderType(Mesh::Definition& def) noexcept
    {
        auto meshResult = _meshInput.draw(getApp());
        if(!meshResult)
        {
            return unexpected{std::move(meshResult).error()};
        }
        auto changed = meshResult.value();

        if(changed)
        {
            auto loadResult = loadDefinition();
            if (!loadResult)
            {
                return unexpected{std::move(loadResult).error()}; 
            }
        }

        auto progResult = ImguiUtils::drawProgramReferenceInput("Program", _progRef);
        if(progResult == ReferenceInputAction::Changed)
        {
            changed = true;
            auto result = _progRef.getVertexLayout(getApp().getAssets().getProgramLoader());
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            _vertexLayout = std::move(result).value();
        }

        if(!def.vertices().empty())
        {
            auto stride = ConstVertexLayoutWrapper{def.vertex_layout()}.getBgfx().getStride();
            auto vertNum = def.vertices().size() / stride;
            auto idxSize = def.indices().size() / (def.index32() ? 4 : 2);
            auto desc = StringUtils::format("{} vertices, {} indices",
                                            vertNum,
                                            idxSize);
            ImGui::Text("%s", desc.c_str());
        }

        return changed;
    }

    MeshAssetReferenceUpdater::MeshAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept
        : EditorAssetReferenceUpdater{ scene, std::vector<IdType>{ protobuf::getTypeId<protobuf::Mesh>(), protobuf::getTypeId<protobuf::MeshSource>() } }
    {
    }

    void MeshAssetReferenceUpdater::updateReferences(const std::string& oldStr, const std::string& newStr) noexcept
    {
        auto& scene = getScene();
        for(auto& [entity, r] : scene.getTypeComponents<protobuf::Renderable>())
        {
            if(r.mesh_path() == oldStr)
            {
                r.set_mesh_path(newStr);
                scene.setComponent(entity, r);
            }
        }
    }
}
