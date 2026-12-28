#pragma once

#include <darmok-editor/app.hpp>
#include <darmok-editor/editor.hpp>
#include <darmok/transform.hpp>

namespace darmok::editor
{
    class TransformEditorAppComponent final : public IEditorAppComponent
    {
      public:
        expected<void, std::string> renderMainMenu(MainMenuSection section) noexcept override;
        expected<void, std::string> init(EditorApp& app) noexcept override;
        expected<void, std::string> shutdown() noexcept override;

      private:
        OptionalRef<EditorApp> _app;
    };

    class TransformInspectorEditor final : public EntityComponentObjectEditor<Transform>
    {
    public:
        std::string getTitle() const noexcept override;
        RenderResult renderType(Transform::Definition& trans) noexcept override;
    };
}
