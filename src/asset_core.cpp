#include "detail/asset_core.hpp"
#include <algorithm>
#include <darmok/data.hpp>
#include <darmok/data_stream.hpp>
#include <darmok/image.hpp>
#include <darmok/program_core.hpp>
#include <darmok/slang.hpp>
#include <darmok/stream.hpp>
#include <darmok/string.hpp>
#include <darmok/texture.hpp>
#include <darmok/texture_pbr.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <print>
#include <queue>

#include <CLI/CLI.hpp>
#include <cstddef>
#include <cstdio>
#include <ctime>
#include <darmok/asset_core.hpp>
#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/optional_ref.hpp>
#include <darmok/task.hpp>
#include <exception>
#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <regex>
#include <sstream>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace darmok
{
    std::filesystem::path FileImportInput::getRelativePath() const noexcept
    {
        return std::filesystem::relative(path, basePath);
    }

    std::optional<const nlohmann::json> FileImportInput::getConfigField(std::string_view key) const noexcept
    {
        auto itr = config.find(key);
        if(itr != config.end())
        {
            return {*itr};
        }
        itr = dirConfig.find(key);
        if(itr != dirConfig.end())
        {
            return {*itr};
        }
        return std::nullopt;
    }

    std::filesystem::path FileImportInput::getOutputPath(std::string_view defaultExt) const noexcept
    {
        constexpr std::string_view configKey = "outputPath";
        auto const relPath = getRelativePath();
        auto const basePath = relPath.parent_path();
        auto outputPath = basePath;
        auto name = path.stem().string();
        auto itr = config.find(configKey);
        if(itr != config.end())
        {
            outputPath /= itr->get<std::filesystem::path>();
            return outputPath;
        }

        itr = dirConfig.find(configKey);
        if(itr != dirConfig.end())
        {
            std::string v = *itr;
            if(name.empty())
            {
                name = relPath.stem().string();
            }
            StringUtils::replace(v, "*", name);
            outputPath /= v;
            return outputPath;
        }

        if(defaultExt.empty())
        {
            // defaultExt == "" means we dont want a default output path
            return {};
        }
        return outputPath / (name + std::string{defaultExt});
    }

    expected<void, std::string> IFileTypeImporter::init(OptionalRef<std::ostream> /*log*/) noexcept
    {
        return {};
    };

    expected<void, std::string> IFileTypeImporter::shutdown() noexcept
    {
        return {};
    };

    Task<expected<IFileTypeImporter::Effect, std::string>> IFileTypeImporter::prepare(std::stop_token /*unused*/, const Input& input) noexcept
    {
        co_return expected<IFileTypeImporter::Effect, std::string>{};
    }

    Task<expected<void, std::string>> IFileTypeImporter::run(std::stop_token /*unused*/, const Input& input, IFileTypeImporter::Config& config) noexcept
    {
        co_return expected<void, std::string>{};
    };

    Task<expected<IFileTypeImporter::Effect, std::string>> FileImporterImpl::prepareSafe(std::stop_token stop, IFileTypeImporter& importer, const Input& input) noexcept
    {
        try
        {
            co_return co_await importer.prepare(stop, input);
        }
        catch(const std::exception& ex)
        {
            co_return unexpected<std::string>{ex.what()};
        }
    }

    Task<expected<void, std::string>> FileImporterImpl::runSafe(std::stop_token stop, IFileTypeImporter& importer, const Input& input, IFileTypeImporter::Config& config) noexcept
    {
        try
        {
            co_return co_await importer.run(stop, input, config);
        }
        catch(const std::exception& ex)
        {
            co_return unexpected<std::string>{ex.what()};
        }
    }

    FileImporterImpl::FileImporterImpl(const std::filesystem::path& inputPath) noexcept
    {
        std::vector<std::filesystem::path> inputPaths;
        if(std::filesystem::is_directory(inputPath))
        {
            _inputPath = inputPath;
            std::filesystem::recursive_directory_iterator beg{inputPath};
            std::filesystem::recursive_directory_iterator end;
            inputPaths.push_back(inputPath);
            inputPaths.insert(inputPaths.begin(), beg, end);
        }
        else if(std::filesystem::exists(inputPath))
        {
            _inputPath = inputPath.parent_path();
            inputPaths.push_back(inputPath);
        }
        for(auto const& path : inputPaths)
        {
            loadInput(path, inputPaths);
        }
        // add empty file for fixed importers
        for(auto& [dirPath, dirConfig] : _dirs)
        {
            for(auto& [path, dirFileConfig] : dirConfig.files)
            {
                if(_files.contains(path))
                {
                    continue;
                }
                FileConfig config;
                if(config.load(dirFileConfig))
                {
                    _files.emplace(path, config);
                }
            }
        }
    }

    const std::string FileImporterImpl::HeaderConfig::_headerVarPrefixKey = "headerVarPrefix";
    const std::string FileImporterImpl::HeaderConfig::_produceHeadersKey = "produceHeaders";
    const std::string FileImporterImpl::HeaderConfig::_headerIncludeDirKey = "headerIncludeDir";

    bool FileImporterImpl::HeaderConfig::load(const nlohmann::json& json) noexcept
    {
        bool found = false;
        auto itr = json.find(_headerVarPrefixKey);
        if(itr != json.end())
        {
            varPrefix = *itr;
            produceHeaders = true;
            found = true;
        }
        itr = json.find(_headerIncludeDirKey);
        if(itr != json.end())
        {
            includeDir = itr->get<std::string>();
            produceHeaders = true;
            found = true;
        }
        itr = json.find(_produceHeadersKey);
        if(itr != json.end())
        {
            produceHeaders = *itr;
            found = true;
        }
        return found;
    }

    const std::string FileImporterImpl::DirConfig::_configFileName = "darmok-import.json";
    const std::string FileImporterImpl::DirConfig::_filesKey = "files";
    const std::string FileImporterImpl::DirConfig::_importersKey = "importers";
    const std::string FileImporterImpl::DirConfig::_includesKey = "includes";
    const std::string FileImporterImpl::DirConfig::_outputPathKey = "outputPath";

    std::filesystem::path FileImporterImpl::DirConfig::getPath(const std::filesystem::path& path) noexcept
    {
        return path / _configFileName;
    }

    bool FileImporterImpl::DirConfig::isPath(const std::filesystem::path& path) noexcept
    {
        return path.filename() == _configFileName;
    }

    void FileImporterImpl::DirConfig::updateOperation(Operation& op, const std::string& importerName) const noexcept
    {
        StreamUtils::tryLog([&]
        {
            {
                auto const itr = files.find(op.input.path);
                if(itr != files.end())
                {
                    const auto& fileConfig = itr->second;
                    auto const itr2 = fileConfig.find(importerName);
                    if(itr2 != fileConfig.end())
                    {
                        mergeConfig(op.input.config, *itr2);
                    }
                }
            }
            {
                auto const itr = importers.find(importerName);
                if(itr != importers.end())
                {
                    mergeConfig(op.input.dirConfig, *itr);
                }
            }
            if(header)
            {
                op.headerConfig = header.value();
            }
            if(outputPath)
            {
                op.outputPath = outputPath.value();
            }
            {
                auto const itr = fileMatches.find(op.input.path);
                if(itr != fileMatches.end())
                {
                    op.input.pathMatches = itr->second;
                }
            }
        });
    }

    void FileImporterImpl::DirConfig::loadFile(const std::string& key, const nlohmann::json& config, const std::filesystem::path& basePath, const Paths& filePaths) noexcept
    {
        StreamUtils::tryLog([&]
        {
            auto const fixedConfig = FileConfig::fix(config);
            if(StringUtils::containsGlobPattern(key))
            {
                std::regex const regex{StringUtils::globToRegex(key)};
                for(const auto& filePath : filePaths)
                {
                    if(isPath(filePath) || FileConfig::isPath(filePath))
                    {
                        continue;
                    }
                    auto const relPath = std::filesystem::relative(filePath, basePath).string();
                    std::smatch match;
                    if(std::regex_match(relPath, match, regex))
                    {
                        std::vector<std::string> matchGroups;
                        for(const auto& group : match)
                        {
                            matchGroups.push_back(group.str());
                        }
                        fileMatches[filePath] = matchGroups;
                        files[filePath] = fixedConfig;
                    }
                }
            }
            else
            {
                auto const filePath = basePath / key;
                files[filePath] = fixedConfig;
            }
        });
    }

    expected<void, std::string> FileImporterImpl::DirConfig::load(const std::filesystem::path& inputPath, const Paths& filePaths) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            path = isPath(inputPath) ? inputPath : getPath(inputPath);
            auto jsonResult = StreamUtils::parseJson(path);
            if(!jsonResult)
            {
                return unexpected{jsonResult.error()};
            }

            HeaderConfig headerConfig;
            auto& json = jsonResult.value();
            if(headerConfig.load(json))
            {
                header = headerConfig;
            }
            auto itr = json.find(_outputPathKey);
            if(itr != json.end())
            {
                outputPath = itr->get<std::string>();
            }

            nlohmann::json includes;
            itr = json.find(_includesKey);
            if(itr != json.end())
            {
                includes = *itr;
            }
            itr = json.find(_filesKey);
            if(itr != json.end())
            {
                nlohmann::json filesJson = *itr;
                if(!includes.empty())
                {
                    FileConfig::replaceIncludes(filesJson, includes);
                }
                auto const basePath = path.parent_path();
                for(const auto& item : filesJson.items())
                {
                    loadFile(item.key(), item.value(), basePath, filePaths);
                }
            }
            itr = json.find(_importersKey);
            if(itr != json.end())
            {
                importers = FileConfig::fix(*itr);
                if(!includes.empty())
                {
                    FileConfig::replaceIncludes(importers, includes);
                }
            }
            return {};
        });
    }

    const std::string FileImporterImpl::FileConfig::_configFileSuffix = ".darmok-import.json";
    const std::string FileImporterImpl::FileConfig::_importersKey = "importers";
    const std::string FileImporterImpl::FileConfig::_includesKey = "includes";
    const std::string FileImporterImpl::FileConfig::_includePatternToken = "${";
    const std::regex FileImporterImpl::FileConfig::_includePattern("\\$\\{(.+)\\}");

    std::filesystem::path FileImporterImpl::FileConfig::getPath(const std::filesystem::path& path) noexcept
    {
        return path.string() + _configFileSuffix;
    }

    bool FileImporterImpl::FileConfig::isPath(const std::filesystem::path& path) noexcept
    {
        return path.filename().string().ends_with(_configFileSuffix);
    }

    expected<void, std::string> FileImporterImpl::FileConfig::load(const std::filesystem::path& inputPath) noexcept
    {
        path = isPath(inputPath) ? inputPath : getPath(inputPath);
        auto jsonResult = StreamUtils::parseJson(path);
        if(!jsonResult)
        {
            return unexpected{jsonResult.error()};
        }
        return load(*jsonResult);
    }

    expected<void, std::string> FileImporterImpl::FileConfig::load(const nlohmann::json& json) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            auto config = fix(json);
            auto itr = config.find(_importersKey);
            if(itr != config.end())
            {
                importers = fix(*itr);
                itr = config.find(_includesKey);
                if(itr != config.end())
                {
                    auto const& includes = *itr;
                    replaceIncludes(importers, includes);
                }
            }
            else
            {
                importers = config;
            }
            return {};
        });
    }

    nlohmann::json FileImporterImpl::FileConfig::fix(const nlohmann::json& json) noexcept
    {
        if(json.is_null())
        {
            return nlohmann::json::object();
        }
        if(json.is_primitive())
        {
            return nlohmann::json{
                {json.get<std::string>(), nlohmann::json::object()},
            };
        }
        if(json.is_array())
        {
            nlohmann::json obj;
            for(const auto& elm : json)
            {
                if(elm.is_primitive())
                {
                    obj[elm.get<std::string>()] = nlohmann::json::object();
                }
                if(elm.is_object())
                {
                    obj[elm["name"].get<std::string>()] = elm;
                }
            }
            return obj;
        }
        return json;
    }

    bool FileImporterImpl::FileConfig::replaceIncludes(nlohmann::json& json, const nlohmann::json& includes) noexcept
    {
        auto const replace = [&includes](nlohmann::json& elm)
        {
            auto changed = false;
            if(!elm.is_string())
            {
                return changed;
            }
            std::string str = elm;
            if(!StringUtils::contains(str, _includePatternToken)) // fast check
            {
                return changed;
            }
            std::smatch match;
            if(std::regex_match(str, match, _includePattern))
            {
                auto const itr = includes.find(match[1]);
                if(itr != includes.end())
                {
                    changed = true;
                    elm = itr.value();
                }
            }
            else
            {
                changed = StringUtils::regexReplace(str, _includePattern, [&includes](auto& match, auto& repl)
                {
                    auto const itr = includes.find(match[1]);
                    if(itr != includes.end())
                    {
                        repl = itr.value();
                        return true;
                    }
                    return false;
                });
                if(changed)
                {
                    elm = str;
                }
            }
            return changed;
        };

        auto changed = false;
        if(json.is_array())
        {
            for(auto& elm : json)
            {
                if(replaceIncludes(elm, includes))
                {
                    changed = true;
                }
            }
        }
        else if(json.is_object())
        {
            for(const auto& elm : json.items())
            {
                if(replaceIncludes(elm.value(), includes))
                {
                    changed = true;
                }
            }
        }
        else
        {
            while(replace(json))
            {
                changed = true;
            }
        }
        return changed;
    }

    bool FileImporterImpl::loadInput(const std::filesystem::path& path, const std::vector<std::filesystem::path>& paths) noexcept
    {
        if(FileConfig::isPath(path) || DirConfig::isPath(path))
        {
            return false;
        }
        if(std::filesystem::is_directory(path))
        {
            DirConfig config;
            if(config.load(path, paths))
            {
                _dirs.emplace(path, config);
                addFileCachePath(config.path);
                addFileCachePath(path);
            }
        }
        else
        {
            FileConfig config;
            if(config.load(path))
            {
                addFileCachePath(config.path);
            }
            addFileCachePath(path);
            _files.emplace(path, config);
        }

        return true;
    }

    std::time_t FileImporterImpl::getUpdateTime(const std::filesystem::path& path) noexcept
    {
        if(!std::filesystem::exists(path))
        {
            return std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        }
        std::filesystem::file_time_type const ftime = std::filesystem::last_write_time(path);
        auto const sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
            ftime - std::filesystem::file_time_type::clock::now() +
            std::chrono::system_clock::now());
        return std::chrono::system_clock::to_time_t(sctp);
    }

    bool FileImporterImpl::addFileCachePath(const std::filesystem::path& path, std::time_t cacheTime) const noexcept
    {
        if(!std::filesystem::exists(path))
        {
            return false;
        }
        auto const normPath = normalizePath(path);
        auto const itr = _fileCache.find(normPath);
        auto updateTime = getUpdateTime(normPath);
        if(itr == _fileCache.end())
        {
            _fileCache.emplace(normPath, FileCacheData{.updateTime = updateTime, .cacheTime = cacheTime});
            return true;
        }
        auto& data = itr->second;
        data.cacheTime = std::max(data.cacheTime, cacheTime);
        data.updateTime = std::max(data.updateTime, updateTime);
        return false;
    }

    void FileImporterImpl::setCachePath(const std::filesystem::path& cachePath) noexcept
    {
        StreamUtils::tryLog([&]
        {
            auto const basePath = std::filesystem::absolute(cachePath).parent_path();
            auto fileName = std::filesystem::relative(std::filesystem::absolute(_inputPath), basePath).string();
            StringUtils::replace(fileName, "..", "@");
            static const std::string separators("\\/:");
            for(const auto& chr : separators)
            {
                std::ranges::replace(fileName, chr, '-');
            }
            _cachePath = cachePath / (fileName + ".json");
            if(auto jsonResult = StreamUtils::parseJson(_cachePath))
            {
                for(const auto& [relPath, cacheTime] : jsonResult->items())
                {
                    auto const fullPath = _inputPath / relPath;
                    auto const normPath = normalizePath(fullPath);
                    if(!std::filesystem::exists(normPath))
                    {
                        auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
                        _fileCache.emplace(normPath, FileCacheData{.updateTime = now, .cacheTime = std::time_t(cacheTime)});
                    }
                    else
                    {
                        addFileCachePath(fullPath, cacheTime);
                    }
                }
            }
        });
    }

    bool FileImporterImpl::isCached(const std::filesystem::path& path) const noexcept
    {
        for(auto const& config : getDirConfigs(path))
        {
            if(!isPathCached(config->path))
            {
                return false;
            }
        }
        auto const itr = _fileDependencies.find(path);
        if(itr != _fileDependencies.end())
        {
            for(const auto& dep : itr->second)
            {
                if(!isPathCached(FileConfig::getPath(dep)))
                {
                    return false;
                }
                if(!isPathCached(dep))
                {
                    return false;
                }
            }
        }
        auto configPath = path;
        if(std::filesystem::is_regular_file(path))
        {
            configPath = FileConfig::getPath(path);
        }
        else if(std::filesystem::is_directory(path))
        {
            configPath = DirConfig::getPath(path);
        }
        if(!isPathCached(configPath))
        {
            return false;
        }
        return isPathCached(path);
    }

    std::filesystem::path FileImporterImpl::normalizePath(const std::filesystem::path& path) noexcept
    {
        std::string pathStr(path.string());
        StringUtils::replace(pathStr, "*", "_");
        StringUtils::replace(pathStr, "?", "_");
        return std::filesystem::weakly_canonical(pathStr).make_preferred();
    }

    bool FileImporterImpl::isPathCached(const std::filesystem::path& path) const noexcept
    {
        auto const normPath = normalizePath(path);
        auto const itr = _fileCache.find(normPath);
        if(itr == _fileCache.end())
        {
            if(std::filesystem::exists(normPath))
            {
                return false;
            }
            return true;
        }
        auto& data = itr->second;
        if(data.updateTime == 0)
        {
            data.updateTime = getUpdateTime(normPath);
        }
        if(data.updateTime > data.cacheTime)
        {
            return false;
        }
        return true;
    }

    bool FileImporterImpl::isCacheUpdated() const noexcept
    {
        if(_cachePath.empty())
        {
            return false;
        }
        for(auto& [path, data] : _fileCache)
        {
            if(data.updateTime > data.cacheTime)
            {
                return true;
            }
        }
        return false;
    }

    expected<void, std::string> FileImporterImpl::writeCache() const noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            if(_cachePath.empty())
            {
                return unexpected<std::string>{"empty cache path"};
            }
            auto cache = nlohmann::json::object();
            for(auto const& elm : _fileCache)
            {
                auto const relPath = std::filesystem::relative(elm.first, _inputPath).string();
                cache[relPath] = elm.second.updateTime;
            }
            std::filesystem::create_directories(_cachePath.parent_path());
            std::ofstream os{_cachePath};
            os << cache.dump(2);
            os.close();
            return {};
        });
    }

    void FileImporterImpl::setOutputPath(const std::filesystem::path& outputPath) noexcept
    {
        _outputPath = outputPath;
    }

    FileImporterImpl::DirConfigs FileImporterImpl::getDirConfigs(const std::filesystem::path& path) const noexcept
    {
        DirConfigs configs;
        auto parentPath = path.parent_path();
        while(parentPath != parentPath.root_path())
        {
            auto const itr = _dirs.find(parentPath);
            if(itr != _dirs.end())
            {
                configs.emplace_back(itr->second);
            }
            parentPath = parentPath.parent_path();
        }
        std::ranges::reverse(configs);
        return configs;
    }

    void FileImporterImpl::mergeConfig(nlohmann::json& json, const nlohmann::json& other) noexcept
    {
        StreamUtils::tryLog([&]
        {
            if(json.empty())
            {
                json = other;
            }
            else
            {
                json.update(other);
            }
        });
    }

    Task<expected<std::vector<FileImporterImpl::Operation>, std::string>> FileImporterImpl::getOperations(std::stop_token stop) const noexcept
    {
        std::vector<Operation> ops;
        for(const auto& [path, dirConfig] : _dirs)
        {
            for(const auto& [importerName, importerConfig] : dirConfig.importers.items())
            {
                auto const itr = _importers.find(importerName);
                if(itr == _importers.end())
                {
                    std::stringstream ss;
                    ss << "dir " << path << " expects missing importer \"" << importerName << "\".";
                    co_return unexpected{ss.str()};
                }
            }
            for(const auto& [importerName, importer] : _importers)
            {
                auto& op = ops.emplace_back(*importer, Input{.path = path, .basePath = _inputPath});
                auto const itr = dirConfig.importers.find(importerName);
                if(itr != dirConfig.importers.end())
                {
                    op.input.config = *itr;
                }
                dirConfig.updateOperation(op, importerName);
            }
        }
        for(const auto& [path, fileConfig] : _files)
        {
            for(const auto& [importerName, importerConfig] : fileConfig.importers.items())
            {
                auto const itr = _importers.find(importerName);
                if(itr == _importers.end())
                {
                    std::stringstream ss;
                    ss << "file " << path << " expects missing importer \"" << importerName << "\".";
                    co_return unexpected{ss.str()};
                }
            }
            for(const auto& [importerName, importer] : _importers)
            {
                auto& op = ops.emplace_back(*importer, Input{.path = path, .basePath = _inputPath});
                auto const itr = fileConfig.importers.find(importerName);
                if(itr != fileConfig.importers.end())
                {
                    op.input.config = *itr;
                }
                for(auto const& dirConfig : getDirConfigs(path))
                {
                    dirConfig->updateOperation(op, importerName);
                }
            }
        }
        co_await loadDependencies(stop, ops);
        auto sortResult = sortOperations(ops);
        if(!sortResult)
        {
            co_return unexpected{std::move(sortResult).error()};
        }
        co_return ops;
    }

    Task<void> FileImporterImpl::loadDependencies(std::stop_token stop, const std::vector<Operation>& ops) const noexcept
    {
        for(const auto& op : ops)
        {
            auto const itr = _fileDependencies.find(op.input.path);
            if(itr == _fileDependencies.end())
            {
                auto const r = _fileDependencies.emplace(op.input.path, Dependencies{});
                auto& deps = r.first->second;
                co_await getDependencies(stop, op.input.path, ops, deps);
                for(const auto& dep : deps)
                {
                    addFileCachePath(dep);
                }
            }
        }
    }

    expected<void, std::string> FileImporterImpl::sortOperations(std::vector<Operation>& ops) const noexcept
    {
        const size_t n = ops.size();

        std::vector<int> indegree(n);
        std::vector<std::vector<size_t>> edges(n);

        for(size_t from = 0; from < n; ++from)
        {
            for(size_t to = 0; to < n; ++to)
            {
                if(from == to)
                {
                    continue;
                }

                auto const itr = _fileDependencies.find(ops[to].input.path);
                if(itr == _fileDependencies.end())
                {
                    continue;
                }

                if(itr->second.contains(ops[from].input.path))
                {
                    edges[from].push_back(to);
                    ++indegree[to];
                }
            }
        }

        std::queue<size_t> ready;
        for(size_t i = 0; i < n; ++i)
        {
            if(indegree[i] == 0)
            {
                ready.push(i);
            }
        }

        std::vector<Operation> result;
        result.reserve(n);

        while(!ready.empty())
        {
            size_t const current = ready.front();
            ready.pop();

            result.push_back(std::move(ops[current]));

            for(size_t const next : edges[current])
            {
                if(--indegree[next] == 0)
                {
                    ready.push(next);
                }
            }
        }

        if(result.size() != n)
        {
            return unexpected("dependency cycle");
        }

        ops = std::move(result);
        return {};
    }

    Task<void> FileImporterImpl::getDependencies(std::stop_token stop, const std::filesystem::path& path, const std::vector<Operation>& ops, Dependencies& deps) const noexcept
    {
        Dependencies baseDeps;
        for(const auto& op : ops)
        {
            if(op.input.path != path)
            {
                continue;
            }
            auto result = co_await prepareSafe(stop, op.importer, op.input);
            if(!result)
            {
                continue;
            }
            for(const auto& dep : result.value().dependencies)
            {
                if(std::ranges::find(deps, dep) == deps.end())
                {
                    deps.insert(dep);
                    baseDeps.insert(dep);
                }
            }
        }
        for(const auto& dep : baseDeps)
        {
            co_await getDependencies(stop, dep, ops, deps);
        }
    }

    FileImporterImpl::PathGroups FileImporterImpl::getPathGroups(const std::vector<std::filesystem::path>& paths) const noexcept
    {
        PathGroups groups;
        for(const auto& path : paths)
        {
            if(!std::filesystem::exists(path))
            {
                continue;
            }
            // filename.lala.h -> filename.h
            auto const groupPath = getHeaderPath(path.parent_path() / path.stem());
            groups[groupPath].push_back(path);
        }

        // remove groups with 1 element
        for(auto itr = groups.begin(); itr != groups.end();)
        {
            if(itr->second.size() < 2)
            {
                itr = groups.erase(itr);
            }
            else
            {
                ++itr;
            }
        }
        return groups;
    }

    Task<expected<FileImporterImpl::Paths, std::string>> FileImporterImpl::getOutputPaths(std::stop_token stop) const noexcept
    {
        auto opsResult = co_await getOperations(stop);
        if(!opsResult)
        {
            co_return unexpected{opsResult.error()};
        }
        Paths outputs;
        for(auto const& op : opsResult.value())
        {
            auto opResult = co_await getOutputPaths(stop, op);
            if(!opResult)
            {
                co_return unexpected{opResult.error()};
            }
            auto& opOutputs = opResult.value();
            for(auto const& output : opOutputs)
            {
                if(std::ranges::find(outputs, output) != outputs.end())
                {
                    co_return unexpected{"multiple importers produce the same output: " + output.string()};
                }
            }

            auto allOutputsCached = true;
            if(!isCached(op.input.path))
            {
                outputs.insert(outputs.end(), opOutputs.begin(), opOutputs.end());
                allOutputsCached = false;
            }
            else
            {
                for(auto const& output : opOutputs)
                {
                    if(!std::filesystem::exists(output))
                    {
                        outputs.push_back(output);
                        allOutputsCached = false;
                    }
                }
            }
            if(op.headerConfig.produceHeaders && !allOutputsCached)
            {
                auto groups = getPathGroups(opOutputs);
                for(auto& [groupPath, paths] : groups)
                {
                    if(std::ranges::find(outputs, groupPath) == outputs.end())
                    {
                        outputs.push_back(groupPath);
                    }
                }
            }
        }

        co_return outputs;
    }

    void FileImporterImpl::addTypeImporter(std::unique_ptr<IFileTypeImporter> importer) noexcept
    {
        _importers[importer->getName()] = std::move(importer);
    }

    void FileImporterImpl::produceCombinedHeader(const std::filesystem::path& path, const std::vector<std::filesystem::path>& paths, const std::filesystem::path& includeDir) const noexcept
    {
        auto const fullPath = _outputPath / path;
        std::filesystem::create_directories(fullPath.parent_path());
        std::ofstream out{fullPath};
        out << "// generated antomatically by darmok, please do not modify manually!" << '\n';
        for(const auto& path : paths)
        {
            auto const includePath = includeDir / path.filename();
            out << "#include \"" << includePath.string() << "\"" << '\n';
        }
    }

    Task<bool> FileImporterImpl::run(std::stop_token stop, std::ostream& log) const noexcept
    {
        co_return co_await importFiles(stop, log);
    }

    Task<bool> FileImporterImpl::importFiles(std::stop_token stop, std::ostream& log) const noexcept
    {
        if(_inputPath.empty())
        {
            log << "no input path specified" << '\n';
            co_return false;
        }
        for(const auto& importer : _importers)
        {
            auto initResult = importer.second->init(log);
            if(!initResult)
            {
                log << "error initializing importer \"" << importer.second->getName() << "\": " << initResult.error();
                co_return false;
            }
        }

        log << "importing " << _inputPath << " -> " << _outputPath << "..." << '\n';
        auto opsResult = co_await getOperations(stop);
        if(!opsResult)
        {
            log << "error loading operations: " << opsResult.error();
            co_return false;
        }
        auto hasError = false;
        FileImportResultMap fileResults;
        for(auto const& op : opsResult.value())
        {
            auto result = co_await importFile(stop, op, log, fileResults);
            hasError = hasError || result.error;
            if(op.headerConfig.produceHeaders && !result.updatedOutputPaths.empty())
            {
                auto groups = getPathGroups(result.outputPaths);
                for(auto& [groupPath, paths] : groups)
                {
                    log << "combined header " << groupPath << "..." << '\n';
                    produceCombinedHeader(groupPath, paths, op.headerConfig.includeDir);
                }
            }
            fileResults[op.input.path] = std::move(result);
        }
        if(isCacheUpdated())
        {
            log << "writing cache " << _cachePath << "..." << '\n';
            auto result = writeCache();
            if(!result)
            {
                log << "error writing cache: " << result.error();
                hasError = true;
            }
        }

        for(const auto& importer : _importers)
        {
            auto shutdownResult = importer.second->shutdown();
            if(!shutdownResult)
            {
                log << "error shutting down importer \"" << importer.second->getName() << "\": " << shutdownResult.error();
                hasError = true;
            }
        }

        co_return !hasError;
    }

    std::filesystem::path FileImporterImpl::getHeaderPath(const std::filesystem::path& path, const std::string& baseName) const noexcept
    {
        return path.parent_path() / std::filesystem::path(baseName + ".h");
    }

    std::filesystem::path FileImporterImpl::getHeaderPath(const std::filesystem::path& path) const noexcept
    {
        return getHeaderPath(path, path.stem().string());
    }

    std::filesystem::path FileImporterImpl::fixOutputPath(const std::filesystem::path& path, const Operation& op) const noexcept
    {
        std::filesystem::path output = path;
        if(op.headerConfig.produceHeaders)
        {
            output = getHeaderPath(output);
        }
        return normalizePath(_outputPath / op.outputPath / output);
    }

    Task<expected<FileImporterImpl::Paths, std::string>> FileImporterImpl::getOutputPaths(std::stop_token stop, const Operation& op) const noexcept
    {
        auto result = co_await prepareSafe(stop, op.importer, op.input);
        if(!result)
        {
            co_return unexpected{result.error()};
        }
        Paths outputs;
        for(auto const& output : result.value().outputs)
        {
            outputs.push_back(fixOutputPath(output.path, op));
        }
        co_return outputs;
    }

    Task<FileImporterImpl::FileImportResult> FileImporterImpl::importFile(std::stop_token stop, const Operation& op, std::ostream& log, const FileImportResultMap& fileResults) const noexcept
    {
        FileImportResult result;
        auto prepareResult = co_await prepareSafe(stop, op.importer, op.input);
        const auto& name = op.importer.getName();
        if(!prepareResult)
        {
            log << name << " error in prepare: " << prepareResult.error() << "\n";
            result.error = true;
            co_return result;
        }
        auto& effect = prepareResult.value();
        if(effect.outputs.empty())
        {
            co_return result;
        }

        result.inputCached = isCached(op.input.path);
        size_t const i = 0;
        auto const relInput = std::filesystem::relative(op.input.path, _inputPath);
        FileImportConfig config;
        config.dependencyOutputs.reserve(effect.dependencies.size());
        for(auto dep : effect.dependencies)
        {
            dep = op.input.basePath / dep;
            auto const itr = fileResults.find(dep);
            if(itr != fileResults.end() && !itr->second.outputPaths.empty())
            {
                config.dependencyOutputs[dep] = itr->second.outputPaths.front();
            }
        }
        auto const outputNum = effect.outputs.size();
        std::vector<Data> datas;
        datas.resize(outputNum);
        config.outputStreams.resize(outputNum);
        for(size_t i = 0; i < outputNum; ++i)
        {
            auto const& output = effect.outputs[i];
            auto const outputPath = fixOutputPath(output.path, op);
            result.outputPaths.push_back(outputPath);
            auto const relOutput = std::filesystem::relative(outputPath, _outputPath);
            if(result.inputCached && std::filesystem::exists(outputPath))
            {
                // log << name << ": skipping " << relInput << " -> " << relOutput << "\n";
                continue;
            }
            log << op.importer.getName() << ": " << relInput << " -> " << relOutput << "...\n";
            result.updatedOutputPaths.push_back(outputPath);
            std::filesystem::create_directories(outputPath.parent_path());
            config.outputStreams[i] = std::make_unique<DataOutputStream>(datas[i]);
        }
        if(result.updatedOutputPaths.empty())
        {
            co_return result;
        }

        auto importResult = co_await runSafe(stop, op.importer, op.input, config);
        if(!importResult)
        {
            log << name << " error in import: " << importResult.error() << '\n';
            config.outputStreams.clear();
            result.error = true;
        }
        else
        {
            for(size_t i = 0; i < outputNum; ++i)
            {
                auto& stream = config.outputStreams[i];
                if(!stream)
                {
                    continue;
                }
                auto& data = datas[i];
                auto const& outputPath = result.outputPaths[i];
                auto const& output = effect.outputs[i];
                std::ios_base::openmode const mode = output.binary ? std::ios_base::binary : std::ios_base::out;
                std::ofstream os{outputPath, mode};
                auto const dataView = data.view(0, stream->tellp());

                if(op.headerConfig.produceHeaders)
                {
                    auto const stem = outputPath.stem().string();
                    auto const headerVarName = op.headerConfig.varPrefix + stem;
                    os << dataView.toHeader(headerVarName);
                }
                else
                {
                    os << dataView;
                }
            }
        }
        co_return result;
    }

    FileImporter::FileImporter(const std::filesystem::path& inputPath) noexcept
        : _impl{std::make_unique<FileImporterImpl>(inputPath)}
    {
    }

    FileImporter::~FileImporter() noexcept = default;

    FileImporter& FileImporter::setCachePath(const std::filesystem::path& cachePath) noexcept
    {
        _impl->setCachePath(cachePath);
        return *this;
    }

    FileImporter& FileImporter::addTypeImporter(std::unique_ptr<IFileTypeImporter> importer) noexcept
    {
        _impl->addTypeImporter(std::move(importer));
        return *this;
    }

    FileImporter& FileImporter::setOutputPath(const std::filesystem::path& outputPath) noexcept
    {
        _impl->setOutputPath(outputPath);
        return *this;
    }

    Task<expected<FileImporter::Paths, std::string>> FileImporter::getOutputPaths(std::stop_token stop) const noexcept
    {
        return _impl->getOutputPaths(std::move(stop));
    }

    Task<bool> FileImporter::run(std::stop_token stop, std::ostream& out) const noexcept
    {
        return _impl->run(std::move(stop), out);
    }

    CopyFileImporter::CopyFileImporter(size_t bufferSize) noexcept
        : _bufferSize(bufferSize)
    {
    }

    Task<expected<CopyFileImporter::Effect, std::string>> CopyFileImporter::prepare(std::stop_token /*stop*/, const Input& input) noexcept
    {
        Effect effect;
        if(std::filesystem::is_directory(input.path))
        {
            co_return effect;
        }
        if(input.config.is_null() && (!input.dirConfig.is_object() || input.dirConfig.value("all", false) != true))
        {
            co_return effect;
        }
        auto const itr = input.config.find("outputPath");
        if(itr != input.config.end())
        {
            effect.outputs.emplace_back(*itr);
        }
        else
        {
            effect.outputs.emplace_back(input.getRelativePath());
        }
        co_return effect;
    }

    Task<expected<void, std::string>> CopyFileImporter::run(std::stop_token /*stop*/, const Input& input, IFileTypeImporter::Config& config) noexcept
    {
        for(auto& out : config.outputStreams)
        {
            if(!out)
            {
                continue;
            }
            auto result = catchExceptions([&] -> expected<void, std::string>
            {
                std::ifstream is{input.path, std::ios::binary};
                StreamUtils::copy(is, *out, _bufferSize);
                return {};
            });
            if(!result)
            {
                co_return result;
            }
        }
        co_return expected<void, std::string>{};
    }

    const std::string& CopyFileImporter::getName() const noexcept
    {
        static const std::string name{"copy"};
        return name;
    }

    DarmokCoreAssetFileImporter::DarmokCoreAssetFileImporter(const CommandLineFileImporterConfig& config)
        : DarmokCoreAssetFileImporter(config.inputPath)
    {
        if(!config.cachePath.empty())
        {
            setCachePath(config.cachePath);
        }
        if(!config.outputPath.empty())
        {
            setOutputPath(config.outputPath);
        }
        if(!config.bgfxShadercPath.empty())
        {
            setBgfxShadercPath(config.bgfxShadercPath);
        }
        for(const auto& path : config.bgfxShaderIncludePaths)
        {
            addBgfxShaderIncludePath(path);
        }
        for(const auto& path : config.slangShaderIncludePaths)
        {
            addSlangShaderIncludePath(path);
        }
        setIncludeShaderDebugInfo(config.includeShaderDebugInfo);
        if(config.shaderOptimizationLevel)
        {
            setShaderOptimizationLevel(*config.shaderOptimizationLevel);
        }
    }

    DarmokCoreAssetFileImporter::DarmokCoreAssetFileImporter(const std::filesystem::path& inputPath)
        : _importer{inputPath}, _progImporter{_importer.addTypeImporter<ProgramFileImporter>()}, _slangImporter{_importer.addTypeImporter<SlangProgramFileImporter>()}
    {
        _importer.addTypeImporter<CopyFileImporter>();
        _importer.addTypeImporter<ImageFileImporter>(_alloc);
        _importer.addTypeImporter<TextureFileImporter>();
        _importer.addTypeImporter<GeneratedTexturesFileImporter>();
        _importer.addTypeImporter<EnvironmentTextureFileImporter>(_alloc);
    }

    DarmokCoreAssetFileImporter& DarmokCoreAssetFileImporter::setCachePath(const std::filesystem::path& cachePath) noexcept
    {
        _importer.setCachePath(cachePath);
        return *this;
    }

    DarmokCoreAssetFileImporter& DarmokCoreAssetFileImporter::setOutputPath(const std::filesystem::path& outputPath) noexcept
    {
        _importer.setOutputPath(outputPath);
        return *this;
    }

    DarmokCoreAssetFileImporter& DarmokCoreAssetFileImporter::setBgfxShadercPath(const std::filesystem::path& path) noexcept
    {
        _progImporter.setShadercPath(path);
        return *this;
    }

    DarmokCoreAssetFileImporter& DarmokCoreAssetFileImporter::addBgfxShaderIncludePath(const std::filesystem::path& path) noexcept
    {
        _progImporter.addIncludePath(path);
        return *this;
    }

    DarmokCoreAssetFileImporter& DarmokCoreAssetFileImporter::addSlangShaderIncludePath(const std::filesystem::path& path) noexcept
    {
        _slangImporter.addIncludePath(path);
        return *this;
    }

    DarmokCoreAssetFileImporter& DarmokCoreAssetFileImporter::setIncludeShaderDebugInfo(bool debug) noexcept
    {
        _progImporter.setIncludeDebugInfo(debug);
        _slangImporter.setIncludeDebugInfo(debug);
        return *this;
    }

    DarmokCoreAssetFileImporter& DarmokCoreAssetFileImporter::setShaderOptimizationLevel(int level) noexcept
    {
        _progImporter.setOptimizationLevel(level);
        _slangImporter.setOptimizationLevel(level);
        return *this;
    }

    Task<expected<DarmokCoreAssetFileImporter::Paths, std::string>> DarmokCoreAssetFileImporter::getOutputPaths(std::stop_token stop) const noexcept
    {
        return _importer.getOutputPaths(std::move(stop));
    }

    Task<bool> DarmokCoreAssetFileImporter::run(std::stop_token stop, std::ostream& out) const noexcept
    {
        return _importer.run(std::move(stop), out);
    }

    BaseCommandLineFileImporter::BaseCommandLineFileImporter() noexcept
        : _impl(std::make_unique<CommandLineFileImporterImpl>(*this))
    {
    }

    BaseCommandLineFileImporter::~BaseCommandLineFileImporter() noexcept = default;

    int BaseCommandLineFileImporter::run(const CmdArgs& args) noexcept
    {
        return _impl->run(args);
    }

    void BaseCommandLineFileImporter::setup(CLI::App& cli, Config& cfg, bool required) noexcept
    {
        CommandLineFileImporterImpl::setup(cli, cfg, required);
    }

    CommandLineFileImporterImpl::CommandLineFileImporterImpl(BaseCommandLineFileImporter& importer) noexcept
        : _importer(importer)
    {
    }

    void CommandLineFileImporterImpl::setup(CLI::App& cli, Config& cfg, bool required) noexcept
    {
        StreamUtils::tryLog([&]
        {
            cli.set_version_flag("-v,--version", "VERSION " DARMOK_VERSION);
            auto* inputOpt = cli.add_option("-i,--import-input", cfg.inputPath, "Input file path (can be a file or a directory).")
                                 ->envname("DARMOK_IMPORT_INPUT")
                                 ->option_text("PATH");
            if(required)
            {
                inputOpt->required(true);
            }
            cli.add_option("-o,--import-output", cfg.outputPath, "Output file path (can be a file or a directory).")
                ->option_text("PATH")
                ->envname("DARMOK_IMPORT_OUTPUT");
            cli.add_option("-c,--import-cache", cfg.cachePath, "Cache file path (directory that keeps the timestamps of the inputs).")
                ->expected(0, 1)
                ->option_text("PATH")
                ->envname("DARMOK_IMPORT_CACHE");
            cli.add_flag("-d, --import-dry", cfg.dry, "Do not process assets, just print output files.")
                ->envname("DARMOK_IMPORT_DRY");

            auto* progGroup = cli.add_option_group("Program Compiler");
            progGroup->add_option("--bgfx-shaderc", cfg.bgfxShadercPath, "path to the shaderc executable")
                ->option_text("PATH")
                ->envname("DARMOK_IMPORT_BGFX_SHADERC");
            progGroup->add_option("--bgfx-shader-include", cfg.bgfxShaderIncludePaths, "paths to shader files to be included")
                ->option_text("PATH ...")
                ->envname("DARMOK_IMPORT_BGFX_SHADER_INCLUDES");
            progGroup->add_option("--slang-shader-include", cfg.slangShaderIncludePaths, "paths to slang shader files to be included")
                ->option_text("PATH ...")
                ->envname("DARMOK_IMPORT_SLANG_SHADER_INCLUDES");
            progGroup->add_flag("--shader-debug", cfg.includeShaderDebugInfo, "include shader debug info")
                ->envname("DARMOK_IMPORT_SHADER_DEBUG");
            progGroup->add_option("--shader-optimization-level", cfg.shaderOptimizationLevel, "shader optimization level")
                ->option_text("[0-3]")
                ->envname("DARMOK_IMPORT_SHADER_OPTIMIZATION_LEVEL");
        });
    }

    const std::string CommandLineFileImporterConfig::defaultInputPath = "assets";
    const std::string CommandLineFileImporterConfig::defaultOutputPath = "runtime_assets";
    const std::string CommandLineFileImporterConfig::defaultCachePath = "asset_cache";

    void CommandLineFileImporterConfig::fix(const CLI::App& cli) noexcept
    {
        const auto* cacheOpt = cli.get_option("--import-cache");
        if(!cacheOpt->results().empty() && cachePath.empty())
        {
            // passing --aset-cache without parameter sets default asset cache path
            cachePath = defaultCachePath;
        }
        if(inputPath.empty() && std::filesystem::exists(defaultInputPath))
        {
            inputPath = defaultInputPath;
        }
        if(outputPath.empty())
        {
            outputPath = defaultOutputPath;
        }
        if(cachePath.empty() && std::filesystem::exists(defaultCachePath))
        {
            cachePath = defaultCachePath;
        }
    }

    int CommandLineFileImporterImpl::run(const CmdArgs& args) noexcept
    {
        CLI::App cli{"darmok asset compile tool"};
        Config cfg;

        setup(cli, cfg, true);

        try
        {
            cli.parse(static_cast<int>(args.size()), args.data());
            cfg.fix(cli);

            if(cfg.dry)
            {
                auto outcome = blockOn(_importer.getOutputPaths(std::stop_token{}, cfg));
                if(!outcome)
                {
                    std::println(stderr, "task stopped");
                    return -1;
                }
                auto result = std::move(outcome).value();
                if(!result)
                {
                    std::println(stderr, "{}", result.error());
                    return -1;
                }
                for(auto const& outputPath : result.value())
                {
                    std::println("{}", outputPath.string());
                }
                return 0;
            }

            SpinnerStream spinner(std::cout);
            PrefixStream log(spinner, cli.get_name() + ": ");
            auto outcome = blockOn(_importer.import(std::stop_token{}, cfg, log));
            if(!outcome || !outcome.value())
            {
                return -1;
            }
            return 0;
        }
        catch(const CLI::ParseError& ex)
        {
            return cli.exit(ex);
        }
        catch(const std::exception& ex)
        {
            std::println(stderr, "error: {}", ex.what());
            return -1;
        }
    }
} // namespace darmok
