#include <darmok-editor/editor.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok-editor/app.hpp>

namespace darmok::editor
{
    expected<void, std::string> BaseObjectEditor::init(IObjectEditorDelegate& delegate) noexcept
    {
        _delegate = delegate;
        return {};
    }

    expected<void, std::string> BaseObjectEditor::shutdown() noexcept
    {
        _delegate.reset();
        return {};
    }

    bool BaseObjectEditor::canRender(const Message& msg) const noexcept
    {
        return !_delegate.empty();
    }

    IObjectEditorDelegate& BaseObjectEditor::getDelegate() noexcept
    {
        return *_delegate;
    }

    const IObjectEditorDelegate& BaseObjectEditor::getDelegate() const noexcept
    {
        return *_delegate;
    }

    Scene& BaseObjectEditor::getScene() noexcept
    {
        return _delegate->getScene();
    }

    const Scene& BaseObjectEditor::getScene() const noexcept
    {
        return std::as_const(*_delegate).getScene();
    }

    const ConstSceneDefinitionWrapper& BaseObjectEditor::getSceneDefinition() const noexcept
    {
        return std::as_const(*_delegate).getSceneDefinition();
    }

    SceneDefinitionWrapper& BaseObjectEditor::getSceneDefinition() noexcept
    {
        return _delegate->getSceneDefinition();
    }

    BaseObjectEditor::RenderResult BaseObjectEditor::renderChildEditor(google::protobuf::Message& msg, const RenderOptions& options) noexcept
    {
        return _delegate->renderObjectEditor(msg, options);
    }

    ObjectEditorContainer::RenderResult ObjectEditorContainer::render(google::protobuf::Message& obj, const RenderOptions& options) const noexcept
    {
		auto typeUrl = protobuf::getTypeUrl(obj);
        auto itr = _editors.find(typeUrl);
        if (itr == _editors.end())
        {
            return unexpected<std::string>{"could not find an editor for the type"};
        }
        for (auto& editor : itr->second)
        {
            if (editor->canRender(obj))
            {
                Finally<> end;
                if (options.withTitle)
                {
                    auto endFrame = ImguiUtils::beginFrame(editor->getTitle().c_str());
                    if (!endFrame)
                    {
                        return false;
                    }
                    end = std::move(*endFrame);
                }
                return editor->render(obj, options);
            }
        }
        ImGui::Text("[%s]", typeUrl.c_str());
        return unexpected<std::string>{"could not find an editor to render"};
    }

    expected<void, std::string> ObjectEditorContainer::add(std::unique_ptr<IObjectEditor> editor) noexcept
    {
        auto typeUrl = editor->getObjectTypeUrl();
        if (_delegate)
        {
            auto result = editor->init(_delegate.value());
            if (!result)
            {
                return result;
            }
        }
        auto& vec = _editors[typeUrl];
        vec.push_back(std::move(editor));
        return {};
    }

    expected<void, std::string> ObjectEditorContainer::init(IObjectEditorDelegate& delegate) noexcept
    {
        std::vector<std::string> errors;
        for (auto& [type, editors] : _editors)
        {
            for (auto& editor : editors)
            {
                auto result = editor->init(delegate);
                if (!result)
                {
					errors.push_back(type + ": " + result.error());
                }
            }
        }
        _delegate = delegate;
		return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> ObjectEditorContainer::shutdown() noexcept
    {
        std::vector<std::string> errors;
        for (auto& [type, editors] : _editors)
        {
            for (auto& editor : editors)
            {
                auto result = editor->shutdown();
                if (!result)
                {
                    errors.push_back(type + ": " + result.error());
                }
            }
        }
        _delegate.reset();
        return StringUtils::joinExpectedErrors(errors);
    }
}
