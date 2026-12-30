#include <darmok-editor/components/scene.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/transform.hpp>
#include <darmok/scene_assimp.hpp>
#include <darmok/assimp.hpp>
#include <imgui.h>

namespace darmok::editor
{
    expected<void, std::string> SceneEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if (section == MainMenuSection::AddAsset)
        {
            DARMOK_TRY(_app->drawAssetComponentMenu("Scene", SceneLoader::createDefinition(true)));
        }
        if(section == MainMenuSection::AddSceneComponent)
        {
            DARMOK_TRY(_app->drawSceneComponentMenu("Freelook Controller", FreelookController::createDefinition()));
            DARMOK_TRY(_app->drawSceneComponentMenu("Frame Animation Updater", FrameAnimationUpdater::createDefinition()));
        }
        return {};
    }

    expected<void, std::string> SceneEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;

        auto& inspector = app.getInspectorView();
        DARMOK_TRY(inspector.addEditor<SceneInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<FreelookControllerInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<FrameAnimationUpdaterInspectorEditor>());

        app.getProject().getSceneComponentUpdater()
            .addType<FreelookController>()
            .addType<FrameAnimationUpdater>();

        return {};
    }

    expected<void, std::string> SceneEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

    std::string FreelookControllerInspectorEditor::getTitle() const noexcept
    {
        return "Freelook Controller";
    }

    FreelookControllerInspectorEditor::RenderResult FreelookControllerInspectorEditor::renderType(FreelookController::Definition& def) noexcept
    {
        auto changed = false;
        if(ImguiUtils::drawProtobufInput("Look Sensitivity", "look_sensitivity", def))
        {
            changed = true;
        }
        if(ImguiUtils::drawProtobufInput("Move Sensitivity", "move_sensitivity", def))
        {
            changed = true;
        }
        if(ImguiUtils::drawProtobufInput("Max Look Angle", "max_look_angle", def))
        {
            changed = true;
        }
        auto& sceneDef = getSceneDefinition();
        auto result = ImguiUtils::drawProtobufEntityReferenceInput("Camera", "camera", def, sceneDef);
        if(result == ReferenceInputAction::Changed)
        {
            changed = true;
        }
        if(auto frame = ImguiUtils::beginFrame("Enable Events"))
        {
            if(ImguiUtils::drawInputEvents("Events", *def.mutable_enable_events()))
            {
                changed = true;
            }
        }
        if(auto frame = ImguiUtils::beginFrame("Move"))
        {
            auto& move = *def.mutable_move();
            if(ImguiUtils::drawInputDirs("Left", *move.mutable_left()))
            {
                changed = true;
            }
            if(ImguiUtils::drawInputDirs("Right", *move.mutable_right()))
            {
                changed = true;
            }
            if(ImguiUtils::drawInputDirs("Forward", *move.mutable_forward()))
            {
                changed = true;
            }
            if(ImguiUtils::drawInputDirs("Backward", *move.mutable_backward()))
            {
                changed = true;
            }
        }
        if(auto frame = ImguiUtils::beginFrame("Look"))
        {
            auto& look = *def.mutable_look();
            if(ImguiUtils::drawInputDirs("Left", *look.mutable_left()))
            {
                changed = true;
            }
            if(ImguiUtils::drawInputDirs("Right", *look.mutable_right()))
            {
                changed = true;
            }
            if(ImguiUtils::drawInputDirs("Up", *look.mutable_up()))
            {
                changed = true;
            }
            if(ImguiUtils::drawInputDirs("Down", *look.mutable_down()))
            {
                changed = true;
            }
        }
        return changed;
    }

    std::string FrameAnimationUpdaterInspectorEditor::getTitle() const noexcept
    {
        return "Frame Animation Updater";
    }

    FrameAnimationUpdaterInspectorEditor::RenderResult FrameAnimationUpdaterInspectorEditor::renderType(FrameAnimationUpdater::Definition& def) noexcept
    {
        return false;
    }

    SceneFileInput::SceneFileInput(const std::string& label) noexcept
        : _label{label}
    {
    }

    expected<bool, std::string> SceneFileInput::draw(IObjectEditorDelegate& app) noexcept
    {
        FileDialogOptions dialogOptions;
        dialogOptions.filters = {"*.fbx", "*.glb"};
        dialogOptions.filterDesc = "3D Model Files";
        auto changed = false;
        if(!app.drawFileInput(_label, path, dialogOptions))
        {
            return false;
        }
        if(path.empty())
        {
            return false;
        }
        auto dataResult = app.getAssets().getDataLoader().load(path);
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

    SceneInspectorEditor::RenderResult SceneInspectorEditor::renderEditorCamera() noexcept
    {
        auto cam = getDelegate().getEditorCamera();
        if (!cam)
        {
            return false;
        }
        auto def = cam->getDefinition();

        auto changed = false;
        if (auto frame = ImguiUtils::beginFrame("Editor Camera"))
        {
            auto result = _cameraEditor.renderCamera(def, false);
            if (!result)
            {
                return unexpected{ std::move(result).error() };
            }
            changed = result.value();
        }
        if (changed)
        {
            DARMOK_TRY(cam->load(def));
        }
        auto transResult = renderEditorCameraTransform(*cam);
        if (!transResult)
        {
            return transResult;
        }
        return renderEditorCameraComponents();
    }

    SceneInspectorEditor::RenderResult SceneInspectorEditor::renderEditorCameraComponents() noexcept
    {
        auto& camDef = getDelegate().getEditorCameraDefinition();
        if (auto frame = ImguiUtils::beginFrame("Editor Camera Components"))
        {
            for (auto& compRef : CameraDefinitionWrapper{ camDef }.getComponents())
            {
                auto& comp = compRef.get();
                auto result = renderChildEditor(comp, { .withTitle = true, .standalone = true });
                if (!result)
                {
                    ImguiUtils::drawProtobufError(comp, result.error());
                }
                else if (result.value())
                {
                    DARMOK_TRY(getDelegate().updateEditorCameraComponent(comp));
                }
            }
        }
        return false;
    }

    SceneInspectorEditor::RenderResult SceneInspectorEditor::renderEditorCameraTransform(Camera& cam) noexcept
    {
        auto trans = cam.getTransform();
        if (!trans)
        {
            return false;
        }
        auto def = trans->getDefinition();
        auto result = renderChildEditor(def, { .withTitle = true, .standalone = true });
        if (!result)
        {
            return unexpected{ std::move(result).error() };
        }
        if (result.value())
        {
            trans->setPositionRotationScale(def);
        }
        return false;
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
            if (auto frame = ImguiUtils::beginFrame("Components"))
            {
                for (auto compRef : SceneDefinitionWrapper{ scene }.getSceneComponents())
                {
                    auto& comp = compRef.get();
                    auto result = renderChildEditor(comp, {.withTitle = true});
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

        {
            auto camResult = renderEditorCamera();
            if (!camResult)
            {
                return unexpected{ std::move(camResult).error() };
            }
        }

        auto fileResult = _fileInput.draw(getDelegate());
        if (!fileResult)
        {
            return unexpected{ std::move(fileResult).error() };
        }

        SceneDefinitionWrapper wrapper{ scene };

        if (fileResult.value() && _fileInput.scene)
        {
            auto& assets = getDelegate().getAssetContext();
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
                getDelegate().showError(convertResult.error());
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
            auto result = getDelegate().updateSceneDefinition(scene, _reload);
            if (!result)
            {
                return unexpected{ std::move(result).error() };
            }
        }
        return ObjectEditor<Scene::Definition>::afterRender(scene, options, changed);
    }
}
