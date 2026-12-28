#pragma once

#include <darmok-editor/app.hpp>
#include <darmok-editor/editor.hpp>
#include <darmok/program.hpp>

namespace darmok::editor
{
    class ProgramEditorAppComponent final : public IEditorAppComponent
    {
      public:
        expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept override;
        expected<void, std::string> init(EditorApp& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;

      private:
        OptionalRef<EditorApp> _app;
    };

    class ProgramSourceInspectorEditor final : public AssetObjectEditor<Program, Program::Source>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Program::Source& src) noexcept override;
    private:
        static const std::string _shaderFilter;
    };

    class ProgramDefinitionInspectorEditor final : public AssetObjectEditor<Program>
    {
      public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Program::Definition& def) noexcept override;

      private:
        static const std::string _shaderFilter;
    };
}
