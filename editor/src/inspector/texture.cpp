#include <darmok-editor/inspector/texture.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/image.hpp>

namespace darmok::editor
{
    TextureFileInput::TextureFileInput(const std::string& label, glm::vec2 maxPreviewSize) noexcept
        : _label{label}, _maxPreviewSize{maxPreviewSize}
    {
    }

    void TextureFileInput::clear() noexcept
    {
        _textures.erase(getHash());
        source = {};
        definition = {};
    }

    std::size_t TextureFileInput::getHash()
    {
        return std::hash<std::string>{}(source.data());
    }

    expected<bool, std::string> TextureFileInput::draw(EditorApp& app) noexcept
    {
        auto changed = false;
        auto& proj = app.getProject();
        auto& assets = app.getAssets();

        auto hash = getHash();

        std::filesystem::path imgPath;
        FileDialogOptions dialogOptions;
        dialogOptions.filters = {"*.png", "*.jpg", "*.jpeg", "*.bmp"};
        if(app.drawFileInput("Load Image", imgPath, dialogOptions))
        {
            if(auto dataResult = assets.getDataLoader().load(imgPath))
            {
                auto encoding = Image::getEncodingForPath(imgPath);
                auto result = TextureSourceWrapper{source}.loadData(dataResult.value(), encoding);
                if(!result)
                {
                    return unexpected<std::string>{result.error()};
                }
                changed = true;
            }
        }

        if(source.data().empty())
        {
            ImGui::Text("No texture data loaded");
            return changed;
        }

        auto itr = _textures.find(hash);
        if(itr == _textures.end())
        {
            TextureDefinitionWrapper defWrapper{definition};
            if(defWrapper.loadSource(source, assets.getAllocator()))
            {
                if(auto texResult = Texture::load(definition))
                {
                    auto tex = std::make_shared<Texture>(std::move(texResult).value());
                    itr = _textures.emplace_hint(itr, hash, tex);
                }
            }
        }

        if(itr != _textures.end())
        {
            ImguiUtils::drawTexturePreview(*itr->second, _maxPreviewSize);
        }

        return changed;
    }

    std::string TextureSourceInspectorEditor::getTitle() const noexcept
    {
        return "Texture Source";
    }

    TextureSourceInspectorEditor::RenderResult TextureSourceInspectorEditor::renderType(Texture::Source& src) noexcept
    {
        auto changed = false;

        if (ImguiUtils::drawProtobufInput("Name", "name", src))
        {
            changed = true;
        }
        if (ImguiUtils::drawProtobufInput("Format", "format", src))
        {
            changed = true;
        }

        _fileInput.source = src;
        auto result = _fileInput.draw(getApp());
        if (!result)
        {
            return unexpected{std::move(result).error()};
        }
        if (*result)
        {
            src = _fileInput.source;
            changed = true;
        }

        return changed;
    }

    expected<void, std::string> TextureSourceInspectorEditor::afterAssetRemoved(const std::filesystem::path& path) noexcept
    {
        _fileInput.clear();
        return {};
    }

    std::string TextureDefinitionInspectorEditor::getTitle() const noexcept
    {
        return "Texture";
    }

    TextureDefinitionInspectorEditor::RenderResult TextureDefinitionInspectorEditor::renderType(Texture::Definition& def) noexcept
    {
        auto changed = false;

        if(ImguiUtils::drawProtobufInput("Name", "name", def))
        {
            changed = true;
        }

        _fileInput.definition = def;
        auto result = _fileInput.draw(getApp());
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        if(*result)
        {
            def = std::move(_fileInput.definition);
            changed = true;
        }

        return changed;
    }

    expected<void, std::string> TextureDefinitionInspectorEditor::afterAssetRemoved(const std::filesystem::path& path) noexcept
    {
        _fileInput.clear();
        return {};
    }
}
