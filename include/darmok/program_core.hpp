#pragma once

#include <darmok/asset_core.hpp>
#include <darmok/collection.hpp>
#include <darmok/convert.hpp>
#include <darmok/data.hpp>
#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/loader.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/protobuf/program.pb.h>
#include <darmok/varying.hpp>

#include <filesystem>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include <nlohmann/json.hpp>

namespace darmok
{
    class DataView;

    using ProgramDefines = std::unordered_set<std::string>;

    template <>
    struct Converter<bgfx::RendererType::Enum, protobuf::Program::Renderer>
    {
        static bgfx::RendererType::Enum run(const protobuf::Program::Renderer& v) noexcept;
    };

    template <>
    struct Converter<protobuf::Program::Renderer, bgfx::RendererType::Enum>
    {
        static protobuf::Program::Renderer run(const bgfx::RendererType::Enum& v) noexcept;
    };

    class DARMOK_EXPORT ConstProgramDefinitionWrapper
    {
      public:
        using Definition = protobuf::Program;
        using RendererDefinition = protobuf::RendererProgram;
        ConstProgramDefinitionWrapper(const Definition& def) noexcept;

        expected<std::reference_wrapper<const RendererDefinition>, std::string> getCurrent() noexcept;

      private:
        const Definition& _def;

        using RendererProfileMap = std::unordered_map<bgfx::RendererType::Enum, std::string>;
        static const RendererProfileMap _rendererProfileMap;
    };

    class DARMOK_EXPORT ProgramDefinitionWrapper final : public ConstProgramDefinitionWrapper
    {
      public:
        ProgramDefinitionWrapper(Definition& def) noexcept;
        RendererDefinition& getRendererProgram(bgfx::RendererType::Enum renderer) noexcept;

      private:
        Definition& _def;
    };

    class DARMOK_EXPORT ProgramSourceWrapper final
    {
      public:
        using Source = protobuf::ProgramSource;
        ProgramSourceWrapper(Source& src) noexcept;

        expected<void, std::string> read(const std::filesystem::path& path) noexcept;
        expected<void, std::string> read(const nlohmann::ordered_json& json, const std::filesystem::path& basePath) noexcept;

      private:
        Source& _src;
    };

    struct DARMOK_EXPORT ProgramCompilerConfig final
    {
        size_t bufferSize = 4096;
        std::filesystem::path shadercPath;
        using IncludePaths = std::unordered_set<std::filesystem::path>;
        IncludePaths includePaths;
        bool includeDebugInfo = false;
        std::optional<int> optimizationLevel;
        OptionalRef<std::ostream> log;

        struct ReadConfig final
        {
            std::filesystem::path rootPath;
            std::filesystem::path basePath;
        };

        void read(const nlohmann::json& json, const ReadConfig& config) noexcept;
    };

    class DARMOK_EXPORT ProgramCompiler final
    {
      public:
        using Config = ProgramCompilerConfig;
        ProgramCompiler(const Config& config) noexcept;
        expected<protobuf::Program, std::string> operator()(const protobuf::ProgramSource& src) noexcept;

      private:
        Config _config;
    };

    class DARMOK_EXPORT BX_NO_VTABLE IProgramDefinitionLoader : public ILoader<protobuf::Program>
    {
    };
    class DARMOK_EXPORT BX_NO_VTABLE IProgramSourceLoader : public ILoader<protobuf::ProgramSource>
    {
    };
    class DARMOK_EXPORT BX_NO_VTABLE IProgramDefinitionFromSourceLoader : public IFromDefinitionLoader<IProgramDefinitionLoader, protobuf::ProgramSource>
    {
    };

    using DataProgramSourceLoader = DataProtobufLoader<IProgramSourceLoader>;
    using DataProgramDefinitionLoader = DataProtobufLoader<IProgramDefinitionLoader>;

    class DARMOK_EXPORT ProgramSourceLoader final : public DataDecodingLoader<IProgramSourceLoader>
    {
      public:
        ProgramSourceLoader(IDataLoader& dataLoader) noexcept;
        Result decode(const std::filesystem::path& path, Data&& data) noexcept override;

      private:
    };

    class DARMOK_EXPORT ProgramDefinitionFromSourceLoader final : public FromDefinitionLoader<IProgramDefinitionFromSourceLoader, IProgramSourceLoader>
    {
      public:
        ProgramDefinitionFromSourceLoader(IProgramSourceLoader& srcLoader, const ProgramCompilerConfig& compilerConfig) noexcept;

      private:
        Result create(std::shared_ptr<protobuf::ProgramSource> src) noexcept override;
        ProgramCompiler _compiler;
    };

    class ProgramFileImporterImpl;

    class DARMOK_EXPORT ProgramFileImporter final : public IFileTypeImporter
    {
      public:
        ProgramFileImporter() noexcept;
        ~ProgramFileImporter() noexcept override;
        ProgramFileImporter& setShadercPath(const std::filesystem::path& path) noexcept;
        ProgramFileImporter& addIncludePath(const std::filesystem::path& path) noexcept;
        ProgramFileImporter& setIncludeDebugInfo(bool debug) noexcept;
        ProgramFileImporter& setOptimizationLevel(int level) noexcept;

        expected<void, std::string> init(OptionalRef<std::ostream> log = nullptr) noexcept override;
        Task<expected<Effect, std::string>> prepare(std::stop_token stop, const Input& input) noexcept override;
        Task<expected<void, std::string>> run(std::stop_token stop, const Input& input, Config& config) noexcept override;

        [[nodiscard]] const std::string& getName() const noexcept override;

      private:
        std::unique_ptr<ProgramFileImporterImpl> _impl;
    };
} // namespace darmok
