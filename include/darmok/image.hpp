#pragma once

#include <darmok/asset_core.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/glm.hpp>
#include <darmok/image_fwd.hpp>
#include <darmok/loader.hpp>
#include <darmok/multiarray.hpp>
#include <darmok/protobuf/texture.pb.h>

#include <array>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string_view>
#include <unordered_map>

#include <bgfx/bgfx.h>
#include <bimg/bimg.h>
#include <bx/allocator.h>
#include <bx/bx.h>

namespace darmok
{
    class Data;
    class DataView;

    using Pixel = glm::vec4;
    using PixelArray2d = Array2d<Pixel, uint32_t>;
    using PixelArray3d = Array3d<Pixel, uint32_t>;

    class DARMOK_EXPORT Image final
    {
      public:
        using TextureConfig = protobuf::TextureConfig;
        using TextureType = protobuf::Texture::Type;

        Image(const Color& color, bx::AllocatorI& alloc, const glm::uvec2& size = {1, 1}) noexcept;
        Image(const glm::uvec2& size, bx::AllocatorI& alloc, bimg::TextureFormat::Enum format = bimg::TextureFormat::Count) noexcept;
        Image(const PixelArray2d& pixels, bx::AllocatorI& alloc) noexcept;
        Image(const PixelArray3d& cubePixels, bx::AllocatorI& alloc) noexcept;
        Image(bimg::ImageContainer* container) noexcept;
        ~Image() noexcept;
        Image(const Image& other) noexcept;
        Image& operator=(const Image& other) noexcept;
        Image(Image&& other) noexcept;
        Image& operator=(Image&& other) noexcept;

        static expected<Image, std::string> load(DataView data, bx::AllocatorI& alloc, bimg::TextureFormat::Enum format = bimg::TextureFormat::Count) noexcept;
        static expected<Image, std::string> load(const std::array<DataView, 6>& facesData, bx::AllocatorI& alloc, bimg::TextureFormat::Enum format = bimg::TextureFormat::Count) noexcept;

        [[nodiscard]] static uint8_t getMipCountForSize(glm::uint size);

        [[nodiscard]] bool empty() const noexcept;
        [[nodiscard]] glm::uvec2 getSize() const noexcept;
        [[nodiscard]] uint32_t getDepth() const noexcept;
        [[nodiscard]] bool isCubeMap() const noexcept;
        [[nodiscard]] uint8_t getMipCount() const noexcept;
        [[nodiscard]] uint8_t getMaxMipCount() const noexcept;
        [[nodiscard]] uint16_t getLayerCount() const noexcept;
        [[nodiscard]] bimg::TextureFormat::Enum getFormat() const noexcept;
        [[nodiscard]] bgfx::TextureInfo getTextureInfo() const noexcept;
        [[nodiscard]] TextureConfig getTextureConfig() const noexcept;
        [[nodiscard]] DataView getData() const noexcept;
        [[nodiscard]] expected<void, std::string> setData(DataView data) noexcept;
        [[nodiscard]] bool isTextureValid(uint64_t flags) const noexcept;
        [[nodiscard]] TextureType getTextureType() const noexcept;
        [[nodiscard]] bx::AllocatorI& getAllocator() const noexcept;
        [[nodiscard]] expected<void, std::string> encode(ImageEncoding encoding, bx::WriterI& writer) const noexcept;
        [[nodiscard]] expected<Data, std::string> encode(ImageEncoding encoding) const noexcept;
        [[nodiscard]] expected<void, std::string> write(ImageEncoding encoding, std::ostream& stream) const noexcept;

        [[nodiscard]] expected<void, std::string> update(const glm::uvec2& pos, const glm::uvec2& size, DataView data, size_t elmOffset = 0, size_t elmSize = 1) noexcept;
        [[nodiscard]] expected<bimg::ImageMip, std::string> getMip(uint16_t side, uint8_t lod) const noexcept;
        [[nodiscard]] expected<Image, std::string> convertFormat(bimg::TextureFormat::Enum format) const noexcept;
        [[nodiscard]] expected<Image, std::string> generateMips() const noexcept;

        [[nodiscard]] expected<PixelArray2d, std::string> getPixels(uint8_t face = 0, uint8_t lod = 0) const noexcept;
        [[nodiscard]] expected<PixelArray3d, std::string> getCubemapPixels(uint8_t lod = 0) const noexcept;

        [[nodiscard]] static bimg::TextureFormat::Enum readFormat(std::string_view name) noexcept;
        [[nodiscard]] static ImageEncoding readEncoding(std::string_view name) noexcept;
        [[nodiscard]] static ImageEncoding getEncodingForPath(const std::filesystem::path& path) noexcept;

        [[nodiscard]] static glm::vec4 sampleBilinear(const PixelArray2d& pixels, glm::vec2 uv) noexcept;
        [[nodiscard]] static expected<PixelArray2d, std::string> loadMipData(const bimg::ImageMip& mip) noexcept;
        [[nodiscard]] static expected<PixelArray3d, std::string> convertEquirectangularCubemap(const PixelArray2d& pixels) noexcept;

        static void downsampleMip(const bimg::ImageMip& srcMip, bimg::ImageMip& dstMip) noexcept;
        static void copyMip(const bimg::ImageMip& srcMip, bimg::ImageMip& dstMip) noexcept;

      private:
        bimg::ImageContainer* _container;

        void copyContainer(const Image& other) noexcept;
    };

    class DARMOK_EXPORT BX_NO_VTABLE IImageLoader : public ILoader<Image>
    {
    };

    class DARMOK_EXPORT BX_NO_VTABLE IImageConverter
    {
      public:
        virtual ~IImageConverter() = default;
        virtual expected<Image, std::string> operator()(const Image& img) noexcept = 0;
    };

    class IDataLoader;

    class DARMOK_EXPORT ImageLoader final : public DataDecodingLoader<IImageLoader>
    {
      public:
        ImageLoader(IDataLoader& dataLoader, OptionalRef<bx::AllocatorI> alloc = {}) noexcept;
        Result decode(const std::filesystem::path& path, Data&& data) noexcept override;
        ImageLoader& addConverter(IImageConverter& converter) noexcept;
        bool removeConverter(IImageConverter& converter) noexcept;

      private:
        bx::DefaultAllocator _defaultAlloc;
        OptionalRef<bx::AllocatorI> _alloc;
        std::vector<OptionalRef<IImageConverter>> _converters;
    };

    class DARMOK_EXPORT GenerateMipsImageConverter final : public IImageConverter
    {
      public:
        expected<Image, std::string> operator()(const Image& source) noexcept override;
    };

    class DARMOK_EXPORT BaseImageFileImporter final
    {
      public:
        using Input = IFileTypeImporter::Input;

        BaseImageFileImporter(OptionalRef<bx::AllocatorI> alloc = {});

        expected<void, std::string> prepare(const Input& input) noexcept;
        [[nodiscard]] FileImportDependencies getDependencies() const noexcept;
        expected<Image, std::string> operator()(const Input& input) noexcept;

      private:
        bx::DefaultAllocator _defaultAlloc;
        OptionalRef<bx::AllocatorI> _alloc;
        bool _convertCubemap{false};
        bool _generateMips{true};
        bimg::TextureFormat::Enum _format{bimg::TextureFormat::Count};
        std::optional<std::array<std::filesystem::path, 6>> _cubemapFaces;
    };

    class DARMOK_EXPORT ImageFileImporter final : public IFileTypeImporter
    {
      public:
        ImageFileImporter(OptionalRef<bx::AllocatorI> alloc = {}) noexcept;
        [[nodiscard]] const std::string& getName() const noexcept override;

        Task<expected<Effect, std::string>> prepare(std::stop_token stop, const Input& input) noexcept override;
        Task<expected<void, std::string>> run(std::stop_token stop, const Input& input, Config& config) noexcept override;

      private:
        BaseImageFileImporter _base;
        ImageEncoding _outputEncoding;
    };
} // namespace darmok
