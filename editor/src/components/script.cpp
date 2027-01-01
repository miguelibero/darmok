#include <darmok-editor/components/script.hpp>
#include <imgui_stdlib.h>

namespace darmok::editor
{
    namespace LuaEditorDetail
    {
        bool drawScriptFileInput(IObjectEditorDelegate& delegate, std::filesystem::path& path, const char* label = "Script Path")
        {
            auto root = delegate.getScriptRootPath();
            std::string pathStr;
            auto changed = false;
            if(ImGui::InputText(label, &pathStr))
            {
                changed = true;
                path = pathStr;
            }

            FileDialogOptions dialogOptions;
            dialogOptions.filters = {"*.lua"};
            dialogOptions.filterDesc = "Lua Scripts";
            dialogOptions.defaultPath = root;
            if(delegate.drawFileInput("Select File", path, dialogOptions))
            {
                changed = true;
            }

            if(changed)
            {
                std::error_code ec;
                auto rel = std::filesystem::relative(path, root, ec);
                if(!ec && !rel.empty() && *rel.begin() != "..")
                {
                    path = rel;
                }
                else
                {
                    changed = false;
                }
            }

            return changed;
        }
    }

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

    expected<void, std::string> LuaScriptInspectorEditor::init(IObjectEditorDelegate& delegate) noexcept
    {
        _delegate = delegate;
        return {};
    }

    expected<void, std::string> LuaScriptInspectorEditor::shutdown() noexcept
    {
        _delegate.reset();
        return {};
    }

    std::string LuaScriptInspectorEditor::getTitle() const noexcept
    {
        return "Lua Script";
    }

    LuaScriptInspectorEditor::RenderResult LuaScriptInspectorEditor::renderType(LuaScript::Definition& def) noexcept
    {
        if (!_delegate)
        {
            return unexpected{"not initialized"};
        }
        auto changed = false;
        std::filesystem::path path = def.script_path();
        if(LuaEditorDetail::drawScriptFileInput(*_delegate, path))
        {
            def.set_script_path(path.generic_string());
            changed = true;
        }
        if(!path.empty() && !std::filesystem::is_regular_file(path))
        {
            ImguiUtils::drawError("file does not exist");
        }

        if (ImGui::Button("Edit Script"))
        {
            _delegate->openScriptView(_delegate->getSelectedEntity());
        }
        return changed;
    }

    expected<void, std::string> LuaScriptRunnerInspectorEditor::init(IObjectEditorDelegate& delegate) noexcept
    {
        _delegate = delegate;
        return {};
    }

    expected<void, std::string> LuaScriptRunnerInspectorEditor::shutdown() noexcept
    {
        _delegate.reset();
        return {};
    }

    std::string LuaScriptRunnerInspectorEditor::getTitle() const noexcept
    {
        return "Lua Script Runner";
    }

    LuaScriptRunnerInspectorEditor::RenderResult LuaScriptRunnerInspectorEditor::renderType(LuaScriptRunner::Definition& def) noexcept
    {
        if(!_delegate)
        {
            return unexpected{"not initialized"};
        }
        auto changed = false;
        std::filesystem::path path = def.script_path();
        if(LuaEditorDetail::drawScriptFileInput(*_delegate, path, "Script Root Directory"))
        {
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
