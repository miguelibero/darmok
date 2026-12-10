#include "detail/glsl.hpp"
#include "detail/program_core.hpp"
#include <algorithm>
#include <bgfx/bgfx.h>
#include <cstddef>
#include <cstdint>
#include <darmok/expected.hpp>
#include <darmok/stream.hpp>
#include <darmok/string.hpp>
#include <exception>
#include <format>
#include <optional>
#include <ranges>
#include <regex>
#include <spirv_common.hpp>
#include <spirv_cross.hpp>
#include <spirv_cross_containers.hpp>
#include <spirv_glsl.hpp>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace darmok
{
    namespace GlslCompiler
    {
        bool supports(bgfx::RendererType::Enum renderer) noexcept
        {
            return renderer == bgfx::RendererType::OpenGL || renderer == bgfx::RendererType::OpenGLES;
        }

        static std::string typeToString(const spirv_cross::SPIRType& type, spirv_cross::CompilerGLSL const& compiler)
        {
            using T = spirv_cross::SPIRType;
            std::string typeName;

            switch(type.basetype)
            {
            case T::Float:
                if(type.columns > 1)
                {
                    typeName = StringUtils::format("mat{}", type.columns);
                }
                else
                {
                    typeName = type.vecsize == 1 ? "float" : StringUtils::format("vec{}", type.vecsize);
                }
                break;
            case T::Int:
                if(type.columns > 1)
                {
                    typeName = StringUtils::format("imat{}", type.columns);
                }
                else
                {
                    typeName = type.vecsize == 1 ? "int" : StringUtils::format("ivec{}", type.vecsize);
                }
                break;
            case T::UInt:
                if(type.columns > 1)
                {
                    typeName = StringUtils::format("umat{}", type.columns);
                }
                else
                {
                    typeName = type.vecsize == 1 ? "uint" : StringUtils::format("uvec{}", type.vecsize);
                }
                break;
            case T::Struct:
                typeName = compiler.get_name(type.self);
                break;
            default:
                return "";
            }

            for(size_t i = 0; i < type.array.size(); ++i)
            {
                if(i >= type.array_size_literal.size() || !type.array_size_literal[i])
                {
                    return "";
                }
                typeName = StringUtils::format("{}[{}]", typeName, type.array[i]);
            }
            return typeName;
        }

        static expected<std::string, std::string> stripGlslUbo(std::string glsl, spirv_cross::CompilerGLSL const& compiler, const spirv_cross::SmallVector<spirv_cross::Resource>& ubos)
        {
            static const std::regex structRegex{R"(struct\s+(\w+)\s*\{[^}]+\}\s*;)"};
            static const std::regex uniformRegex{R"(uniform\s+(\w+)\s+(\w+)\s*;)"};
            static const std::regex arrayWrapperRegex{
                R"(struct\s+(_Array_\w+)\s*\{\s*(\w+)\s+data((?:\s*\[\s*\d+\s*\])+);\s*\}\s*;)"};
            static const std::regex fieldAccessRegex{R"(\b(\w+)\s*\.\s*(\w+)\s*\[)"};
            struct Replacement final
            {
                size_t position;
                size_t length;
                std::string value;
            };
            auto const replaceMatches = [](std::string& source, const std::regex& regex, const auto& replacement)
            {
                std::vector<Replacement> replacements;
                for(std::sregex_iterator it{source.begin(), source.end(), regex}, end; it != end; ++it)
                {
                    const auto& match = *it;
                    auto value = replacement(match);
                    if(value)
                    {
                        replacements.push_back({static_cast<size_t>(match.position()), static_cast<size_t>(match.length()), *value});
                    }
                }
                for(auto& replacement : std::views::reverse(replacements))
                {
                    source.replace(replacement.position, replacement.length, replacement.value);
                }
            };

            for(const auto& ubo : ubos)
            {
                const auto& bufferName = compiler.get_name(ubo.id);
                const auto& bufferType = ubo.name;
                const auto& type = compiler.get_type(ubo.type_id);
                std::ostringstream uniforms;
                for(size_t i = 0; i < type.member_types.size(); ++i)
                {
                    const auto& memberName = compiler.get_member_name(ubo.base_type_id, i);
                    const auto& memberType = compiler.get_type(type.member_types[i]);
                    auto const typeStr = typeToString(memberType, compiler);
                    if(typeStr.empty())
                    {
                        return unexpected{StringUtils::format("failed to convert uniform {} to string", memberName)};
                    }
                    uniforms << StringUtils::format("uniform {} {};\n", typeStr, memberName);
                    StringUtils::replace(glsl, StringUtils::format("{}.{}", bufferName, memberName), memberName);
                }
                const auto uniformDeclarations = uniforms.str();
                replaceMatches(glsl, structRegex, [&bufferType](const std::smatch& match) -> std::optional<std::string>
                               { return match[1].str() == bufferType ? std::optional<std::string>{""} : std::nullopt; });
                replaceMatches(glsl, uniformRegex, [&bufferType, &uniformDeclarations](const std::smatch& match) -> std::optional<std::string>
                               { return match[1].str() == bufferType ? std::optional<std::string>{uniformDeclarations} : std::nullopt; });
            }

            struct ArrayWrapper final
            {
                std::string name;
                std::string elementType;
                std::string dimensions;
            };
            std::vector<ArrayWrapper> wrappers;
            for(std::sregex_iterator it{glsl.begin(), glsl.end(), arrayWrapperRegex}, end; it != end; ++it)
            {
                wrappers.push_back({.name = (*it)[1].str(), .elementType = (*it)[2].str(), .dimensions = (*it)[3].str()});
            }
            for(const auto& wrapper : wrappers)
            {
                std::vector<std::string> uniformNames;
                replaceMatches(glsl, uniformRegex, [&wrapper, &uniformNames](const std::smatch& match) -> std::optional<std::string>
                               {
                    if (match[1].str() != wrapper.name)
                    {
                        return std::nullopt;
                    }
                    uniformNames.push_back(match[2].str());
                    return StringUtils::format("uniform {} {}{};", wrapper.elementType, match[2].str(), wrapper.dimensions); });
                if(uniformNames.empty())
                {
                    continue;
                }
                replaceMatches(glsl, fieldAccessRegex, [&uniformNames](const std::smatch& match) -> std::optional<std::string>
                               {
                    if (match[2].str() != "data" || std::ranges::find(uniformNames, match[1].str()) == uniformNames.end())
                    {
                        return std::nullopt;
                    }
                    return StringUtils::format("{}[", match[1].str()); });
                replaceMatches(glsl, structRegex, [&wrapper](const std::smatch& match) -> std::optional<std::string>
                               { return match[1].str() == wrapper.name ? std::optional<std::string>{""} : std::nullopt; });
            }

            return glsl;
        }

        static std::string replaceStorageBufferTypes(std::string glsl, uint32_t version)
        {
            if(version < 430)
            {
                StringUtils::replace(glsl, "readonly buffer", "uniform");
                StringUtils::replace(glsl, "layout(std430)", "layout(std140)");
            }
            return glsl;
        }

        expected<std::string, std::string> compileToBgfx(std::string_view spirv, ShaderType type, const std::string& profile) noexcept
        {
            spirv_cross::CompilerGLSL compiler{reinterpret_cast<const uint32_t*>(&spirv.front()), spirv.size() / 4};
            spirv_cross::CompilerGLSL::Options options;
            options.version = std::stoi(profile);
            options.es = profile.ends_with("_es");
            options.enable_420pack_extension = true;
            options.emit_uniform_buffer_as_plain_uniforms = true;
            options.enable_row_major_load_workaround = false;
            options.fragment.default_float_precision = spirv_cross::CompilerGLSL::Options::Precision::Highp;
            options.vulkan_semantics = false;
            compiler.set_common_options(options);

            auto const fixResourceNames = [&compiler](auto& resources)
            {
                for(auto const& res : resources)
                {
                    auto const name = compiler.get_name(res.id);
                    auto const pos = name.find('.');
                    if(pos != std::string::npos)
                    {
                        compiler.set_name(res.id, name.substr(pos + 1));
                    }
                }
            };

            try
            {
                compiler.build_dummy_sampler_for_combined_images();
                compiler.build_combined_image_samplers();
                for(const auto& sampler : compiler.get_combined_image_samplers())
                {
                    compiler.set_name(sampler.combined_id, compiler.get_name(sampler.image_id));
                }

                auto resources = compiler.get_shader_resources();
                fixResourceNames(resources.sampled_images);

                if(type == ShaderType::Vertex)
                {
                    for(auto const& input : resources.stage_inputs)
                    {
                        std::string_view name = input.name;
                        const auto lastDotPos = name.rfind('.');
                        if(lastDotPos != std::string::npos)
                        {
                            name = name.substr(lastDotPos + 1);
                            compiler.set_name(input.id, std::string{name});
                        }
                    }
                    fixResourceNames(resources.stage_outputs);
                }
                else if(type == ShaderType::Fragment)
                {
                    fixResourceNames(resources.stage_inputs);
                }

                auto source = compiler.compile();
                auto result = stripGlslUbo(source, compiler, resources.uniform_buffers);
                if(!result)
                {
                    return unexpected{StringUtils::format("failed to strip glsl uniform buffer objects: {}", result.error())};
                }
                source = std::move(result).value();
                source = replaceStorageBufferTypes(source, options.version);

                return source;
            }
            catch(const std::exception& e)
            {
                return unexpected<std::string>{e.what()};
            }
        }
    } // namespace GlslCompiler
} // namespace darmok
