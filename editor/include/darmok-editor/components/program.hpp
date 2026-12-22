#pragma once

#include <darmok-editor/editor.hpp>
#include <darmok/program.hpp>

namespace darmok::editor
{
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

    class ProgramAssetReferenceUpdater final : public EditorAssetReferenceUpdater
    {
    public:
        ProgramAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept;
    protected:
        void updateReferences(const std::string& oldPath, const std::string& newPath) noexcept override;
    };
}
