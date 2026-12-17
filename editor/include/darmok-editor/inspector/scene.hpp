#pragma once

#include <darmok-editor/editor.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/scene.hpp>

struct aiScene;

namespace darmok::editor
{
    struct SceneFileInput
    {
        std::filesystem::path path;
        std::shared_ptr<aiScene> scene;

        SceneFileInput(const std::string& label = "Load Scene from file") noexcept;
        expected<bool, std::string> draw(EditorApp& app) noexcept;

      private:
        std::string _label;
    };

    class SceneInspectorEditor final : public AssetObjectEditor<Scene::Definition>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Scene::Definition& scene) noexcept override;
    private:
        SceneFileInput _fileInput;
    };
}
