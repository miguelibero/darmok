#pragma once

#include <darmok-editor/app.hpp>
#include <darmok-editor/editor.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/components/scene.hpp>
#include <darmok/mesh.hpp>
#include <darmok/shape.hpp>

#include <memory>
#include <optional>

#include <filesystem>
#include <vector>
#include <string>

struct aiMesh;

namespace darmok::editor
{
    class MeshEditorAppComponent final : public IEditorAppComponent
    {
      public:
        expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept override;
        expected<void, std::string> init(EditorApp& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;

      private:
        OptionalRef<EditorApp> _app;
    };

    struct MeshFileInput final : public SceneFileInput
    {
        OptionalRef<aiMesh> mesh;

        MeshFileInput(const std::string& label = "Load Mesh from file") noexcept;
        expected<bool, std::string> draw(EditorApp& app) noexcept;

      private:
        std::string _label;
        size_t _meshIndex = -1;
    };

    class MeshPreview final : public ScenePreview
    {
    public:
        MeshPreview(const glm::uvec2& size = glm::uvec2{200}) noexcept;

        expected<void, std::string> shutdown() noexcept override;

        expected<void, std::string> setMesh(std::shared_ptr<Mesh> mesh, const BoundingBox& bounds) noexcept;
        expected<void, std::string> setSource(const Mesh::Source& src) noexcept;
        expected<void, std::string> setDefinition(const Mesh::Definition& def) noexcept;
        void clear() noexcept;
        bool hasMesh() const noexcept;

    private:
        Entity _meshEntity = entt::null;
        std::shared_ptr<Mesh> _mesh;
        std::optional<std::size_t> _hash;
        expected<void, std::string> _result;

        expected<void, std::string> loadSource(const Mesh::Source& src) noexcept;
        expected<void, std::string> loadDefinition(const Mesh::Definition& def) noexcept;
    };

    class MeshSourceInspectorEditor final : public AssetObjectEditor<Mesh, Mesh::Source>
    {
    public:
        std::string getTitle() const noexcept override;
        expected<void, std::string> init(EditorApp& app, ObjectEditorContainer& container) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        RenderResult renderType(Mesh::Source& src) noexcept override;
    private:
        MeshFileInput _meshInput;
        MeshPreview _preview;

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
        expected<void, std::string> init(EditorApp& app, ObjectEditorContainer& container) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        RenderResult renderType(Mesh::Definition& def) noexcept override;

      private:
        MeshFileInput _meshInput;
        MeshPreview _preview;
        ProgramRef _progRef;
        bgfx::VertexLayout _vertexLayout;
        bool _index32 = false;

        std::expected<Mesh::Definition, std::string> loadDefinition() const noexcept;
    };
}
