#include <darmok-editor/components/texture.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/image.hpp>
#include <google/protobuf/util/message_differencer.h>

namespace darmok::editor
{
    TextureFileInput::TextureFileInput(const std::string& label, glm::vec2 maxPreviewSize) noexcept
        : _label{label}, _maxPreviewSize{maxPreviewSize}
    {
    }

    void TextureFileInput::clear() noexcept
    {
        _texture.reset();
        _source = {};
        _definition = {};
    }

    bool TextureFileInput::setSource(Texture::Source src) noexcept
    {
        if(google::protobuf::util::MessageDifferencer::Equals(_source, src))
        {
            return false;
        }

        clear();
        _source = std::move(src);
        _changedSource = true;
        return true;
    }

    const Texture::Source& TextureFileInput::getSource() const noexcept
    {
        return _source;
    }

    bool TextureFileInput::setDefinition(Texture::Definition def) noexcept
    {
        if(google::protobuf::util::MessageDifferencer::Equals(_definition, def))
        {
            return false;
        }

        clear();
        _definition = std::move(def);
        return true;
    }

    const Texture::Definition& TextureFileInput::getDefinition() const noexcept
    {
        return _definition;
    }

    expected<bool, std::string> TextureFileInput::draw(EditorApp& app) noexcept
    {
        auto changed = false;
        auto& proj = app.getProject();
        auto& assets = app.getAssets();

        std::filesystem::path imgPath;
        FileDialogOptions dialogOptions;
        dialogOptions.filters = {"*.png", "*.jpg", "*.jpeg", "*.bmp"};
        if(app.drawFileInput("Load Image", imgPath, dialogOptions))
        {
            auto dataResult = assets.getDataLoader().load(imgPath);
            DARMOK_TRY_PREFIX(dataResult, "loading data");
            auto encoding = Image::getEncodingForPath(imgPath);
            auto result = TextureSourceWrapper{_source}.loadData(dataResult.value(), encoding);
            DARMOK_TRY_PREFIX(result, "loading source");
            changed = true;
            _changedSource = true;
        }

        if (_changedSource)
        {
            _changedSource = false;
            auto result = TextureDefinitionWrapper{_definition}.loadSource(_source, assets.getAllocator());
            DARMOK_TRY_PREFIX(result, "loading definition");
            _texture.reset();
        }

        if (!_texture || changed)
        {
            auto texResult = Texture::load(_definition);
            if(!texResult)
            {
                return prefixError("loading texture", texResult.error());
            }
            _texture = std::make_shared<Texture>(std::move(texResult).value());
        }

        if(_texture)
        {
            ImguiUtils::drawTexturePreview(*_texture, _maxPreviewSize);
        }
        else
        {
            ImGui::Text("No texture data loaded");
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
        if (ImguiUtils::drawProtobufInput("Mips", "mips", src))
        {
            changed = true;
        }

        _fileInput.setSource(src);
        auto result = _fileInput.draw(getApp());
        if (!result)
        {
            return unexpected{std::move(result).error()};
        }
        if (*result)
        {
            src = _fileInput.getSource();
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

        if (def.has_config())
        {
            auto& config = def.config();
            auto desc = StringUtils::format("{}x{}, {} layers, {} mips",
                config.size().x(), config.size().y(), config.layers(), config.mips() ? "with" : "no");
            ImGui::Text("%s", desc.c_str());
        }

        _fileInput.setDefinition(def);
        auto result = _fileInput.draw(getApp());
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        if(*result)
        {
            def = _fileInput.getDefinition();
            changed = true;
        }

        return changed;
    }

    expected<void, std::string> TextureDefinitionInspectorEditor::afterAssetRemoved(const std::filesystem::path& path) noexcept
    {
        _fileInput.clear();
        return {};
    }

    TextureAssetReferenceUpdater::TextureAssetReferenceUpdater(SceneDefinitionWrapper& scene) noexcept
        : EditorAssetReferenceUpdater{ scene, std::vector<IdType>{ protobuf::getTypeId<protobuf::Texture>(), protobuf::getTypeId<protobuf::TextureSource>() } }
    {
    }

    void TextureAssetReferenceUpdater::updateReferences(const std::string& oldStr, const std::string& newStr) noexcept
    {
        auto& scene = getScene();
        for(auto& [entity, cam] : scene.getTypeComponents<protobuf::Camera>())
        {
            CameraDefinitionWrapper camWrap{ cam };
            if(auto c = camWrap.getComponent<protobuf::SkyboxRenderer>(); c && c->texture_path() == oldStr)
            {
                c->set_texture_path(newStr);
                camWrap.setComponent(*c);
                scene.setComponent(entity, cam);
            }
        }
        for(auto& [path, mat] : scene.getAssets<protobuf::Material>())
        {
            auto changed = false;
            for(auto& tex : *mat.mutable_textures())
            {
                if(tex.texture_path() == oldStr)
                {
                    tex.set_texture_path(newStr);
                    changed = true;
                }
            }
            if(changed)
            {
                scene.setAsset(path, mat);
            }
        }
        for(auto& [path, atlas] : scene.getAssets<protobuf::TextureAtlas>())
        {
            if(atlas.texture_path() == oldStr)
            {
                atlas.set_texture_path(newStr);
                scene.setAsset(path, atlas);
            }
        }
    }
}
