#include <darmok-editor/components/mesh.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/assimp.hpp>
#include <darmok/mesh_assimp.hpp>
#include <darmok/shape.hpp>

#include <darmok/color.hpp>
#include <darmok/mesh.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/program.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/scene.hpp>
#include <darmok/transform.hpp>

#include <imgui.h>
#include <assimp/scene.h>

namespace darmok::editor
{
    expected<void, std::string> MeshEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if (section == MainMenuSection::AddAsset)
        {
            DARMOK_TRY(_app->drawAssetComponentMenu("Mesh", Mesh::createSource()));
        }
        return {};
    }

    expected<void, std::string> MeshEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;

        app.getProject().getAssetUpdater()
            .addType<Mesh>()
            .addType<Mesh, Mesh::Source>();

        auto& inspector = app.getInspectorView();

        DARMOK_TRY(inspector.addEditor<MeshSourceInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<MeshDefinitionInspectorEditor>());

        return {};
    }

    expected<void, std::string> MeshEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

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

    MeshPreview::MeshPreview(const glm::uvec2& size) noexcept
        : ScenePreview{"Mesh Preview", size}
    {
    }

    expected<void, std::string> MeshPreview::shutdown() noexcept
    {
        clear();
        return ScenePreview::shutdown();
    }

    expected<void, std::string> MeshPreview::setMesh(std::shared_ptr<Mesh> mesh, const BoundingBox& bounds) noexcept
    {
        if (!mesh)
        {
            clear();
            return {};
        }
        DARMOK_TRY(ensureScene());
        auto& scene = getScene();
        _mesh = std::move(mesh);
        if (_meshEntity == entt::null)
        {
            _meshEntity = scene.createEntity();
            scene.addComponent<Transform>(_meshEntity).setName("Mesh Preview");
            scene.addComponent<Renderable>(_meshEntity, _mesh, Colors::white());
        }
        else if (auto renderable = scene.getComponent<Renderable>(_meshEntity))
        {
            renderable->setMesh(_mesh);
        }
        setBounds(bounds);
        setActive(true);
        return {};
    }

    expected<void, std::string> MeshPreview::setSource(const Mesh::Source& src) noexcept
    {
        auto hash = protobuf::getHash(src);
        if (_hash != hash)
        {
            _result = loadSource(src);
            _hash = hash;
        }
        return _result;
    }

    expected<void, std::string> MeshPreview::setDefinition(const Mesh::Definition& def) noexcept
    {
        auto hash = protobuf::getHash(def);
        if (_hash != hash)
        {
            _result = loadDefinition(def);
            _hash = hash;
        }
        return _result;
    }

    expected<void, std::string> MeshPreview::loadSource(const Mesh::Source& src) noexcept
    {
        bgfx::VertexLayout layout;
        if (src.has_vertex_layout())
        {
            layout = ConstVertexLayoutWrapper{ src.vertex_layout() }.getBgfx();
        }
        else
        {
            DARMOK_TRY_VALUE(layout, StandardProgramLoader::loadDefaultVertexLayout());
        }
        MeshConfig const config{ .index32 = src.index32() };
        std::shared_ptr<Mesh> mesh;
        DARMOK_TRY_VALUE(mesh, MeshData{ src }.createSharedMesh(layout, config));
        return setMesh(std::move(mesh), ConstMeshSourceWrapper{ src }.getBoundingBox());
    }

    expected<void, std::string> MeshPreview::loadDefinition(const Mesh::Definition& def) noexcept
    {
        auto result = Mesh::load(def);
        if (!result)
        {
            return unexpected{ std::move(result).error() };
        }
        return setMesh(std::make_shared<Mesh>(std::move(*result)), ConstMeshDefinitionWrapper{ def }.getBoundingBox());
    }

    void MeshPreview::clear() noexcept
    {
        _hash.reset();
        _result = {};
        _mesh.reset();
        if (hasScene() && _meshEntity != entt::null)
        {
            getScene().destroyEntity(_meshEntity);
        }
        _meshEntity = entt::null;
        setActive(false);
    }

    bool MeshPreview::hasMesh() const noexcept
    {
        return _mesh != nullptr;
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

    expected<void, std::string> MeshSourceInspectorEditor::init(EditorApp& app, ObjectEditorContainer& container) noexcept
    {
        DARMOK_TRY(AssetObjectEditor::init(app, container));
        return _preview.init(app);
    }

    expected<void, std::string> MeshSourceInspectorEditor::shutdown() noexcept
    {
        auto result = _preview.shutdown();
        auto baseResult = AssetObjectEditor::shutdown();
        if (!result)
        {
            return result;
        }
        return baseResult;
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

        if (auto previewResult = _preview.setSource(src); !previewResult)
        {
            ImGui::TextWrapped("No preview: %s", previewResult.error().c_str());
        }
        else if (auto drawResult = _preview.draw(); !drawResult)
        {
            ImGui::TextWrapped("Preview failed: %s", drawResult.error().c_str());
        }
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

    expected<void, std::string> MeshDefinitionInspectorEditor::init(EditorApp& app, ObjectEditorContainer& container) noexcept
    {
        DARMOK_TRY(AssetObjectEditor::init(app, container));
        return _preview.init(app);
    }

    expected<void, std::string> MeshDefinitionInspectorEditor::shutdown() noexcept
    {
        auto result = _preview.shutdown();
        auto baseResult = AssetObjectEditor::shutdown();
        if (!result)
        {
            return result;
        }
        return baseResult;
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

            if (auto previewResult = _preview.setDefinition(def); !previewResult)
            {
                ImGui::TextWrapped("No preview: %s", previewResult.error().c_str());
            }
            else if (auto drawResult = _preview.draw(); !drawResult)
            {
                ImGui::TextWrapped("Preview failed: %s", drawResult.error().c_str());
            }
        }

        return changed;
    }
}
