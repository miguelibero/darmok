#include <darmok-editor/components/scene.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/scene_assimp.hpp>
#include <darmok/assimp.hpp>
#include <imgui.h>

namespace darmok::editor
{
    SceneFileInput::SceneFileInput(const std::string& label) noexcept
        : _label{label}
    {
    }

    expected<bool, std::string> SceneFileInput::draw(EditorApp& app) noexcept
    {
        FileDialogOptions dialogOptions;
        dialogOptions.filters = {"*.fbx", "*.glb"};
        dialogOptions.filterDesc = "3D Model Files";
        auto changed = false;
        if(!app.drawFileInput(_label.c_str(), path, dialogOptions))
        {
            return false;
        }
        if(path.empty())
        {
            return false;
        }
        auto& assets = app.getAssets();
        auto dataResult = assets.getDataLoader().load(path);
        if(!dataResult)
        {
            return unexpected{std::move(dataResult).error()};
        }
        AssimpLoader loader;
        AssimpLoader::Config config;
        config.setPath(path);
        auto sceneResult = loader.loadFromMemory(dataResult.value(), config);
        if(!sceneResult)
        {
            return unexpected{std::move(sceneResult).error()};
        }
        scene = std::move(*sceneResult);
        return true;
    }

    std::string SceneInspectorEditor::getTitle() const noexcept
    {
        return "Scene";
    }

    SceneInspectorEditor::RenderResult SceneInspectorEditor::renderType(Scene::Definition& scene) noexcept
    {
        auto changed = false;
        _reload = false;
 
        if (ImguiUtils::drawProtobufInput("Name", "name", scene))
        {
            changed = true;
        }

        if (scene.scene_components_size() > 0)
        {
            if (ImguiUtils::beginFrame("Components"))
            {
                for (auto compRef : SceneDefinitionWrapper{ scene }.getSceneComponents())
                {
                    auto& comp = compRef.get();
                    auto result = renderChild(comp, {.withTitle = true});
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
            ImguiUtils::endFrame();
        }

        auto fileResult = _fileInput.draw(getApp());
        if (!fileResult)
        {
            return unexpected{ std::move(fileResult).error() };
        }

        SceneDefinitionWrapper wrapper{ scene };

        if (fileResult.value() && _fileInput.scene)
        {
            auto& assets = getProject().getAssets();
            AssimpSceneDefinitionConverter::ImportConfig importConfig;
            importConfig.set_embed_textures(true);
            importConfig.set_shading_model(Material::Definition::Lit);
            FileDataLoader dataLoader;
            dataLoader.setAbsolutePathsAllowed(true);
            dataLoader.setBasePath(_fileInput.path.parent_path());
            dataLoader.addRootPath(_fileInput.path.parent_path());
            ImageTextureSourceLoader texLoader{ dataLoader };
            ProgramSourceLoader progLoader{ dataLoader };

			scene = Scene::Definition{};
            AssimpSceneDefinitionConverter converter{ *_fileInput.scene, scene, importConfig, assets.getAllocator(), texLoader, progLoader };
            auto convertOutcome = blockOn(converter.run(std::stop_token{}));
            auto convertResult = convertOutcome ? std::move(convertOutcome).value() : unexpected<std::string>{ "task stopped" };
            if (!convertResult)
            {
                getApp().showError(convertResult.error());
            }
            else
            {
                changed = true;
                _reload = true;
            }
        }

		auto transCount = wrapper.getComponentCount<protobuf::Transform>();
        if (transCount > 0)
        {
			ImGui::Text("%zu transforms", transCount);
        }

        return changed;
    }

    SceneInspectorEditor::RenderResult SceneInspectorEditor::afterRender(Scene::Definition& scene, const RenderOptions& options, bool changed) noexcept
    {
        if (changed)
        {
            auto result = getProject().updateSceneDefinition(scene, _reload);
            if (!result)
            {
                return unexpected{ std::move(result).error() };
            }
        }
        return ObjectEditor<Scene::Definition>::afterRender(scene, options, changed);
    }
}
