#pragma once

#include <darmok-editor/app.hpp>
#include <darmok-editor/editor.hpp>
#include <darmok/lua_script.hpp>

namespace darmok::editor
{
    class ScriptEditorAppComponent final : public IEditorAppComponent
    {
      public:
        expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept override;
        expected<void, std::string> renderContextMenu(EntityId entityId) noexcept override;
        expected<void, std::string> init(EditorApp& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        void onSceneDefinitionLoaded(SceneDefinitionWrapper& wrapper, const std::filesystem::path& path) noexcept override;
    
      private:
        OptionalRef<EditorApp> _app;
    };

    class LuaScriptInspectorEditor final : public EntityComponentObjectEditor<LuaScript>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(LuaScript::Definition& def) noexcept override;
    };

    class LuaScriptRunnerInspectorEditor final : public SceneComponentObjectEditor<LuaScriptRunner>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(LuaScriptRunner::Definition& def) noexcept override;

      private:
    };
}
