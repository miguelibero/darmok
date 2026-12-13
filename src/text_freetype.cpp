#include "detail/text_freetype.hpp"
#include <darmok/app.hpp>
#include <darmok/asset.hpp>
#include <darmok/data.hpp>
#include <darmok/data_stream.hpp>
#include <darmok/program.hpp>
#include <darmok/stream.hpp>
#include <darmok/text.hpp>
#include <darmok/text_freetype.hpp>
#include <darmok/texture_atlas.hpp>
#include <ranges>

#include <algorithm>
#include <bimg/bimg.h>
#include <cstddef>
#include <cstdint>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/loader.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/text.pb.h>
#include <darmok/string.hpp>
#include <darmok/task.hpp>
#include <filesystem>
#include <freetype/config/ftheader.h>
#include <freetype/freetype.h>
#include <freetype/ftimage.h>
#include <freetype/ftsystem.h>
#include <freetype/fttypes.h>
#include <functional>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <glm/fwd.hpp>
#include <map>
#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <ostream>
#include <pugixml.hpp>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>
#include FT_MODULE_H

namespace darmok
{
    namespace FreetypeUtils
    {
        using Definition = protobuf::FreetypeFont;

        static std::optional<std::string> getErrorMessage(FT_Error err) noexcept
        {
            if(err == 0)
            {
                return std::nullopt;
            }
#undef FTERRORS_H_
#define FT_ERRORDEF(e, v, s) \
    case e:                  \
        return s;
#define FT_ERROR_START_LIST \
    switch(err)             \
    {
#define FT_ERROR_END_LIST }
#include FT_ERRORS_H
            return "(Unknown error)";
        }

        static expected<FT_Face, std::string> createFace(FT_Library library, const Definition& def) noexcept
        {
            FT_Face face = nullptr;
            const auto& data = def.data();
            auto err = FT_New_Memory_Face(library, reinterpret_cast<const FT_Byte*>(data.data()), data.size(), 0, &face);
            if(auto msg = getErrorMessage(err))
            {
                return unexpected{*msg};
            }
            const auto& fontSize = def.font_size();
            err = FT_Set_Pixel_Sizes(face, fontSize.x(), fontSize.y());
            if(auto msg = getErrorMessage(err))
            {
                FT_Done_Face(face);
                return unexpected{*msg};
            }
            err = FT_Select_Charmap(face, FT_ENCODING_UNICODE);
            if(auto msg = getErrorMessage(err))
            {
                FT_Done_Face(face);
                return unexpected{*msg};
            }
            return face;
        }

        static void updateDefinition(Definition& def, const nlohmann::json& json) noexcept
        {
            StreamUtils::tryLog([&]
            {
                glm::uvec2 size{0, 48};
                auto itr = json.find("fontSize");
                if(itr != json.end())
                {
                    const auto& sizeConfig = *itr;
                    if(sizeConfig.is_array())
                    {
                        std::vector<glm::uint> s = sizeConfig;
                        if(s.size() == 1)
                        {
                            size.x = size.y = s[0];
                        }
                        else if(s.size() >= 2)
                        {
                            size.x = s[0];
                            size.y = s[1];
                        }
                    }
                    else
                    {
                        size.x = size.y = sizeConfig;
                    }
                }
                *def.mutable_font_size() = convert<protobuf::Uvec2>(size);
                itr = json.find("distanceField");
                if(itr != json.end())
                {
                    def.set_distance_field(itr->get<bool>());
                }
            });
        }

    }; // namespace FreetypeUtils

    FreetypeFontDefinitionLoader::FreetypeFontDefinitionLoader(IDataLoader& dataLoader) noexcept
        : _dataLoader{dataLoader}
    {
    }

    expected<void, std::string> FreetypeFontDefinitionLoader::checkFontData(const DataView& data) noexcept
    {
        FT_Library library = nullptr;
        auto err = FT_Init_FreeType(&library);
        if(auto msg = FreetypeUtils::getErrorMessage(err))
        {
            return unexpected{*msg};
        }

        FT_Face face = nullptr;
        FT_Open_Args args{};
        FT_StreamRec stream{};

        stream.base = (unsigned char*)data.ptr();
        stream.size = data.size();
        stream.pos = 0;
        stream.read = NULL;
        stream.close = NULL;
        stream.descriptor.pointer = NULL;

        args.flags = FT_OPEN_STREAM;
        args.stream = &stream;
        err = FT_Open_Face(library, &args, 0, &face);
        if(err == 0)
        {
            FT_Done_Face(face);
        }
        FT_Done_FreeType(library);
        if(auto msg = FreetypeUtils::getErrorMessage(err))
        {
            return unexpected{*msg};
        }
        return {};
    }

    static OptionalRef<const Data> getConfig(const expected<Data, std::string>& result) noexcept
    {
        if(!result)
        {
            return nullptr;
        }
        return *result;
    }

    Task<FreetypeFontDefinitionLoader::Result> FreetypeFontDefinitionLoader::loadAsync(std::stop_token stop, std::filesystem::path path) noexcept
    {
        auto dataResult = co_await _dataLoader.loadAsync(stop, path);
        if(!dataResult)
        {
            co_return unexpected{std::move(dataResult).error()};
        }
        auto configResult = co_await _dataLoader.loadAsync(stop, std::filesystem::path{path}.replace_extension(".json"));
        co_return co_await runOnQueue(_queue, [&]
        {
            return create(dataResult.value(), getConfig(configResult));
        });
    }

    FreetypeFontDefinitionLoader::Result FreetypeFontDefinitionLoader::create(const Data& data, OptionalRef<const Data> config) noexcept
    {
        auto checkResult = checkFontData(data);
        if(!checkResult)
        {
            return unexpected{checkResult.error()};
        }
        auto def = std::make_shared<Resource>();
        def->set_data(data.toString());
        def->mutable_font_size()->set_y(48);

        if(config)
        {
            DataInputStream input{*config};
            auto jsonResult = StreamUtils::parseJson(std::move(input));
            if(!jsonResult)
            {
                return unexpected{jsonResult.error()};
            }
            FreetypeUtils::updateDefinition(*def, *jsonResult);
        }

        return def;
    }

    FreetypeFontLoaderImpl::FreetypeFontLoaderImpl(bx::AllocatorI& alloc) noexcept
        : _alloc{alloc}
    {
    }

    FreetypeFontLoaderImpl::~FreetypeFontLoaderImpl() noexcept
    {
        auto const result = shutdown();
    }

    expected<void, std::string> FreetypeFontLoaderImpl::init(App& /*app*/) noexcept
    {
        auto result = shutdown();
        if(!result)
        {
            return result;
        }
        auto const err = FT_Init_FreeType(&_library);
        if(auto msg = FreetypeUtils::getErrorMessage(err))
        {
            _library = nullptr;
            return unexpected{std::move(*msg)};
        }
        // fonts share ownership of the library so that it is only released
        // after the last face has been destroyed
        _libraryOwner = std::shared_ptr<FT_LibraryRec_>(_library, [](FT_Library lib)
        {
            FT_Done_FreeType(lib);
        });
        return {};
    }

    expected<void, std::string> FreetypeFontLoaderImpl::shutdown() noexcept
    {
        _library = nullptr;
        _libraryOwner.reset();
        return {};
    }

    FreetypeFontLoaderImpl::Result FreetypeFontLoaderImpl::create(const std::shared_ptr<Definition>& def) noexcept
    {
        if(!def)
        {
            return unexpected<std::string>{"empty definition"};
        }

        if(_library == nullptr)
        {
            return unexpected<std::string>{"freetype library not initialized"};
        }
        auto faceResult = FreetypeUtils::createFace(_library, *def);
        if(!faceResult)
        {
            return unexpected{faceResult.error()};
        }
        return std::make_shared<FreetypeFont>(def, *faceResult, _libraryOwner, _alloc);
    }

    FreetypeFontLoader::FreetypeFontLoader(IFreetypeFontDefinitionLoader& defLoader, bx::AllocatorI& alloc) noexcept
        : FromDefinitionLoader(defLoader), _impl{std::make_unique<FreetypeFontLoaderImpl>(alloc)}
    {
    }

    FreetypeFontLoader::~FreetypeFontLoader() noexcept = default;

    expected<void, std::string> FreetypeFontLoader::init(App& app) noexcept
    {
        return _impl->init(app);
    }

    expected<void, std::string> FreetypeFontLoader::shutdown() noexcept
    {
        return _impl->shutdown();
    }

    protobuf::FreetypeFont FreetypeFontLoader::createDefinition() noexcept
    {
        return FreetypeFont::createDefinition();
    }

    FreetypeFontLoader::Result FreetypeFontLoader::create(std::shared_ptr<Definition> def) noexcept
    {
        return _impl->create(def);
    }

    FreetypeFont::Definition FreetypeFont::createDefinition() noexcept
    {
        Definition def;
        *def.mutable_font_size() = convert<protobuf::Uvec2>(glm::uvec2{12});
        return def;
    }

    FreetypeFont::FreetypeFont(const std::shared_ptr<Definition>& def, FT_Face face, const std::shared_ptr<FT_LibraryRec_>& library, bx::AllocatorI& alloc) noexcept
        : _def{def}, _face{face}, _library{library}, _alloc{alloc}
    {
    }

    FreetypeFont::~FreetypeFont() noexcept
    {
        FT_Done_Face(_face);
    }

    std::optional<IFont::Glyph> FreetypeFont::getGlyph(char32_t chr) const noexcept
    {
        auto const itr = _glyphs.find(chr);
        if(itr == _glyphs.end())
        {
            return std::nullopt;
        }
        return itr->second;
    }

    uint32_t FreetypeFont::getRevision() const noexcept
    {
        return _revision;
    }

    float FreetypeFont::getLineSize() const noexcept
    {
        return _face->size->metrics.height >> 6;
    }

    float FreetypeFont::getDistanceFieldRange() const noexcept
    {
        return _def && _def->distance_field() ? static_cast<float>(DistanceFieldSpread) : 0.F;
    }

    FT_Face FreetypeFont::getFace() const noexcept
    {
        return _face;
    }

    std::shared_ptr<Texture> FreetypeFont::getTexture() const noexcept
    {
        return _texture;
    }

    expected<void, std::string> FreetypeFont::update(const std::unordered_set<char32_t>& chars) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            // glyphs are never removed so that the atlas is only rebuilt when new characters appear
            bool hasNew = false;
            for(auto const chr : chars)
            {
                if(!_renderedChars.contains(chr))
                {
                    hasNew = true;
                    break;
                }
            }
            if(!hasNew)
            {
                return {};
            }
            auto allChars = _renderedChars;
            allChars.insert(chars.begin(), chars.end());
            FreetypeFontAtlasGenerator generator{_face, _library.get(), _alloc};
            generator.setImageFormat(bimg::TextureFormat::RGBA8);
            if(_def && _def->distance_field())
            {
                generator.setRenderMode(FT_RENDER_MODE_SDF);
            }
            auto result = generator(std::ranges::to<std::u32string>(allChars));
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }

            if(!_texture || _texture->getSize() != result->image.getSize())
            {
                auto texResult = Texture::load(result->image.getTextureConfig());
                if(!texResult)
                {
                    return unexpected{std::move(texResult).error()};
                }
                _texture = std::make_shared<Texture>(std::move(texResult).value());
            }
            auto updateResult = _texture->update(result->image.getData());
            if(!updateResult)
            {
                return unexpected{std::move(updateResult).error()};
            }

            std::map<char32_t, Glyph> glyphs;
            for(const auto& glyph : result->atlas.elements())
            {
                auto chrResult = StringUtils::toUtf32Char(glyph.name());
                if(!chrResult)
                {
                    return unexpected{std::move(chrResult).error()};
                }
                glyphs.emplace(chrResult.value(), glyph);
            }
            _glyphs = std::move(glyphs);
            _renderedChars = std::move(allChars);
            ++_revision;
            return {};
        });
    }

    FreetypeFontAtlasGenerator::FreetypeFontAtlasGenerator(FT_Face face, FT_Library library, bx::AllocatorI& alloc) noexcept
        : _face{face}, _library{library}, _alloc{alloc}, _size{1024}
    {
    }

    FreetypeFontAtlasGenerator& FreetypeFontAtlasGenerator::setSize(const glm::uvec2& size) noexcept
    {
        _size = size;
        return *this;
    }

    FreetypeFontAtlasGenerator& FreetypeFontAtlasGenerator::setImageFormat(bimg::TextureFormat::Enum format) noexcept
    {
        _imageFormat = format;
        return *this;
    }

    FreetypeFontAtlasGenerator& FreetypeFontAtlasGenerator::setRenderMode(FT_Render_Mode mode) noexcept
    {
        _renderMode = mode;
        return *this;
    }

    glm::uvec2 FreetypeFontAtlasGenerator::calcSpace(std::u32string_view chars) noexcept
    {
        glm::uvec2 pos{0};
        FT_UInt const fontHeight = _face->size->metrics.y_ppem;
        for(auto& [chr, idx] : getIndices(chars))
        {
            auto bitmapResult = renderBitmap(idx);
            if(!bitmapResult)
            {
                continue;
            }
            const auto& bitmap = (*bitmapResult).get();
            if(pos.x + bitmap.width >= _size.x)
            {
                pos.x = 0;
                pos.y += fontHeight;
            }
            pos.x += bitmap.width;
        }
        return pos;
    }

    std::map<char32_t, FT_UInt> FreetypeFontAtlasGenerator::getIndices(std::u32string_view chars) const noexcept
    {
        std::map<char32_t, FT_UInt> indices;
        if(chars.empty())
        {
            FT_UInt idx = 0;
            char32_t chr = FT_Get_First_Char(_face, &idx);
            while(idx != 0)
            {
                if(chr != 0U)
                {
                    indices.emplace(chr, idx);
                }
                chr = FT_Get_Next_Char(_face, chr, &idx);
            }
        }
        else
        {
            for(const auto& chr : chars)
            {
                auto const idx = FT_Get_Char_Index(_face, chr);
                if(idx != 0)
                {
                    indices.emplace(chr, idx);
                }
            }
        }
        return indices;
    }

    expected<std::reference_wrapper<const FT_Bitmap>, std::string> FreetypeFontAtlasGenerator::renderBitmap(FT_UInt index) noexcept
    {
        auto err = FT_Load_Glyph(_face, index, FT_LOAD_DEFAULT);
        if(auto msg = FreetypeUtils::getErrorMessage(err))
        {
            return unexpected{std::move(*msg)};
        }
        err = FT_Render_Glyph(_face->glyph, _renderMode);
        if(auto msg = FreetypeUtils::getErrorMessage(err))
        {
            return unexpected{std::move(*msg)};
        }
        return std::ref(_face->glyph->bitmap);
    }

    FreetypeFontAtlasGenerator::Result FreetypeFontAtlasGenerator::operator()(std::u32string_view chars) noexcept
    {
        if(_renderMode == FT_RENDER_MODE_SDF)
        {
            FT_UInt spread = FreetypeFont::DistanceFieldSpread;
            FT_Property_Set(_library, "sdf", "spread", &spread);
        }
        glm::uvec2 pos{0};
        FT_UInt const fontHeight = _face->size->metrics.y_ppem;
        FT_UInt rowHeight = 0;
        static const FT_UInt padding = 1;
        ResultData data{
            .image = {_size, _alloc, _imageFormat},
        };
        auto indices = getIndices(chars);

        auto const bytesPerPixel = data.image.getTextureInfo().bitsPerPixel / 8;
        for(auto& [chr, idx] : indices)
        {
            auto chrResult = StringUtils::toUtf8(chr);
            if(!chrResult)
            {
                return unexpected{std::move(chrResult).error()};
            }
            auto bitmapResult = renderBitmap(idx);
            if(!bitmapResult)
            {
                return unexpected{std::move(bitmapResult).error()};
            }
            const auto& bitmap = (*bitmapResult).get();
            if(bitmap.width > 0 && bitmap.rows > 0 && bitmap.pixel_mode != FT_PIXEL_MODE_GRAY)
            {
                // only 8 bit gray bitmaps can be copied into the atlas
                continue;
            }
            if(pos.x + bitmap.width + padding >= _size.x)
            {
                pos.x = 0;
                pos.y += rowHeight + padding;
                rowHeight = 0;
            }
            if(pos.y + bitmap.rows >= _size.y)
            {
                return unexpected<std::string>{"Texture overflow"};
            }
            rowHeight = std::max(rowHeight, bitmap.rows);

            auto const& metrics = _face->glyph->metrics;
            // https://freetype.org/freetype2/docs/glyphs/glyphs-3.html
            // use the bitmap size and bearings since distance field bitmaps are padded
            glm::uvec2 const glyphSize{bitmap.width, bitmap.rows};
            glm::vec2 const glpyhOffset{_face->glyph->bitmap_left, static_cast<int>(_face->glyph->bitmap_top) - static_cast<int>(bitmap.rows)};
            glm::uvec2 const glyphOriginalSize{metrics.horiAdvance >> 6, fontHeight};

            glm::uvec2 const bsize{bitmap.width, bitmap.rows};
            // the rows of the freetype bitmap can be padded or stored bottom-up,
            // the image update expects tightly packed rows
            std::vector<uint8_t> packed;
            DataView bitmapData;
            if((bitmap.buffer != nullptr) && bsize.x > 0 && bsize.y > 0)
            {
                packed.resize(static_cast<size_t>(bsize.x) * bsize.y);
                for(uint32_t y = 0; y < bsize.y; ++y)
                {
                    auto* row = bitmap.buffer + (static_cast<ptrdiff_t>(y) * bitmap.pitch);
                    std::copy_n(row, bsize.x, packed.begin() + static_cast<size_t>(y) * bsize.x);
                }
                bitmapData = DataView{packed.data(), packed.size()};
            }
            for(size_t pixelOffset = 0; std::cmp_less(pixelOffset, bytesPerPixel); pixelOffset++)
            {
                auto updateResult = data.image.update(pos, bsize, bitmapData, pixelOffset, 1);
                if(!updateResult)
                {
                    return unexpected{std::move(updateResult).error()};
                }
            }

            auto& glyph = *data.atlas.add_elements();
            glyph.set_name(*chrResult);
            *glyph.mutable_size() = convert<protobuf::Uvec2>(glyphSize);
            *glyph.mutable_texture_position() = convert<protobuf::Uvec2>(pos);
            *glyph.mutable_offset() = convert<protobuf::Vec2>(glpyhOffset);
            *glyph.mutable_original_size() = convert<protobuf::Uvec2>(glyphOriginalSize);

            pos.x += glyphSize.x + padding;
        }
        return data;
    }

    FreetypeFontAtlasGenerator::Result FreetypeFontAtlasGenerator::operator()(std::string_view str) noexcept
    {
        auto result = StringUtils::toUtf32(str);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        return (*this)(*result);
    }

    FreetypeFontFileImporterImpl::FreetypeFontFileImporterImpl() noexcept
    {
    }

    expected<void, std::string> FreetypeFontFileImporterImpl::init(OptionalRef<std::ostream> /*lo*/) noexcept
    {
        auto const err = FT_Init_FreeType(&_library);
        if(auto msg = FreetypeUtils::getErrorMessage(err))
        {
            return unexpected{std::move(*msg)};
        }
        return {};
    }

    expected<void, std::string> FreetypeFontFileImporterImpl::shutdown() noexcept
    {
        if(_library != nullptr)
        {
            // releases any face that is still alive
            _face = nullptr;
            auto const err = FT_Done_FreeType(_library);
            _library = nullptr;
            if(auto msg = FreetypeUtils::getErrorMessage(err))
            {
                return unexpected{std::move(*msg)};
            }
        }
        return {};
    }

    FreetypeFontFileImporterImpl::~FreetypeFontFileImporterImpl() noexcept
    {
        auto result = shutdown();
        if(!result)
        {
            StreamUtils::log("FreetypeFontFileImporterImpl destructor: " + result.error(), true);
        }
    }

    expected<FreetypeFontFileImporterImpl::Effect, std::string> FreetypeFontFileImporterImpl::prepare(const Input& input) noexcept
    {
        return catchExceptions([&] -> expected<FreetypeFontFileImporterImpl::Effect, std::string>
        {
            Effect effect;

            if(input.config.is_null())
            {
                return effect;
            }

            auto fileResult = Data::fromFile(input.path);
            if(!fileResult)
            {
                return unexpected{std::move(fileResult).error()};
            }
            if(_library == nullptr)
            {
                auto initResult = init();
                if(!initResult)
                {
                    return unexpected{std::move(initResult).error()};
                }
            }

            if(_face != nullptr)
            {
                FT_Done_Face(_face);
                _face = nullptr;
            }
            // the definition owns the font data used by the face, keep it alive with the face
            _def.emplace();
            _def->set_data(fileResult.value().toString());
            FreetypeUtils::updateDefinition(*_def, input.config);
            auto faceResult = FreetypeUtils::createFace(_library, *_def);
            if(!faceResult)
            {
                return unexpected{std::move(faceResult).error()};
            }
            _face = faceResult.value();
            FreetypeFontAtlasGenerator generator{_face, _library, _alloc};
            generator.setImageFormat(bimg::TextureFormat::RGBA8);

            std::string chars;
            auto itr = input.config.find("characters");
            if(itr != input.config.end())
            {
                chars = *itr;
            }

            auto result = generator(chars);
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }

            _atlas = std::move(result->atlas);
            _image = std::move(result->image);

            auto const basePath = input.getRelativePath().parent_path();
            auto const stem = input.path.stem().string();

            _imagePath = basePath;
            _atlasPath = basePath;

            itr = input.config.find("imagePath");
            if(itr != input.config.end())
            {
                _imagePath /= *itr;
            }
            else
            {
                _imagePath /= std::filesystem::path{stem + ".png"};
            }
            itr = input.config.find("atlasPath");
            if(itr != input.config.end())
            {
                _atlasPath /= *itr;
            }
            else
            {
                _atlasPath /= std::filesystem::path{stem + ".xml"};
            }

            effect.outputs.emplace_back(_imagePath, true);
            effect.outputs.emplace_back(_atlasPath, false);

            return effect;
        });
    }

    expected<void, std::string> FreetypeFontFileImporterImpl::operator()(const Input& /*input*/, Config& config) noexcept
    {
        if(!_atlas)
        {
            return {};
        }
        if(auto& out = config.outputStreams[0])
        {
            auto const encoding = Image::getEncodingForPath(_imagePath);
            auto imgWriteResult = _image->write(encoding, *out);
            if(!imgWriteResult)
            {
                return unexpected{std::move(imgWriteResult).error()};
            }
        }
        if(auto& out = config.outputStreams[1])
        {
            auto const baseAtlasPath = _atlasPath.parent_path();
            auto const imgPath = std::filesystem::relative(_imagePath, baseAtlasPath);
            _atlas->set_texture_path(imgPath.string());

            pugi::xml_document doc;

            auto atlasWriteResult = TextureAtlasUtils::writeTexturePacker(*_atlas, doc);
            if(!atlasWriteResult)
            {
                return unexpected{std::move(atlasWriteResult).error()};
            }
            doc.save(*out, PUGIXML_TEXT("  "), pugi::format_default, pugi::encoding_utf8);
        }

        FT_Done_Face(_face);
        _face = nullptr;
        _def.reset();
        _atlas.reset();

        return {};
    }

    const std::string& FreetypeFontFileImporterImpl::getName() const noexcept
    {
        static const std::string name{"font_atlas"};
        return name;
    }

    FreetypeFontFileImporter::FreetypeFontFileImporter() noexcept
        : _impl{std::make_unique<FreetypeFontFileImporterImpl>()}
    {
    }

    expected<void, std::string> FreetypeFontFileImporter::init(OptionalRef<std::ostream> log) noexcept
    {
        return _impl->init(log);
    }

    expected<void, std::string> FreetypeFontFileImporter::shutdown() noexcept
    {
        return _impl->shutdown();
    }

    FreetypeFontFileImporter::~FreetypeFontFileImporter() noexcept = default;

    Task<expected<FreetypeFontFileImporter::Effect, std::string>> FreetypeFontFileImporter::prepare(std::stop_token /*stop*/, const Input& input) noexcept
    {
        co_return _impl->prepare(input);
    }

    Task<expected<void, std::string>> FreetypeFontFileImporter::run(std::stop_token /*stop*/, const Input& input, Config& config) noexcept
    {
        co_return (*_impl)(input, config);
    }

    const std::string& FreetypeFontFileImporter::getName() const noexcept
    {
        return _impl->getName();
    }
} // namespace darmok