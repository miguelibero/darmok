#pragma once

#include <darmok/asset_core.hpp>
#include <darmok/export.h>
#include <darmok/optional_ref.hpp>
#include <darmok/program.hpp>
#include <darmok/protobuf/assimp.pb.h>
#include <darmok/scene_serialize.hpp>
#include <darmok/varying.hpp>

#include <filesystem>
#include <memory>
#include <regex>
#include <string>
#include <unordered_set>
#include <vector>

namespace bx
{
    struct AllocatorI;
}

struct aiScene;

namespace darmok
{
    class IDataLoader;
    class ITextureSourceLoader;
    class IProgramSourceLoader;
    class IImageLoader;
    class IProgramLoader;
    class Image;
    class Data;
    class VertexDataWriter;

    namespace protobuf
    {
        class AssimpSceneImportConfig;
        class Scene;
    } // namespace protobuf

    class AssimpSceneDefinitionConverterImpl;

    class AssimpSceneDefinitionConverter final
    {
      public:
        using ImportConfig = protobuf::AssimpSceneImportConfig;
        using Definition = protobuf::Scene;

        AssimpSceneDefinitionConverter(const aiScene& assimpScene, Definition& sceneDef, const ImportConfig& config,
                                       bx::AllocatorI& alloc, OptionalRef<ITextureSourceLoader> texLoader = nullptr, OptionalRef<IProgramSourceLoader> progLoader = nullptr) noexcept;
        ~AssimpSceneDefinitionConverter() noexcept;
        static std::vector<std::string> getDependencies(const aiScene& scene) noexcept;
        AssimpSceneDefinitionConverter& addTexture(const std::string& path, const protobuf::TextureSource& source) noexcept;
        [[nodiscard]] LoadProgress& getProgress() noexcept;
        AssimpSceneDefinitionConverter& setWorkCallQueue(OptionalRef<ICallQueue> queue) noexcept;
        Task<expected<void, std::string>> run(std::stop_token stop) noexcept;

      private:
        std::unique_ptr<AssimpSceneDefinitionConverterImpl> _impl;
    };

    class AssimpSceneDefinitionLoaderImpl;

    class DARMOK_EXPORT AssimpSceneDefinitionLoader final : public DataDecodingLoader<ISceneDefinitionLoader>
    {
      public:
        using Config = protobuf::AssimpSceneImportConfig;
        using Model = protobuf::Scene;

        AssimpSceneDefinitionLoader(IDataLoader& dataLoader, bx::AllocatorI& allocator, OptionalRef<ITextureSourceLoader> texLoader = nullptr) noexcept;
        ~AssimpSceneDefinitionLoader() noexcept override;
        AssimpSceneDefinitionLoader& setConfig(const Config& config) noexcept;
        [[nodiscard]] bool supports(const std::filesystem::path& path) const noexcept;
        Result decode(const std::filesystem::path& path, Data&& data) noexcept override;
        [[nodiscard]] Task<Result> loadAsync(std::stop_token stop, std::filesystem::path path) noexcept override;

      private:
        std::unique_ptr<AssimpSceneDefinitionLoaderImpl> _impl;
    };

    class AssimpSceneFileImporterImpl;

    class DARMOK_EXPORT AssimpSceneFileImporter final : public IFileTypeImporter
    {
      public:
        using Config = FileImportConfig;
        AssimpSceneFileImporter(bx::AllocatorI& alloc) noexcept;
        ~AssimpSceneFileImporter() noexcept override;

        [[nodiscard]] const std::string& getName() const noexcept override;
        Task<expected<Effect, std::string>> prepare(std::stop_token stop, const Input& input) noexcept override;
        Task<expected<void, std::string>> run(std::stop_token stop, const Input& input, Config& config) noexcept override;

        AssimpSceneFileImporter& setBgfxShadercPath(const std::filesystem::path& path) noexcept;
        AssimpSceneFileImporter& addBgfxShaderIncludePath(const std::filesystem::path& path) noexcept;
        AssimpSceneFileImporter& addSlangShaderIncludePath(const std::filesystem::path& path) noexcept;

      private:
        std::unique_ptr<AssimpSceneFileImporterImpl> _impl;
    };
} // namespace darmok
