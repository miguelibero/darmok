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

      private:
        OptionalRef<EditorApp> _app;
    };

    class LuaScriptInspectorEditor final : public EntityComponentObjectEditor<LuaScript>
    {
    public:
        expected<void, std::string> init(IObjectEditorDelegate& delegate) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        std::string getTitle() const noexcept override;
        RenderResult renderType(LuaScript::Definition& def) noexcept override;

    private:
        OptionalRef<IObjectEditorDelegate> _delegate;
    };

    class LuaScriptRunnerInspectorEditor final : public SceneComponentObjectEditor<LuaScriptRunner>
    {
    public:
        expected<void, std::string> init(IObjectEditorDelegate& delegate) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        std::string getTitle() const noexcept override;
        RenderResult renderType(LuaScriptRunner::Definition& def) noexcept override;

      private:
        OptionalRef<IObjectEditorDelegate> _delegate;
    };
}
