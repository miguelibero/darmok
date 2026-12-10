#pragma once

#include <bimg/bimg.h>
#include <darmok/data.hpp>
#include <darmok/expected.hpp>
#include <darmok/glm.hpp>
#include <darmok/material.hpp>
#include <darmok/protobuf/texture_atlas.pb.h>
#include <darmok/string.hpp>
#include <darmok/text.hpp>
#include <darmok/texture.hpp>
#include <map>
#include <optional>
#include <string_view>

#include <ft2build.h>
#include FT_FREETYPE_H

struct FT_FaceRec_;
typedef struct FT_FaceRec_* FT_Face;

namespace darmok
{
    class IDataLoader;
    class Image;

    class FreetypeFontLoaderImpl final
    {
      public:
        using Definition = protobuf::FreetypeFont;
        using Result = expected<std::shared_ptr<IFont>, std::string>;
        FreetypeFontLoaderImpl(bx::AllocatorI& alloc) noexcept;
        ~FreetypeFontLoaderImpl() noexcept;
        expected<void, std::string> init(App& app) noexcept;
        expected<void, std::string> shutdown() noexcept;
        Result create(const std::shared_ptr<Definition>& def) noexcept;

      private:
        FT_Library _library = nullptr;
        std::shared_ptr<FT_LibraryRec_> _libraryOwner;
        bx::AllocatorI& _alloc;
    };

    class FreetypeFont final : public IFont
    {
      public:
        using Definition = protobuf::FreetypeFont;

        static constexpr FT_UInt DistanceFieldSpread = 8;
        static Definition createDefinition() noexcept;

        FreetypeFont(const std::shared_ptr<Definition>& def, FT_Face face, const std::shared_ptr<FT_LibraryRec_>& library, bx::AllocatorI& alloc) noexcept;
        ~FreetypeFont() noexcept override;

        [[nodiscard]] std::optional<Glyph> getGlyph(char32_t chr) const noexcept override;
        [[nodiscard]] float getLineSize() const noexcept override;
        [[nodiscard]] float getDistanceFieldRange() const noexcept override;
        [[nodiscard]] std::shared_ptr<Texture> getTexture() const noexcept override;
        [[nodiscard]] expected<void, std::string> update(const std::unordered_set<char32_t>& chars) noexcept override;
        [[nodiscard]] uint32_t getRevision() const noexcept override;
        [[nodiscard]] FT_Face getFace() const noexcept;

      private:
        std::shared_ptr<Texture> _texture;
        std::map<char32_t, Glyph> _glyphs;
        std::shared_ptr<Definition> _def;
        FT_Face _face;
        std::shared_ptr<FT_LibraryRec_> _library;
        uint32_t _revision{0};
        std::unordered_set<char32_t> _renderedChars;
        bx::AllocatorI& _alloc;
    };

    class FreetypeFontAtlasGenerator final
    {
      public:
        using Atlas = protobuf::TextureAtlas;
        using Glyph = protobuf::TextureAtlasElement;

        struct ResultData final
        {
            Atlas atlas;
            Image image;
        };

        using Error = std::string;
        using Result = expected<ResultData, Error>;

        FreetypeFontAtlasGenerator(FT_Face face, FT_Library library, bx::AllocatorI& alloc) noexcept;
        FreetypeFontAtlasGenerator& setSize(const glm::uvec2& size) noexcept;
        FreetypeFontAtlasGenerator& setImageFormat(bimg::TextureFormat::Enum format) noexcept;
        FreetypeFontAtlasGenerator& setRenderMode(FT_Render_Mode mode) noexcept;
        glm::uvec2 calcSpace(std::u32string_view chars) noexcept;
        Result operator()(std::u32string_view chars) noexcept;
        Result operator()(std::string_view str) noexcept;

      private:
        FT_Face _face;
        FT_Library _library;
        bx::AllocatorI& _alloc;
        glm::uvec2 _size;
        FT_Render_Mode _renderMode{FT_RENDER_MODE_NORMAL};
        bimg::TextureFormat::Enum _imageFormat{bimg::TextureFormat::A8};

        [[nodiscard]] std::map<char32_t, FT_UInt> getIndices(std::u32string_view chars) const noexcept;
        expected<std::reference_wrapper<const FT_Bitmap>, std::string> renderBitmap(FT_UInt index) noexcept;
    };

    class FreetypeFontFileImporterImpl final
    {
      public:
        using Input = FileImportInput;
        using Effect = FileImportEffect;
        using Config = FileImportConfig;

        FreetypeFontFileImporterImpl() noexcept;
        ~FreetypeFontFileImporterImpl() noexcept;

        const std::string& getName() const noexcept;

        expected<void, std::string> init(OptionalRef<std::ostream> log = nullptr) noexcept;
        expected<void, std::string> shutdown() noexcept;
        expected<Effect, std::string> prepare(const Input& input) noexcept;
        expected<void, std::string> operator()(const Input& input, Config& config) noexcept;

      private:
        using Atlas = protobuf::TextureAtlas;
        FT_Face _face{nullptr};
        FT_Library _library{nullptr};
        bx::DefaultAllocator _alloc;
        std::optional<protobuf::FreetypeFont> _def;
        std::optional<Atlas> _atlas;
        std::optional<Image> _image;
        std::filesystem::path _imagePath;
        std::filesystem::path _atlasPath;
    };

} // namespace darmok