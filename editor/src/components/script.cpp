#include <darmok-editor/components/script.hpp>
#include <imgui_stdlib.h>

namespace darmok::editor
{
    expected<void, std::string> ScriptEditorAppComponent::renderMainMenu(MainMenuSection section) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        if(section == MainMenuSection::AddEntityComponent)
        {
            DARMOK_TRY(_app->drawEntityComponentMenu("Lua Script", LuaScript::createDefinition()));
        }
        else if(section == MainMenuSection::AddSceneComponent)
        {
            DARMOK_TRY(_app->drawSceneComponentMenu("Lua Script Runner", LuaScriptRunner::createDefinition()));
        }

        return {};
    }

    expected<void, std::string> ScriptEditorAppComponent::renderContextMenu(EntityId entityId) noexcept
    {
        if(!_app)
        {
            return unexpected{"not initialized"};
        }
        auto& scene = _app->getSceneDefinition();
        if(scene.hasComponent<LuaScript::Definition>(entityId) && ImGui::MenuItem("Edit Script"))
        {
            _app->getScriptView().open(entityId);
        }
        return {};
    }

    expected<void, std::string> ScriptEditorAppComponent::init(EditorApp& app) noexcept
    {
        _app = app;

        auto& inspector = app.getInspectorView();

        DARMOK_TRY(inspector.addEditor<LuaScriptInspectorEditor>());
        DARMOK_TRY(inspector.addEditor<LuaScriptRunnerInspectorEditor>());

        app.getProject().getEntityComponentUpdater().addType<LuaScript>();
        app.getProject().getSceneComponentUpdater().addType<LuaScriptRunner>();

        return {};
    }

    expected<void, std::string> ScriptEditorAppComponent::shutdown() noexcept
    {
        _app.reset();
        return {};
    }

    void ScriptEditorAppComponent::onSceneDefinitionLoaded(SceneDefinitionWrapper& sceneDef, const std::filesystem::path& path) noexcept
    {
        if (path.empty())
        {
            sceneDef.setSceneComponent(LuaScriptRunner::createDefinition());
        }
        else
        {
            if (auto runner = sceneDef.getSceneComponent<LuaScriptRunner::Definition>())
            {
                std::filesystem::path path{runner->script_path()};
                if(path.is_absolute())
                {
                    path = path.lexically_relative(path.parent_path());
                }
                runner->set_script_path(path.generic_string());
            }
        }
    }

    std::string LuaScriptInspectorEditor::getTitle() const noexcept
    {
        return "Lua Script";
    }

    LuaScriptInspectorEditor::RenderResult LuaScriptInspectorEditor::renderType(LuaScript::Definition& def) noexcept
    {
        auto changed = false;
        auto& delegate = getDelegate();
        std::filesystem::path path = def.script_path();
        auto rootPath = delegate.getScriptRootPath();

        FileDialogOptions dialogOptions;
        dialogOptions.type = FileDialogType::Save;
        dialogOptions.filters = {"*.lua"};
        dialogOptions.filterDesc = "Lua Scripts";
        dialogOptions.defaultPath = rootPath;

        if(delegate.drawFileInput("Script File", path, dialogOptions))
        {
            if(rootPath.is_absolute())
            {
                path = path.lexically_relative(rootPath);
            }
            def.set_script_path(path.generic_string());
            changed = true;
        }
        if(!path.empty() && path.is_relative())
        {
            path = rootPath / path;
        }
        if (!std::filesystem::exists(path))
        {
            auto result = Data{def.content()}.write(path);
            DARMOK_TRY_PREFIX(result, "writing script file");
        }

        if (ImGui::Button("Edit Script"))
        {
            delegate.openScriptView(delegate.getSelectedEntity());
        }
        return changed;
    }

    std::string LuaScriptRunnerInspectorEditor::getTitle() const noexcept
    {
        return "Lua Script Runner";
    }

    LuaScriptRunnerInspectorEditor::RenderResult LuaScriptRunnerInspectorEditor::renderType(LuaScriptRunner::Definition& def) noexcept
    {
        auto changed = false;
        auto& delegate = getDelegate();
        auto rootPath = delegate.getProjectPath();
        std::filesystem::path path = def.script_path();

        FileDialogOptions dialogOptions;
        dialogOptions.type = FileDialogType::SelectFolder;
        dialogOptions.title = "Select Script Root Directory";
        dialogOptions.defaultPath = rootPath;

        if(delegate.drawFileInput("Scripts Root", path, dialogOptions))
        {
            if(rootPath.is_absolute())
            {
                path = path.lexically_relative(rootPath);
            }
            def.set_script_path(path.generic_string());
            changed = true;
        }
        if(!path.empty() && !std::filesystem::is_directory(path))
        {
            ImguiUtils::drawError("directory does not exist");
        }
        return true;
    }
}
