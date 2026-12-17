#include <darmok-editor/inspector/texture.hpp>
#include <darmok-editor/app.hpp>
#include <darmok-editor/utils.hpp>
#include <darmok/image.hpp>

namespace darmok::editor
{
    std::string TextureInspectorEditor::getTitle() const noexcept
    {
        return "Texture";
    }

    const glm::vec2 TextureInspectorEditor::_maxPreviewSize{ 200.F };

    TextureInspectorEditor::RenderResult TextureInspectorEditor::renderType(Texture::Source& src) noexcept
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


        auto& proj = getProject();
        auto& assets = getApp().getAssets();

        auto hash = std::hash<std::string>{}(src.data());

        std::filesystem::path imgPath;
        FileDialogOptions dialogOptions;
        dialogOptions.filters = { "*.png", "*.jpg", "*.jpeg", "*.bmp" };
        if (getApp().drawFileInput("Load Image", imgPath, dialogOptions))
        {
            if (auto dataResult = assets.getDataLoader().load(imgPath))
            {
                auto encoding = Image::getEncodingForPath(imgPath);
                auto result = TextureSourceWrapper{ src }.loadData(dataResult.value(), encoding);
                if (!result)
                {
                    return unexpected<std::string>{ result.error() };
                }
                changed = true;
            }
        }

        if(src.data().empty())
        {
            ImGui::Text("No texture data loaded");
            return changed;
        }

		auto itr = _textures.find(hash);
        if (itr == _textures.end())
        {
            Texture::Definition def;
			TextureDefinitionWrapper defWrapper{ def };
            if (defWrapper.loadSource(src, assets.getAllocator()))
            {
                if (auto texResult = Texture::load(def))
                {
                    auto tex = std::make_shared<Texture>(std::move(texResult).value());
                    itr = _textures.emplace_hint(itr, hash, tex);
                }
            }
        }

        if (itr != _textures.end())
        {
			ImguiUtils::drawTexturePreview(*itr->second, _maxPreviewSize);
        }

        return changed;
    }
}
