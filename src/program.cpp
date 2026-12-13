#include <cstdint>

#include "generated/shaders/core/forward.h"
#include "generated/shaders/core/forward_basic.h"
#include "generated/shaders/core/gui.h"
#include "generated/shaders/core/sdf.h"
#include "generated/shaders/core/shadow.h"
#include "generated/shaders/core/tonemap.h"
#include <algorithm>
#include <bgfx/bgfx.h>
#include <cstddef>
#include <darmok/collection.hpp>
#include <darmok/expected.hpp>
#include <darmok/program.hpp>
#include <darmok/program_core.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/protobuf/program.pb.h>
#include <darmok/string.hpp>
#include <google/protobuf/repeated_ptr_field.h>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <unordered_map>
#include <utility>

namespace darmok
{
    expected<Program::ShaderHandles, std::string> Program::createShaders(const google::protobuf::RepeatedPtrField<protobuf::Shader>& shaders, const std::string& name) noexcept
    {
        return catchExceptions([&] -> expected<Program::ShaderHandles, std::string>
        {
            ShaderHandles handles;

            for(const auto& shader : shaders)
            {
                auto defines = std::ranges::to<Defines>(shader.defines());
                auto shaderName = name;
                if(!defines.empty())
                {
                    shaderName += " " + StringUtils::join(" ", defines.begin(), defines.end());
                }

                if(shader.data().empty())
                {
                    return unexpected{"shader is empty: " + shaderName};
                }
                const auto& dataStr = shader.data();
                auto const handle = bgfx::createShader(protobuf::copyMem(dataStr));
                if(!isValid(handle))
                {
                    return unexpected{"failed to create shader: " + shaderName};
                }

                bgfx::setName(handle, shaderName.c_str());
                handles[defines] = handle;
            }

            return handles;
        });
    }

    bgfx::ShaderHandle Program::findBestShader(const Defines& defines, const ShaderHandles& handles) noexcept
    {
        size_t count = 0;
        bgfx::ShaderHandle handle{bgfx::kInvalidHandle};
        for(auto const combDefines : CollectionUtils::combinations(defines))
        {
            auto const itr = handles.find(combDefines);
            if(itr != handles.end() && count <= combDefines.size())
            {
                handle = itr->second;
                count = combDefines.size();
            }
        }
        return handle;
    }

    Program::Program(bgfx::VertexLayout layout, Handles handles) noexcept
        : _vertexLayout{std::move(layout)}, _fragmentHandles{std::move(handles).fragmentHandles}, _vertexHandles{std::move(handles).vertexHandles}, _handles{std::move(handles).programHandles}
    {
        auto const addDefines = [this](const Defines& defines)
        {
            _allDefines.insert(defines.begin(), defines.end());
        };

        for(auto const& elm : _fragmentHandles)
        {
            addDefines(elm.first);
        }
        for(auto const& elm : _vertexHandles)
        {
            addDefines(elm.first);
        }
        for(auto const& elm : _handles)
        {
            addDefines(elm.first);
        }
    }

    expected<Program, std::string> Program::load(const Definition& def) noexcept
    {
        return catchExceptions([&] -> expected<Program, std::string>
        {
            auto result = ConstProgramDefinitionWrapper{def}.getCurrent();
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }

            const auto& rendererProgram = result.value().get();

            Handles handles;

            auto fragResult = createShaders(rendererProgram.fragment_shaders(), def.name());
            if(!fragResult)
            {
                return unexpected{std::move(fragResult).error()};
            }
            handles.fragmentHandles = std::move(fragResult.value());
            auto vertResult = createShaders(rendererProgram.vertex_shaders(), def.name());
            if(!vertResult)
            {
                return unexpected{std::move(vertResult).error()};
            }
            handles.vertexHandles = std::move(vertResult.value());

            for(auto& [defines, vertHandle] : handles.vertexHandles)
            {
                auto const fragHandle = findBestShader(defines, handles.fragmentHandles);
                auto result = createHandle(defines, vertHandle, fragHandle);
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
                handles.programHandles[defines] = result.value();
            }
            for(auto& [defines, fragHandle] : handles.fragmentHandles)
            {
                if(handles.programHandles.find(defines) != handles.programHandles.end())
                {
                    continue;
                }
                auto const vertHandle = findBestShader(defines, handles.vertexHandles);
                auto result = createHandle(defines, vertHandle, fragHandle);
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
                handles.programHandles[defines] = result.value();
            }
            auto vertexLayout = ConstVertexLayoutWrapper{def.varying().vertex()}.getBgfx();
            return Program{std::move(vertexLayout), std::move(handles)};
        });
    }

    expected<bgfx::ProgramHandle, std::string> Program::createHandle(const Defines& defines, bgfx::ShaderHandle vertHandle, bgfx::ShaderHandle fragHandle) noexcept
    {
        auto handle = bgfx::createProgram(vertHandle, fragHandle);
        if(!isValid(handle))
        {
            auto const definesStr = StringUtils::join(", ", defines.begin(), defines.end());
            return unexpected{"failed to create program: " + definesStr};
        }
        return handle;
    }

    Program::Source Program::createSource() noexcept
    {
        Source src;
        return src;
    }

    Program::Definition Program::createDefinition() noexcept
    {
        Definition def;
        return def;
    }

    ProgramHandle Program::getHandle(const Defines& defines) const noexcept
    {
        Defines existingDefines;
        for(const auto& define : defines)
        {
            if(_allDefines.contains(define))
            {
                existingDefines.insert(define);
            }
        }
        auto const itr = _handles.find(existingDefines);
        if(itr != _handles.end())
        {
            return itr->second;
        }
        return {};
    }

    const bgfx::VertexLayout& Program::getVertexLayout() const noexcept
    {
        return _vertexLayout;
    }

    expected<void, std::string> StandardProgramLoader::loadDefinition(Definition& def, Type type)
    {
        switch(type)
        {
        case protobuf::StandardProgram::Gui:
            return protobuf::readStaticMem(def, darmok_program_gui);
        case protobuf::StandardProgram::Sdf:
            return protobuf::readStaticMem(def, darmok_program_sdf);
        case protobuf::StandardProgram::Forward:
            return protobuf::readStaticMem(def, darmok_program_forward);
        case protobuf::StandardProgram::ForwardBasic:
            return protobuf::readStaticMem(def, darmok_program_forward_basic);
        case protobuf::StandardProgram::Shadow:
            return protobuf::readStaticMem(def, darmok_program_shadow);
        case protobuf::StandardProgram::Tonemap:
            return protobuf::readStaticMem(def, darmok_program_tonemap);
        default:
            break;
        }
        return unexpected{"undefined standar program type"};
    }

    expected<bgfx::VertexLayout, std::string> StandardProgramLoader::loadDefaultVertexLayout() noexcept
    {
        return catchExceptions([&] -> expected<bgfx::VertexLayout, std::string>
        {
            auto result = loadDefinition(protobuf::StandardProgram::Forward);
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            return ConstVertexLayoutWrapper{result.value()->varying().vertex()}.getBgfx();
        });
    }

    expected<std::shared_ptr<Program::Definition>, std::string> StandardProgramLoader::loadDefinition(Type type) noexcept
    {
        auto const itr = _defCache.find(type);
        if(itr != _defCache.end())
        {
            if(auto def = itr->second.lock())
            {
                return def;
            }
        }

        auto def = std::make_shared<Program::Definition>();
        auto result = loadDefinition(*def, type);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        _defCache[type] = def;
        return def;
    }

    expected<std::shared_ptr<Program>, std::string> StandardProgramLoader::load(Type type) noexcept
    {
        return catchExceptions([&] -> expected<std::shared_ptr<Program>, std::string>
        {
            auto const itr = _cache.find(type);
            if(itr != _cache.end())
            {
                if(auto prog = itr->second.lock())
                {
                    return prog;
                }
            }
            auto defResult = loadDefinition(type);
            if(!defResult)
            {
                return unexpected{std::move(defResult).error()};
            }
            auto progResult = Program::load(*defResult.value());
            if(!progResult)
            {
                return unexpected{std::move(progResult).error()};
            }
            auto prog = std::make_shared<Program>(std::move(progResult).value());
            _cache[type] = prog;
            return prog;
        });
    }

    std::optional<StandardProgramLoader::Type> StandardProgramLoader::getType(const std::shared_ptr<Program>& prog) noexcept
    {
        auto const itr = std::ranges::find_if(_cache,
                                              [prog](auto& elm)
        {
            return elm.second.lock() == prog;
        });
        if(itr != _cache.end())
        {
            return itr->first;
        }
        return std::nullopt;
    }

    std::optional<StandardProgramLoader::Type> StandardProgramLoader::getType(const std::shared_ptr<Definition>& def) noexcept
    {
        auto const itr = std::ranges::find_if(_defCache,
                                              [def](auto& elm)
        {
            return elm.second.lock() == def;
        });
        if(itr != _defCache.end())
        {
            return itr->first;
        }
        return std::nullopt;
    }

    std::unordered_map<StandardProgramLoader::Type, std::weak_ptr<Program::Definition>> StandardProgramLoader::_defCache;
    std::unordered_map<StandardProgramLoader::Type, std::weak_ptr<Program>> StandardProgramLoader::_cache;
} // namespace darmok
