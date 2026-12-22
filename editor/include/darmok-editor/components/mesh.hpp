#pragma once

#include <darmok-editor/editor.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/components/scene.hpp>
#include <darmok/mesh.hpp>

#include <filesystem>
#include <vector>
#include <string>

struct aiMesh;

namespace darmok::editor
{
    struct MeshFileInput final : public SceneFileInput
    {
        OptionalRef<aiMesh> mesh;

        MeshFileInput(const std::string& label = "Load Mesh from file") noexcept;
        expected<bool, std::string> draw(EditorApp& app) noexcept;

      private:
        std::string _label;
        size_t _meshIndex = -1;
    };

    class MeshSourceInspectorEditor final : public AssetObjectEditor<Mesh, Mesh::Source>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Mesh::Source& src) noexcept override;
    private:
        MeshFileInput _meshInput;

        RenderResult renderData(Mesh::Source& src) noexcept;
        RenderResult renderSphere(Mesh::Source& src) noexcept;
        RenderResult renderCube(Mesh::Source& srce) noexcept;
        RenderResult renderCapsule(Mesh::Source& src) noexcept;
        RenderResult renderRectangle(Mesh::Source& src) noexcept;
        RenderResult renderCone(Mesh::Source& src) noexcept;
        RenderResult renderCylinder(Mesh::Source& src) noexcept;
    };

    class MeshDefinitionInspectorEditor final : public AssetObjectEditor<Mesh>
    {
      public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Mesh::Definition& def) noexcept override;

      private:
        MeshFileInput _meshInput;
        ProgramRef _progRef;
        bgfx::VertexLayout _vertexLayout;
        bool _index32 = false;

        std::expected<Mesh::Definition, std::string> loadDefinition() const noexcept;
    };

    class MeshAssetReferenceUpdater final : public EditorAssetReferenceUpdater
    {
    public:
        MeshAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept;
    protected:
        void updateReferences(const std::string& oldPath, const std::string& newPath) noexcept override;
    };
}
