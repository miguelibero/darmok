#include <darmok-editor/inspector.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/project.hpp>
#include <darmok/scene_serialize.hpp>

#include <imgui.h>

namespace darmok::editor
{
    const std::string EditorInspectorView::_windowName = "Inspector";

    EditorInspectorView::EditorInspectorView() noexcept
        : _selected{ nullEntityId }
    {
    }

    expected<void, std::string> EditorInspectorView::addEditor(std::unique_ptr<IObjectEditor> editor) noexcept
    {
        return _editors.add(std::move(editor));
    }

    expected<void, std::string> EditorInspectorView::setup() noexcept
    {        
        return {};
    }

    expected<void, std::string> EditorInspectorView::init(const ConstSceneDefinitionWrapper& scene) noexcept
    {
		_sceneDef = scene;
        return {};
    }

    expected<void, std::string> EditorInspectorView::shutdown() noexcept
    {
        _sceneDef.reset();
        return _editors.shutdown();
    }

    ObjectEditorContainer& EditorInspectorView::getObjectEditorContainer() noexcept
    {
        return _editors;
    }

    const ObjectEditorContainer& EditorInspectorView::getObjectEditorContainer() const noexcept
    {
        return _editors;
    }

    void EditorInspectorView::selectObject(const SelectableObject& obj) noexcept
    {
        _selected = obj;
    }

    EntityId EditorInspectorView::getSelectedEntity() const noexcept
    {
        auto ptr = std::get_if<EntityId>(&_selected);
        return ptr == nullptr ? nullEntityId : *ptr;
    }

    bool EditorInspectorView::isSceneSelected() const noexcept
    {
        auto ptr = std::get_if<EntityId>(&_selected);
		return ptr != nullptr && *ptr == 0;
    }

    std::optional<std::filesystem::path> EditorInspectorView::getSelectedAssetPath() const noexcept
    {
        if (auto ptr = std::get_if<std::filesystem::path>(&_selected))
        {
            return *ptr;
        }
		return std::nullopt;
    }

    const std::string& EditorInspectorView::getWindowName() noexcept
    {
        return _windowName;
    }

    EditorInspectorView::RenderResult EditorInspectorView::renderEntity(EntityId entityId) noexcept
    {
        if (!_sceneDef)
        {
            return unexpected<std::string>{ "inspector view not initialized" };
        }
        bool changed = false;
        int i = 0;
        for(auto& compRef : _sceneDef->getComponents(entityId))
        {
            ImGui::PushID(i);            
            auto comp = compRef.get(); // component copy on purpose since the editor may modify it
            auto result = _editors.render(comp, {.parentId = entityId, .withTitle = true});
            ImGui::PopID();
            if (!result)
            {
                ImguiUtils::drawProtobufError(comp, result.error());
            }
            else if (*result)
            {
                changed = true;
            }
            ++i;
        }
        return changed;
    }

    EditorInspectorView::RenderResult EditorInspectorView::renderAsset(const std::filesystem::path& path) noexcept
    {
        if (!_sceneDef)
        {
            return unexpected<std::string>{ "inspector view not initialized" };
        }
        auto assetRef = _sceneDef->getAsset(path);
        if(!assetRef)
        {
            return {};
		}
        auto asset = *assetRef; // copy asset on purpose since the editor may modify it
        return _editors.render(asset, {.parentId = path, .withTitle = true});
    }

    EditorInspectorView::RenderResult EditorInspectorView::render() noexcept
    {
        if (!_sceneDef)
        {
            return unexpected<std::string>{ "inspector view not initialized" };
        }
		RenderResult result = false;
        if (ImGui::Begin(_windowName.c_str()))
        {
            if (auto selectedPath = getSelectedAssetPath())
            {
                result = renderAsset(*selectedPath);
            }
            else
            {
                auto entity = getSelectedEntity();
                if (entity != nullEntityId)
                {
                    result = renderEntity(entity);
                }
                else 
                {
                    auto sceneDef = _sceneDef->getDefinition();  // copy scene on purpose since the editor may modify it
                    result = _editors.render(sceneDef, {.withTitle = true});
                }
            }
        }
        ImGui::End();

        return result;
    }
}
