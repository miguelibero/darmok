#pragma once

#include <darmok/asset_core.hpp>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>

#include <filesystem>
#include <iostream>
#include <optional>
#include <regex>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

namespace darmok
{
    class FileImporterImpl final
    {
      public:
        using Input = FileImportInput;
        using Dependencies = FileImportDependencies;
        using Paths = std::vector<std::filesystem::path>;

        FileImporterImpl(const std::filesystem::path& inputPath) noexcept;
        void setCachePath(const std::filesystem::path& cachePath) noexcept;
        void setOutputPath(const std::filesystem::path& outputPath) noexcept;
        void addTypeImporter(std::unique_ptr<IFileTypeImporter> importer) noexcept;
        Task<expected<Paths, std::string>> getOutputPaths(std::stop_token stop) const noexcept;
        Task<bool> run(std::stop_token stop, std::ostream& log) const noexcept;

      private:
        std::filesystem::path _inputPath;
        std::filesystem::path _outputPath;
        std::filesystem::path _cachePath;

        struct FileCacheData final
        {
            std::time_t updateTime;
            std::time_t cacheTime;
        };

        mutable std::unordered_map<std::filesystem::path, FileCacheData> _fileCache;
        mutable std::unordered_map<std::filesystem::path, Dependencies> _fileDependencies;

        struct HeaderConfig final
        {
            bool produceHeaders = false;
            std::string varPrefix;
            std::filesystem::path includeDir;

            bool load(const nlohmann::json& json) noexcept;

          private:
            static const std::string _headerVarPrefixKey;
            static const std::string _produceHeadersKey;
            static const std::string _headerIncludeDirKey;
        };

        struct Operation final
        {
            IFileTypeImporter& importer;
            Input input;
            HeaderConfig headerConfig;
            std::filesystem::path outputPath;
        };

        struct DirConfig final
        {
            std::filesystem::path path;
            nlohmann::json importers;
            std::unordered_map<std::filesystem::path, nlohmann::json> files;
            std::unordered_map<std::filesystem::path, std::vector<std::string>> fileMatches;
            std::optional<HeaderConfig> header;
            std::optional<std::filesystem::path> outputPath;

            expected<void, std::string> load(const std::filesystem::path& inputPath, const Paths& filePaths) noexcept;
            static std::filesystem::path getPath(const std::filesystem::path& path) noexcept;
            static bool isPath(const std::filesystem::path& path) noexcept;

            void updateOperation(Operation& op, const std::string& importerName) const noexcept;

          private:
            static const std::string _configFileName;
            static const std::string _filesKey;
            static const std::string _importersKey;
            static const std::string _includesKey;
            static const std::string _outputPathKey;

            void loadFile(const std::string& key, const nlohmann::json& config, const std::filesystem::path& basePath, const Paths& filePaths) noexcept;
        };

        std::unordered_map<std::filesystem::path, DirConfig> _dirs;

        struct FileConfig final
        {
            std::filesystem::path path;
            nlohmann::json importers;
            expected<void, std::string> load(const std::filesystem::path& inputPath) noexcept;
            expected<void, std::string> load(const nlohmann::json& json) noexcept;
            static nlohmann::json fix(const nlohmann::json& json) noexcept;
            static bool replaceIncludes(nlohmann::json& json, const nlohmann::json& includes) noexcept;
            static std::filesystem::path getPath(const std::filesystem::path& path) noexcept;
            static bool isPath(const std::filesystem::path& path) noexcept;

          private:
            static const std::string _configFileSuffix;
            static const std::string _importersKey;
            static const std::string _includesKey;
            static const std::regex _includePattern;
            static const std::string _includePatternToken;
        };

        std::unordered_map<std::filesystem::path, FileConfig> _files;
        std::unordered_map<std::string, std::unique_ptr<IFileTypeImporter>> _importers;

        Task<expected<std::vector<Operation>, std::string>> getOperations(std::stop_token stop) const noexcept;
        static void mergeConfig(nlohmann::json& json, const nlohmann::json& other) noexcept;
        Task<void> loadDependencies(std::stop_token stop, const std::vector<Operation>& ops) const noexcept;
        expected<void, std::string> sortOperations(std::vector<Operation>& ops) const noexcept;
        Task<void> getDependencies(std::stop_token stop, const std::filesystem::path& path, const std::vector<Operation>& ops, Dependencies& deps) const noexcept;
        std::filesystem::path fixOutputPath(const std::filesystem::path& path, const Operation& op) const noexcept;
        Task<expected<Paths, std::string>> getOutputPaths(std::stop_token stop, const Operation& op) const noexcept;
        static Task<expected<IFileTypeImporter::Effect, std::string>> prepareSafe(std::stop_token stop, IFileTypeImporter& importer, const Input& input) noexcept;
        static Task<expected<void, std::string>> runSafe(std::stop_token stop, IFileTypeImporter& importer, const Input& input, IFileTypeImporter::Config& config) noexcept;

        struct FileImportResult final
        {
            Paths outputPaths;
            bool inputCached = false;
            Paths updatedOutputPaths;
            bool error = false;
        };

        using FileImportResultMap = std::unordered_map<std::filesystem::path, FileImportResult>;

        using DirConfigs = std::vector<OptionalRef<const DirConfig>>;
        DirConfigs getDirConfigs(const std::filesystem::path& path) const noexcept;
        bool addFileCachePath(const std::filesystem::path& path, std::time_t cacheTime = 0) const noexcept;
        Task<FileImportResult> importFile(std::stop_token stop, const Operation& op, std::ostream& log, const FileImportResultMap& fileResults) const noexcept;
        std::filesystem::path getHeaderPath(const std::filesystem::path& path, const std::string& baseName) const noexcept;
        std::filesystem::path getHeaderPath(const std::filesystem::path& path) const noexcept;
        bool loadInput(const std::filesystem::path& path, const Paths& paths) noexcept;
        using PathGroups = std::unordered_map<std::filesystem::path, Paths>;
        PathGroups getPathGroups(const Paths& paths) const noexcept;
        void produceCombinedHeader(const std::filesystem::path& path, const Paths& paths, const std::filesystem::path& includeDir) const noexcept;
        static std::time_t getUpdateTime(const std::filesystem::path& path) noexcept;

        static std::filesystem::path normalizePath(const std::filesystem::path& path) noexcept;
        bool isCached(const std::filesystem::path& path) const noexcept;
        bool isPathCached(const std::filesystem::path& path) const noexcept;
        bool isCacheUpdated() const noexcept;
        expected<void, std::string> writeCache() const noexcept;
        Task<bool> importFiles(std::stop_token stop, std::ostream& log) const noexcept;
    };

    class BaseCommandLineFileImporter;

    class CommandLineFileImporterImpl final
    {
      public:
        using Config = CommandLineFileImporterConfig;
        CommandLineFileImporterImpl(BaseCommandLineFileImporter& importer) noexcept;
        int run(const CmdArgs& args) noexcept;
        static void setup(CLI::App& cli, Config& cfg, bool required) noexcept;

      private:
        BaseCommandLineFileImporter& _importer;
    };
} // namespace darmok
