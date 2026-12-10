#pragma once

#include <map>

#include <darmok/asset_core.hpp>
#include <darmok/texture.hpp>

namespace darmok
{
    namespace PbrTextureUtils
    {
        using Definition = Texture::Definition;
        // the rows are computed concurrently on the queue, without a queue they run inline
        [[nodiscard]] Task<Definition> createAlbedoLutDefinition(std::stop_token stop, OptionalRef<ICallQueue> queue = nullptr, uint16_t size = 256, uint32_t sampleCount = 1024);
        [[nodiscard]] Task<Definition> createBrdfLutDefinition(std::stop_token stop, OptionalRef<ICallQueue> queue = nullptr, uint16_t size = 256, uint32_t sampleCount = 1024);
    } // namespace PbrTextureUtils

    struct GeneratedTextureConfig final
    {
        std::string outputPath;
        uint16_t size = 256;
        uint16_t samples = 1024;

        void parse(const nlohmann::json& json) noexcept;
    };

    class DARMOK_EXPORT GeneratedTexturesFileImporter final : public IFileTypeImporter
    {
      public:
        Task<expected<Effect, std::string>> prepare(std::stop_token stop, const Input& input) noexcept override;
        Task<expected<void, std::string>> run(std::stop_token stop, const Input& input, Config& config) noexcept override;

        [[nodiscard]] const std::string& getName() const noexcept override;

      private:
        using TextureConfig = GeneratedTextureConfig;

        enum class TextureType
        {
            AlbedoLut,
            BrdfLut,
        };

        // ordered by type, the same order the outputs are prepared in
        std::map<TextureType, TextureConfig> _textures;
        using OutputFormat = protobuf::Format;
        OutputFormat _outputFormat = OutputFormat::Binary;
    };

    class DARMOK_EXPORT EnvironmentTextureFileImporter final : public IFileTypeImporter
    {
      public:
        EnvironmentTextureFileImporter(OptionalRef<bx::AllocatorI> alloc = {}) noexcept;
        Task<expected<Effect, std::string>> prepare(std::stop_token stop, const Input& input) noexcept override;
        Task<expected<void, std::string>> run(std::stop_token stop, const Input& input, Config& config) noexcept override;

        [[nodiscard]] const std::string& getName() const noexcept override;

      private:
        using TextureConfig = GeneratedTextureConfig;

        enum class TextureType
        {
            Irradiance,
            Prefiltered,
        };

        OptionalRef<bx::AllocatorI> _alloc;
        bx::DefaultAllocator _defaultAlloc;

        // ordered by type, the same order the outputs are prepared in
        std::map<TextureType, TextureConfig> _textures;
        using OutputFormat = protobuf::Format;
        OutputFormat _outputFormat = OutputFormat::Binary;
    };
} // namespace darmok
