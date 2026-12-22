#pragma once

#include <darmok/expected.hpp>
#include <darmok/scene_fwd.hpp>

#include <string>

namespace darmok::editor
{
    class EditorApp;

    class EditorTreeView final
    {
    public:
        EditorTreeView(EditorApp& app) noexcept;

        static const char* getWindowName() noexcept;

        expected<bool, std::string> render() noexcept;
        void reveal(EntityId entityId) noexcept;

    private:
        EditorApp& _app;
        EntityId _revealEntity;

        expected<bool, std::string> renderBranch(EntityId entityId) noexcept;
        expected<bool, std::string> renderEntityDragDropTarget(EntityId entityId) noexcept;
    };
}
