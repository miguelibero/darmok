#pragma once

#include <darmok/expected.hpp>
#include <darmok/scene_fwd.hpp>

#include <TextEditor.h>
#include <bx/bx.h>

#include <filesystem>
#include <optional>
#include <string>
#include <unordered_set>

namespace darmok
{
    class SceneDefinitionWrapper;
}

namespace darmok::editor
{
    class BX_NO_VTABLE IEditorScriptViewDelegate
    {
    public:
        virtual ~IEditorScriptViewDelegate() = default;
        virtual void onScriptEntitySelected(EntityId entityId) noexcept = 0;
        virtual std::filesystem::path getScriptRootPath() const noexcept = 0;
    };

    class EditorScriptView final
    {
    public:
        EditorScriptView(IEditorScriptViewDelegate& delegate, SceneDefinitionWrapper& sceneDef) noexcept;

        static const char* getWindowName() noexcept;

        expected<void, std::string> render() noexcept;
        void open(EntityId entityId) noexcept;
        std::filesystem::path getRootPath() const noexcept;

    private:
        static constexpr double _applyDelay = 0.5;
        static constexpr float _defaultTreeWidth = 240.F;

        IEditorScriptViewDelegate& _delegate;
        SceneDefinitionWrapper& _sceneDef;
        TextEditor _textEditor;
        EntityId _entity;
        std::string _appliedContent;
        std::optional<std::filesystem::path> _filePath;
        bool _dirty;
        bool _focusRequested;
        double _lastChangeTime;
        std::unordered_set<EntityId> _treeEntities;

        void updateTreeEntities() noexcept;
        void renderTree() noexcept;
        void renderTreeBranch(EntityId entityId) noexcept;
        void renderEditor() noexcept;
        void select(EntityId entityId) noexcept;
        void load() noexcept;
        void apply() noexcept;
        std::optional<std::filesystem::path> getFilePath(EntityId entityId) const noexcept;
        std::string getEntityName(EntityId entityId) const noexcept;
    };
}
