#include "detail/program_core.hpp"
#include <darmok/data_stream.hpp>
#include <darmok/program_core.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/stream.hpp>
#include <darmok/string.hpp>

#include <algorithm>
#include <bgfx/bgfx.h>
#include <bx/platform.h>
#include <cstddef>
#include <darmok/collection.hpp>
#include <darmok/convert.hpp>
#include <darmok/data.hpp>
#include <darmok/expected.hpp>
#include <darmok/loader.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/program.pb.h>
#include <darmok/task.hpp>
#include <darmok/utils.hpp>
#include <darmok/varying.hpp>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <google/protobuf/repeated_ptr_field.h>
#include <istream>
#include <magic_enum/magic_enum_format.hpp>
#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <ostream>
#include <regex>
#include <sstream>
#include <stop_token>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace darmok
{
    bgfx::RendererType::Enum Converter<bgfx::RendererType::Enum, protobuf::Program::Renderer>::run(const protobuf::Program::Renderer& v) noexcept
    {
        switch(v)
        {
        case protobuf::Program::Direct3D11:
            return bgfx::RendererType::Direct3D11;
        case protobuf::Program::Direct3D12:
            return bgfx::RendererType::Direct3D12;
        case protobuf::Program::Metal:
            return bgfx::RendererType::Metal;
        case protobuf::Program::OpenGLES:
            return bgfx::RendererType::OpenGLES;
        case protobuf::Program::OpenGL:
            return bgfx::RendererType::OpenGL;
        case protobuf::Program::Vulkan:
            return bgfx::RendererType::Vulkan;
        default:
            break;
        }
        return bgfx::RendererType::Noop;
    }

    protobuf::Program::Renderer Converter<protobuf::Program::Renderer, bgfx::RendererType::Enum>::run(const bgfx::RendererType::Enum& v) noexcept
    {
        switch(v)
        {
        case bgfx::RendererType::Direct3D11:
            return protobuf::Program::Direct3D11;
        case bgfx::RendererType::Direct3D12:
            return protobuf::Program::Direct3D12;
        case bgfx::RendererType::Metal:
            return protobuf::Program::Metal;
        case bgfx::RendererType::OpenGLES:
            return protobuf::Program::OpenGLES;
        case bgfx::RendererType::OpenGL:
            return protobuf::Program::OpenGL;
        case bgfx::RendererType::Vulkan:
            return protobuf::Program::Vulkan;
        default:
            break;
        }
        return protobuf::Program::Unknown;
    }

    ConstProgramDefinitionWrapper::ConstProgramDefinitionWrapper(const Definition& def) noexcept
        : _def{def}
    {
    }

    expected<std::reference_wrapper<const ConstProgramDefinitionWrapper::RendererDefinition>, std::string> ConstProgramDefinitionWrapper::getCurrent() noexcept
    {
        auto const render = bgfx::getRendererType();
        auto const protoRender = darmok::convert<protobuf::Program::Renderer>(render);

        for(const auto& rendererProgram : _def.renderers())
        {
            if(rendererProgram.renderer() == protoRender)
            {
                return rendererProgram;
            }
        }
        return unexpected{StringUtils::format("renderer {} not found", render)};
    }

    ProgramDefinitionWrapper::ProgramDefinitionWrapper(Definition& def) noexcept
        : ConstProgramDefinitionWrapper(def), _def{def}
    {
    }

    ProgramDefinitionWrapper::RendererDefinition& ProgramDefinitionWrapper::getRendererProgram(bgfx::RendererType::Enum renderer) noexcept
    {
        auto const protoRenderer = darmok::convert<protobuf::Program::Renderer>(renderer);
        OptionalRef<protobuf::RendererProgram> rendererProgram;
        for(auto& r : *_def.mutable_renderers())
        {
            if(r.renderer() == protoRenderer)
            {
                rendererProgram = r;
                break;
            }
        }
        if(!rendererProgram)
        {
            rendererProgram = _def.add_renderers();
            rendererProgram->set_renderer(protoRenderer);
        }
        return *rendererProgram;
    }

    ProgramSourceWrapper::ProgramSourceWrapper(Source& src) noexcept
        : _src{src}
    {
    }

    expected<void, std::string> ProgramSourceWrapper::read(const std::filesystem::path& path) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto jsonResult = StreamUtils::parseJson(path);
            if(!jsonResult)
            {
                return unexpected{jsonResult.error()};
            }
            auto const basePath = path.parent_path();
            return read(*jsonResult, basePath);
        });
    }

    expected<void, std::string> ProgramSourceWrapper::read(const nlohmann::ordered_json& json, const std::filesystem::path& basePath) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto itr = json.find("name");
            if(itr != json.end())
            {
                _src.set_name(itr->get<std::string>());
            }
            itr = json.find("vertexShader");
            if(itr != json.end())
            {
                auto const vertPath = basePath / itr->get<std::string>();
                auto readResult = StreamUtils::readString(vertPath);
                if(!readResult)
                {
                    return unexpected{readResult.error()};
                }
                *_src.mutable_vertex_shader() = std::move(readResult).value();
            }
            itr = json.find("fragmentShader");
            if(itr != json.end())
            {
                auto const fragPath = basePath / itr->get<std::string>();
                auto readResult = StreamUtils::readString(fragPath);
                if(!readResult)
                {
                    return unexpected{readResult.error()};
                }
                *_src.mutable_fragment_shader() = std::move(readResult).value();
            }
            expected<void, std::string> result;
            itr = json.find("varyingDef");
            VaryingDefinitionWrapper varying{*_src.mutable_varying()};
            if(itr != json.end())
            {
                if(itr->is_string())
                {
                    auto const varyingPath = basePath / itr->get<std::string>();
                    result = std::move(varying.read(varyingPath));
                }
                else
                {
                    result = std::move(varying.read(*itr));
                }
            }
            else
            {
                result = std::move(varying.read(json));
            }
            return result;
        });
    }

    ShaderParser::ShaderParser(IncludePaths includePaths) noexcept
        : _includePaths{std::move(includePaths)}
    {
    }

    ShaderType ShaderParser::getType(const std::string& name) noexcept
    {
        auto const lowerName = StringUtils::toLower(name);
        if(lowerName == "vertex")
        {
            return ShaderType::Vertex;
        }
        if(lowerName == "fragment")
        {
            return ShaderType::Fragment;
        }
        if(lowerName == "compute")
        {
            return ShaderType::Compute;
        }
        return ShaderType::Unknown;
    }

    std::string ShaderParser::getTypeName(ShaderType type) noexcept
    {
        switch(type)
        {
        case ShaderType::Vertex:
            return "vertex";
        case ShaderType::Fragment:
            return "fragment";
        case ShaderType::Compute:
            return "compute";
        default:
            return "";
        }
    }

    const std::unordered_map<bgfx::RendererType::Enum, std::string> ShaderParser::_rendererExtensions{

        {bgfx::RendererType::Direct3D11, ".dx11"},
        {bgfx::RendererType::Direct3D12, ".dx12"},
        {bgfx::RendererType::Metal, ".mtl"},
        {bgfx::RendererType::OpenGLES, ".essl"},
        {bgfx::RendererType::OpenGL, ".glsl"},
        {bgfx::RendererType::Vulkan, ".spv"},
    };

    const std::regex ShaderParser::_includeRegex = std::regex("#include <([^>]+)>");

    std::optional<std::filesystem::path> ShaderParser::readDependency(const std::string& line) const noexcept
    {
        std::smatch match;
        if(!std::regex_search(line, match, _includeRegex))
        {
            return std::nullopt;
        }
        auto const name = match[1].str();
        for(const auto& include : _includePaths)
        {
            auto path = include / name;
            if(std::filesystem::exists(path))
            {
                return path;
            }
        }
        return std::nullopt;
    }

    size_t ShaderParser::getDependencies(std::istream& in, Dependencies& deps) const noexcept
    {
        std::unordered_set<std::filesystem::path> checkedPaths;
        return getDependencies(in, deps, checkedPaths);
    }

    size_t ShaderParser::getDependencies(std::istream& in, Dependencies& deps, std::unordered_set<std::filesystem::path>& checkedPaths) const noexcept
    {
        std::string line;
        size_t count = 0;
        while(std::getline(in, line))
        {
            if(auto path = readDependency(line))
            {
                if(deps.insert(*path).second)
                {
                    count++;
                }
            }
        }
        // the recursion adds to deps, so iterate over a snapshot
        const std::vector<std::filesystem::path> snapshot{deps.begin(), deps.end()};
        for(const auto& path : snapshot)
        {
            if(checkedPaths.contains(path))
            {
                continue;
            }
            checkedPaths.insert(path);
            std::ifstream in(path);
            count += getDependencies(in, deps, checkedPaths);
        }
        return count;
    }

    const std::regex ShaderParser::_ifdefRegex = std::regex("#(if|ifdef|ifndef) !?([^\\s]+)");
    const std::string ShaderParser::_definePrefix = "DARMOK_VARIANT_";

    std::optional<std::string> ShaderParser::readDefine(const std::string& line) noexcept
    {
        std::smatch match;
        if(!std::regex_search(line, match, _ifdefRegex))
        {
            return std::nullopt;
        }
        auto const define = match[2].str();
        if(!define.starts_with(_definePrefix))
        {
            return std::nullopt;
        }
        return define.substr(_definePrefix.size());
    }

    size_t ShaderParser::getDefines(std::istream& in, Defines& defines) const noexcept
    {
        std::unordered_set<std::filesystem::path> checkedPaths;
        return getDefines(in, defines, checkedPaths);
    }

    size_t ShaderParser::getDefines(std::istream& in, Defines& defines, std::unordered_set<std::filesystem::path>& checkedPaths) const noexcept
    {
        std::string line;
        size_t count = 0;

        Dependencies deps;
        while(std::getline(in, line))
        {
            if(auto define = readDefine(line))
            {
                if(defines.insert(*define).second)
                {
                    count++;
                }
            }
            else if(auto path = readDependency(line))
            {
                deps.insert(*path);
            }
        }
        for(const auto& path : deps)
        {
            if(checkedPaths.contains(path))
            {
                continue;
            }
            checkedPaths.insert(path);
            std::ifstream in{path};
            count += getDefines(in, defines, checkedPaths);
        }
        return count;
    }

    std::string ShaderParser::getDefinesArgument(const Defines& defines) noexcept
    {
        std::vector<std::string> realDefines;
        realDefines.reserve(defines.size());
        for(const auto& define : defines)
        {
            realDefines.push_back(_definePrefix + define);
        }
        return StringUtils::join(",", realDefines);
    }

    std::string ShaderParser::getRendererProfile(bgfx::RendererType::Enum renderer) noexcept
    {
        auto const itr = _rendererProfiles.find(renderer);
        if(itr != _rendererProfiles.end())
        {
            return itr->second;
        }
        return "";
    }

    const std::string ShaderParser::_enableDefineSuffix = "_enabled";

    ShaderType ShaderParser::getType(const std::filesystem::path& path) noexcept
    {
        auto const exts = StringUtils::split('.', path.extension().string());
        for(auto const& ext : exts)
        {
            auto const type = getType(ext);
            if(type != ShaderType::Unknown)
            {
                return type;
            }
        }
        return ShaderType::Unknown;
    }

    const ShaderParser::RendererProfileMap ShaderParser::_rendererProfiles = {
        {bgfx::RendererType::Direct3D11, "s_5_0"},
        {bgfx::RendererType::Direct3D12, "s_5_0"},
        {bgfx::RendererType::Metal, "metal"},
        {bgfx::RendererType::OpenGLES, "300_es"},
        {bgfx::RendererType::OpenGL, "430"},
        {bgfx::RendererType::Vulkan, "spirv"},
    };

    const std::vector<bgfx::RendererType::Enum> ShaderParser::_renderers = {
#if BX_PLATFORM_WINDOWS
        bgfx::RendererType::Direct3D11,
        bgfx::RendererType::Direct3D12,
        bgfx::RendererType::Vulkan,
#elif BX_PLATFORM_OSX
        bgfx::RendererType::Metal,
#elif BX_PLATFORM_LINUX
        bgfx::RendererType::Vulkan,
#endif
        bgfx::RendererType::OpenGL,
        bgfx::RendererType::OpenGLES,
    };

    expected<std::vector<ShaderParser::CompilerOperation>, std::string> ShaderParser::prepareCompilerOperations(const CompilerConfig& config, const DataView& shader, const std::filesystem::path& baseOutputPath) const noexcept
    {
        if(config.path.empty())
        {
            return unexpected<std::string>{"empty path"};
        }
        auto result = shader.write(config.path);
        if(!result)
        {
            return unexpected{std::string{"error writing shader: "} + result.error()};
        }
        ShaderDefines defines;
        DataInputStream in{shader};
        getDefines(in, defines);
        return getCompilerOperations(config, defines, baseOutputPath);
    }

    std::vector<ShaderParser::CompilerOperation> ShaderParser::getCompilerOperations(const CompilerConfig& config, const Defines& defines, const std::filesystem::path& baseOutputPath) noexcept
    {
        auto const defineCombs = CollectionUtils::combinations(defines);
        std::vector<CompilerOperation> ops;

        auto baseOutputStr = baseOutputPath.string();
        if(baseOutputStr.empty())
        {
            baseOutputStr = config.path.string() + ".";
        }

        for(const auto& renderer : _renderers)
        {
            auto const itr = _rendererProfiles.find(renderer);
            if(itr != _rendererProfiles.end())
            {
                const auto& profile = itr->second;
                std::string profileExt = "." + profile;
                auto const itr = _rendererExtensions.find(renderer);
                if(itr != _rendererExtensions.end())
                {
                    profileExt = itr->second;
                }
                for(auto const& defines : defineCombs)
                {
                    CompilerOperation op{
                        .renderer = renderer,
                        .profile = profile,
                        .defines = defines,
                    };
                    op.outputPath = baseOutputStr + getDefaultOutputFile(config, op).string();
                    ops.push_back(std::move(op));
                }
            }
        }
        return ops;
    }

    expected<std::reference_wrapper<protobuf::Shader>, std::string> ShaderParser::getShader(protobuf::Program& def, ShaderType shaderType, const CompilerOperation& op) noexcept
    {
        auto& rendererProgram = ProgramDefinitionWrapper{def}.getRendererProgram(op.renderer);

        google::protobuf::RepeatedPtrField<protobuf::Shader>* shaders = nullptr;

        switch(shaderType)
        {
        case ShaderType::Fragment:
            shaders = rendererProgram.mutable_fragment_shaders();
            break;
        case ShaderType::Vertex:
            shaders = rendererProgram.mutable_vertex_shaders();
            break;
        default:
            return unexpected<std::string>{"unsupported shader type"};
        }

        auto const itr2 = std::find_if(shaders->begin(), shaders->end(), [&op](auto& shader)
        {
            return shader.defines() == op.defines;
        });
        if(itr2 != shaders->end())
        {
            return *itr2;
        }
        auto& shader = *shaders->Add();
        for(const auto& define : op.defines)
        {
            *shader.add_defines() = define;
        }

        return shader;
    }

    std::filesystem::path ShaderParser::getDefaultOutputFile(const CompilerConfig& /*config*/, const CompilerOperation& op) noexcept
    {
        auto suffix = StringUtils::join("-", op.defines.begin(), op.defines.end(), [](std::string define)
        {
            define = StringUtils::toLower(define);
            if(define.ends_with(_enableDefineSuffix))
            {
                define = define.substr(0, define.size() - _enableDefineSuffix.size());
            }
            return define;
        });
        if(!suffix.empty())
        {
            suffix = "-" + suffix;
        }
        return suffix + op.profile + std::string{protobuf::getExtension()};
    }

    ShaderCompiler::ShaderCompiler(Config config) noexcept
        : _config{std::move(config)}
    {
    }

    std::optional<ShaderCompiler::PlatformType> ShaderCompiler::getDefaultPlatform() noexcept
    {
#if BX_PLATFORM_WINDOWS
        return PlatformType::Windows;
#elif BX_PLATFORM_OSX
        return PlatformType::Osx;
#else
        return std::nullopt;
#endif
    }

    expected<void, std::string> ShaderCompiler::operator()(const Operation& op) const noexcept
    {
        if(!std::filesystem::exists(_config.programConfig.shadercPath))
        {
            return unexpected{"could not find shaderc"};
        }
        std::filesystem::path varyingPath = _config.varyingPath;
        auto inputDir = _config.path.parent_path();
        if(varyingPath.empty())
        {
            varyingPath = inputDir / (_config.path.stem().string() + ".varyingdef");
        }
        auto shaderType = _config.type;
        if(shaderType == ShaderType::Unknown)
        {
            shaderType = ShaderParser::getType(_config.path);
        }
        auto outputPath = op.outputPath;
        if(outputPath.empty())
        {
            outputPath = _config.path.parent_path() / ShaderParser::getDefaultOutputFile(_config, op);
        }
        std::vector<Exec::Arg> args{
            _config.programConfig.shadercPath,
            "-p",
            op.profile,
            "-f",
            _config.path,
            "-o",
            outputPath,
            "--type",
            ShaderParser::getTypeName(shaderType),
            "--varyingdef",
            varyingPath,
        };

        if(_config.includeDebugInfo)
        {
            args.emplace_back("--debug");
        }
        if(auto level = _config.optimizationLevel)
        {
            args.emplace_back("-O");
            args.emplace_back(std::to_string(*level));
        }

        auto const getPlatformArg = [](PlatformType plat)
        {
            switch(plat)
            {
            case PlatformType::Android:
                return "android";
            case PlatformType::Emscripten:
                return "asm.js";
            case PlatformType::Ios:
                return "ios";
            case PlatformType::Linux:
                return "linux";
            case PlatformType::Osx:
                return "osx";
            case PlatformType::Orbis:
                return "orbis";
            case PlatformType::Windows:
                return "windows";
            default:
                break;
            }
            return "";
        };

        auto plat = _config.platform;
        if(!plat)
        {
            plat = getDefaultPlatform();
        }
        if(plat)
        {
            args.emplace_back("--platform");
            args.emplace_back(getPlatformArg(*plat));
        }

#ifdef _DEBUG
        args.emplace_back("--debug");
#endif
        if(!op.defines.empty())
        {
            args.emplace_back("--define");
            args.emplace_back(ShaderParser::getDefinesArgument(op.defines));
        }

        if(!inputDir.empty())
        {
            args.emplace_back("-i");
            args.emplace_back(inputDir);
        }

        for(const auto& include : _config.programConfig.includePaths)
        {
            args.emplace_back("-i");
            args.emplace_back(std::filesystem::absolute(include));
        }

        auto const r = Exec::run(args);
        if(r.returnCode != 0 || StringUtils::contains(r.out, "Failed to build shader."))
        {
            if(auto const log = _config.programConfig.log)
            {
                *log << "shaderc cmd:" << '\n';
                *log << Exec::argsToString(args) << '\n';
                *log << "shaderc output:" << '\n';
                *log << r.out;
                *log << "shaderc error output:" << '\n';
                *log << r.err;
            }
            return unexpected{"failed to build shader"};
        }
        return {};
    }

    expected<void, std::string> ProgramFileImporterImpl::readSource(Source& src, const nlohmann::ordered_json& json, const std::filesystem::path& path) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            // maybe switch to arrays to avoid ordered_json
            auto const basePath = path.parent_path();
            ProgramSourceWrapper srcWrapper{src};
            if(std::filesystem::is_regular_file(path) && path.extension() == ".json")
            {
                auto pathJsonResult = StreamUtils::parseOrderedJson(path);
                if(!pathJsonResult)
                {
                    return unexpected{pathJsonResult.error()};
                }
                auto result = srcWrapper.read(*pathJsonResult, basePath);
                if(!result)
                {
                    return result;
                }
            }

            auto result = srcWrapper.read(json, basePath);
            if(!result)
            {
                return result;
            }

            auto const fileName = path.filename();
            auto stem = fileName.stem().string();
            stem = stem.substr(0, stem.find_first_of('.'));

            if(src.name().empty())
            {
                src.set_name(stem);
            }
            if(src.vertex_shader().empty())
            {
                auto const vertPath = basePath / (stem + ".vertex.sc");
                auto readResult = StreamUtils::readString(vertPath);
                if(!readResult)
                {
                    return unexpected{readResult.error()};
                }
                *src.mutable_vertex_shader() = std::move(readResult).value();
            }
            if(src.fragment_shader().empty())
            {
                auto const fragPath = basePath / (stem + ".fragment.sc");
                auto readResult = StreamUtils::readString(fragPath);
                if(!readResult)
                {
                    return unexpected{readResult.error()};
                }
                *src.mutable_fragment_shader() = std::move(readResult).value();
            }
            if(!src.has_varying())
            {
                auto const varyingPath = basePath / (stem + ".varyingdef");
                VaryingDefinitionWrapper varying{*src.mutable_varying()};
                auto result = varying.read(varyingPath);
                if(!result)
                {
                    return result;
                }
            }

            return {};
        });
    }

    void ProgramCompilerConfig::read(const nlohmann::json& json, const ReadConfig& config) noexcept
    {
        StreamUtils::tryLog([&]
        {
            auto const fixPath = [&config](const std::filesystem::path& path)
            {
                if(path.string().starts_with("/"))
                {
                    return config.rootPath / path.relative_path();
                }
                return config.basePath / path;
            };
            auto itr = json.find("includeDirs");
            if(itr != json.end())
            {
                for(std::filesystem::path const path : *itr)
                {
                    includePaths.insert(fixPath(path));
                }
            }
            if(!config.rootPath.empty())
            {
                includePaths.insert(config.rootPath);
            }
            if(!config.basePath.empty())
            {
                includePaths.insert(config.basePath);
            }

            itr = json.find("shadercPath");
            if(itr != json.end())
            {
                shadercPath = fixPath(*itr);
            }
        });
    }

    ProgramCompiler::ProgramCompiler(Config config) noexcept
        : _config{std::move(config)}
    {
    }

    expected<protobuf::Program, std::string> ProgramCompiler::operator()(const protobuf::ProgramSource& src) noexcept
    {
        protobuf::Program def;
        def.set_name(src.name());
        *def.mutable_varying() = src.varying();
        std::string const prefix = "darmok." + src.name() + ".";
        auto const varyingDefPath = getTempPath(prefix + "varyingdef.");
        ConstVaryingDefinitionWrapper varying{src.varying()};
        varying.writeBgfx(varyingDefPath);

        ShaderCompilerConfig shaderConfig{
            .programConfig = _config,
            .varyingPath = varyingDefPath,
            .includeDebugInfo = _config.includeDebugInfo,
            .optimizationLevel = _config.optimizationLevel,
        };
        ShaderParser shaderParser{_config.includePaths};

        auto const compileShaders = [&](DataView srcData) -> std::optional<std::string>
        {
            auto opsResult = shaderParser.prepareCompilerOperations(shaderConfig, srcData);
            if(!opsResult)
            {
                return opsResult.error();
            }
            ShaderCompiler const shaderCompiler{shaderConfig};
            for(auto const& op : *opsResult)
            {
                auto compileResult = shaderCompiler(op);
                if(!compileResult)
                {
                    return StringUtils::format("compiling {} profile {}: {}", shaderConfig.type, op.profile, compileResult.error());
                }
                auto shaderResult = ShaderParser::getShader(def, shaderConfig.type, op);
                if(!shaderResult)
                {
                    return StringUtils::format("getting shader {} profile {}: {}", shaderConfig.type, op.profile, shaderResult.error());
                }
                auto readResult = StreamUtils::readString(op.outputPath);
                if(!readResult)
                {
                    return StringUtils::format("reading file {}: {}", op.outputPath.string(), readResult.error());
                }
                auto& shader = (*shaderResult).get();
                *shader.mutable_data() = std::move(readResult).value();
                std::filesystem::remove(op.outputPath);
            }
            std::filesystem::remove(shaderConfig.path);
            return std::nullopt;
        };

        shaderConfig.type = ShaderType::Fragment;
        shaderConfig.path = getTempPath(prefix + "fragment.");
        auto error = compileShaders(DataView{src.fragment_shader()});
        if(error)
        {
            return unexpected{*error};
        }

        shaderConfig.type = ShaderType::Vertex;
        shaderConfig.path = getTempPath(prefix + "vertex.");
        error = compileShaders(DataView{src.vertex_shader()});
        if(error)
        {
            return unexpected{*error};
        }

        std::filesystem::remove(varyingDefPath);

        return def;
    }

    ProgramFileImporterImpl::ProgramFileImporterImpl(size_t defaultBufferSize) noexcept
        : _defaultConfig{.bufferSize = defaultBufferSize}
    {
    }

    void ProgramFileImporterImpl::setShadercPath(const std::filesystem::path& path) noexcept
    {
        _defaultConfig.shadercPath = path;
    }

    void ProgramFileImporterImpl::addIncludePath(const std::filesystem::path& path) noexcept
    {
        _defaultConfig.includePaths.insert(path);
    }

    void ProgramFileImporterImpl::setIncludeDebugInfo(bool debug) noexcept
    {
        _defaultConfig.includeDebugInfo = debug;
    }

    void ProgramFileImporterImpl::setOptimizationLevel(int level) noexcept
    {
        _defaultConfig.optimizationLevel = level;
    }

    expected<void, std::string> ProgramFileImporterImpl::init(OptionalRef<std::ostream> log) noexcept
    {
        _defaultConfig.log = log;
        return {};
    }

    expected<ProgramFileImporterImpl::Effect, std::string> ProgramFileImporterImpl::prepare(const Input& input) noexcept
    {
        return catchExceptions([&] -> expected<ProgramFileImporterImpl::Effect, std::string>
        {
            Effect effect;
            if(input.config.is_null())
            {
                if(!input.path.string().ends_with(".program.json"))
                {
                    return effect;
                }
            }

            _config = _defaultConfig;
            ProgramCompilerConfig::ReadConfig const readConfig{
                .rootPath = input.basePath,
                .basePath = input.basePath / input.getRelativePath().parent_path(),
            };

            _config->read(input.dirConfig, readConfig);
            _config->read(input.config, readConfig);

            _src.emplace();
            auto const result = readSource(*_src, input.config, input.path);
            if(!result)
            {
                return effect;
            }

            effect.outputs.emplace_back(input.getOutputPath(protobuf::getExtension()), true);

            ShaderParser const parser{_config ? _config->includePaths : ShaderParser::IncludePaths{}};
            {
                std::istringstream in{_src->vertex_shader()};
                parser.getDependencies(in, effect.dependencies);
            }
            {
                std::istringstream in{_src->fragment_shader()};
                parser.getDependencies(in, effect.dependencies);
            }
            return effect;
        });
    }

    expected<void, std::string> ProgramFileImporterImpl::operator()(const Input& input, ImportConfig& config) noexcept
    {
        if(!_src || !_config)
        {
            return {};
        }

        ProgramCompiler compiler{*_config};
        auto compileResult = compiler(_src.value());
        if(!compileResult)
        {
            return unexpected{"failed to compile program: " + compileResult.error()};
        }
        auto const& def = *compileResult;
        auto const format = protobuf::getPathFormat(input.getOutputPath());

        for(auto& optOut : config.outputStreams)
        {
            if(!optOut)
            {
                continue;
            }
            auto const writeResult = protobuf::write(def, *optOut, format);
            if(!writeResult)
            {
                return unexpected{"failed to write program file"};
            }
        }
        return {};
    }

    const std::string& ProgramFileImporterImpl::getName() const noexcept
    {
        static const std::string name{"program"};
        return name;
    }

    ProgramSourceLoader::ProgramSourceLoader(IDataLoader& dataLoader) noexcept
        : DataDecodingLoader<IProgramSourceLoader>{dataLoader}
    {
    }

    ProgramSourceLoader::Result ProgramSourceLoader::decode(const std::filesystem::path& path, Data&& data) noexcept
    {
        auto jsonResult = StringUtils::parseOrderedJson(data.toString());
        if(!jsonResult)
        {
            return unexpected{jsonResult.error()};
        }

        auto src = std::make_shared<protobuf::ProgramSource>();
        auto readResult = ProgramSourceWrapper{*src}.read(*jsonResult, path.parent_path());
        if(!readResult)
        {
            return unexpected{readResult.error()};
        }

        return src;
    }

    ProgramDefinitionFromSourceLoader::ProgramDefinitionFromSourceLoader(IProgramSourceLoader& srcLoader, const ProgramCompilerConfig& compilerConfig) noexcept
        : FromDefinitionLoader{srcLoader}, _compiler{compilerConfig}
    {
    }

    ProgramDefinitionFromSourceLoader::Result ProgramDefinitionFromSourceLoader::create(std::shared_ptr<protobuf::ProgramSource> src) noexcept
    {
        auto result = _compiler(*src);
        if(!result)
        {
            return unexpected{result.error()};
        }
        return std::make_shared<protobuf::Program>(std::move(*result));
    }

    ProgramFileImporter::ProgramFileImporter() noexcept
        : _impl{std::make_unique<ProgramFileImporterImpl>()}
    {
    }

    ProgramFileImporter::~ProgramFileImporter() noexcept = default;

    ProgramFileImporter& ProgramFileImporter::setShadercPath(const std::filesystem::path& path) noexcept
    {
        _impl->setShadercPath(path);
        return *this;
    }

    ProgramFileImporter& ProgramFileImporter::addIncludePath(const std::filesystem::path& path) noexcept
    {
        _impl->addIncludePath(path);
        return *this;
    }

    ProgramFileImporter& ProgramFileImporter::setIncludeDebugInfo(bool debug) noexcept
    {
        _impl->setIncludeDebugInfo(debug);
        return *this;
    }

    ProgramFileImporter& ProgramFileImporter::setOptimizationLevel(int level) noexcept
    {
        _impl->setOptimizationLevel(level);
        return *this;
    }

    expected<void, std::string> ProgramFileImporter::init(OptionalRef<std::ostream> /*log*/) noexcept
    {
        return _impl->init();
    }

    Task<expected<ProgramFileImporter::Effect, std::string>> ProgramFileImporter::prepare(std::stop_token /*stop*/, const Input& input) noexcept
    {
        co_return _impl->prepare(input);
    }

    Task<expected<void, std::string>> ProgramFileImporter::run(std::stop_token /*stop*/, const Input& input, Config& config) noexcept
    {
        co_return (*_impl)(input, config);
    }

    const std::string& ProgramFileImporter::getName() const noexcept
    {
        return _impl->getName();
    }
} // namespace darmok
