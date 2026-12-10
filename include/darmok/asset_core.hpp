#pragma once

#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/optional_ref.hpp>
#include <darmok/task.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include <bx/allocator.h>
#include <bx/bx.h>
#include <nlohmann/json.hpp>

namespace CLI
{
    class App;
}

namespace darmok
{
    using CmdArgs = std::span<const char*>;

    struct DARMOK_EXPORT FileImportInput final
    {
        std::filesystem::path path;
        std::filesystem::path basePath;

        nlohmann::json config;
        nlohmann::json dirConfig;

        std::vector<std::string> pathMatches;

        [[nodiscard]] std::filesystem::path getRelativePath() const noexcept;
        [[nodiscard]] std::filesystem::path getOutputPath(std::string_view defaultExt = "") const noexcept;
        [[nodiscard]] std::optional<const nlohmann::json> getConfigField(std::string_view key) const noexcept;
    };

    struct DARMOK_EXPORT FileImportOutput final
    {
        std::filesystem::path path;
        bool binary = true;
    };

    using FileImportDependencies = std::unordered_set<std::filesystem::path>;

    struct DARMOK_EXPORT FileImportEffect final
    {
        std::vector<FileImportOutput> outputs;
        FileImportDependencies dependencies;
    };

    struct DARMOK_EXPORT FileImportConfig final
    {
        // empty element if output should be skipped
        std::vector<std::unique_ptr<std::ostream>> outputStreams;

        using FileMap = std::unordered_map<std::filesystem::path, std::filesystem::path>;
        FileMap dependencyOutputs;
    };

    class DARMOK_EXPORT BX_NO_VTABLE IFileTypeImporter
    {
      public:
        using Input = FileImportInput;
        using Effect = FileImportEffect;
        using Config = FileImportConfig;

        virtual ~IFileTypeImporter() = default;
        [[nodiscard]] virtual const std::string& getName() const noexcept = 0;

        virtual expected<void, std::string> init(OptionalRef<std::ostream> log = nullptr) noexcept;
        virtual expected<void, std::string> shutdown() noexcept;
        virtual Task<expected<Effect, std::string>> prepare(std::stop_token stop, const Input& input) noexcept;
        virtual Task<expected<void, std::string>> run(std::stop_token stop, const Input& input, Config& config) noexcept;
    };

    class CommandLineFileImporterImpl;

    struct CommandLineFileImporterConfig
    {
        std::filesystem::path inputPath;
        std::filesystem::path outputPath;
        std::filesystem::path cachePath;
        bool dry = false;
        std::filesystem::path bgfxShadercPath;
        std::vector<std::filesystem::path> bgfxShaderIncludePaths;
        std::vector<std::filesystem::path> slangShaderIncludePaths;
        bool includeShaderDebugInfo = false;
        std::optional<int> shaderOptimizationLevel;

        static const std::string defaultInputPath;
        static const std::string defaultOutputPath;
        static const std::string defaultCachePath;

        void fix(const CLI::App& cli) noexcept;
    };

    class DARMOK_EXPORT BaseCommandLineFileImporter
    {
      public:
        using Config = CommandLineFileImporterConfig;
        using Paths = std::vector<std::filesystem::path>;
        BaseCommandLineFileImporter() noexcept;
        virtual ~BaseCommandLineFileImporter() noexcept;
        int run(const CmdArgs& args) noexcept;
        static void setup(CLI::App& cli, Config& cfg, bool required = false) noexcept;

      protected:
        virtual Task<expected<Paths, std::string>> getOutputPaths(std::stop_token stop, const Config& config) const noexcept = 0;
        virtual Task<bool> import(std::stop_token stop, const Config& config, std::ostream& log) const noexcept = 0;

      private:
        friend class CommandLineFileImporterImpl;
        std::unique_ptr<CommandLineFileImporterImpl> _impl;
    };

    class FileImporterImpl;

    class DARMOK_EXPORT FileImporter final
    {
      public:
        using Paths = std::vector<std::filesystem::path>;

        FileImporter(const std::filesystem::path& inputPath) noexcept;
        ~FileImporter() noexcept;
        FileImporter& setCachePath(const std::filesystem::path& cachePath) noexcept;
        FileImporter& setOutputPath(const std::filesystem::path& outputPath) noexcept;
        FileImporter& addTypeImporter(std::unique_ptr<IFileTypeImporter> importer) noexcept;

        template <typename T, typename... A>
        T& addTypeImporter(A&&... args) noexcept
        {
            auto ptr = new T(std::forward<A>(args)...);
            addTypeImporter(std::unique_ptr<IFileTypeImporter>(ptr));
            return *ptr;
        }

        Task<expected<Paths, std::string>> getOutputPaths(std::stop_token stop) const noexcept;
        Task<bool> run(std::stop_token stop, std::ostream& out) const noexcept;

      private:
        std::unique_ptr<FileImporterImpl> _impl;
    };

    class ProgramFileImporter;
    class SlangProgramFileImporter;

    class DARMOK_EXPORT DarmokCoreAssetFileImporter final
    {
      public:
        using Paths = std::vector<std::filesystem::path>;
        DarmokCoreAssetFileImporter(const CommandLineFileImporterConfig& config);
        DarmokCoreAssetFileImporter(const std::filesystem::path& inputPath);
        DarmokCoreAssetFileImporter& setCachePath(const std::filesystem::path& cachePath) noexcept;
        DarmokCoreAssetFileImporter& setOutputPath(const std::filesystem::path& outputPath) noexcept;
        DarmokCoreAssetFileImporter& setBgfxShadercPath(const std::filesystem::path& path) noexcept;
        DarmokCoreAssetFileImporter& addBgfxShaderIncludePath(const std::filesystem::path& path) noexcept;
        DarmokCoreAssetFileImporter& addSlangShaderIncludePath(const std::filesystem::path& path) noexcept;
        DarmokCoreAssetFileImporter& setIncludeShaderDebugInfo(bool debug) noexcept;
        DarmokCoreAssetFileImporter& setShaderOptimizationLevel(int level) noexcept;
        Task<expected<Paths, std::string>> getOutputPaths(std::stop_token stop) const noexcept;
        Task<bool> run(std::stop_token stop, std::ostream& out) const noexcept;

      private:
        bx::DefaultAllocator _alloc;
        FileImporter _importer;
        ProgramFileImporter& _progImporter;
        SlangProgramFileImporter& _slangImporter;
    };

    class DARMOK_EXPORT CopyFileImporter final : public IFileTypeImporter
    {
      public:
        CopyFileImporter(size_t bufferSize = 4096) noexcept;

        [[nodiscard]] const std::string& getName() const noexcept override;

        Task<expected<Effect, std::string>> prepare(std::stop_token stop, const Input& input) noexcept override;
        Task<expected<void, std::string>> run(std::stop_token stop, const Input& input, Config& config) noexcept override;

      private:
        size_t _bufferSize;
    };
} // namespace darmok
