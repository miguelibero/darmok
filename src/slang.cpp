#include "detail/slang.hpp"
#include "detail/glsl.hpp"
#include "detail/metal.hpp"
#include "detail/program_core.hpp"
#include <algorithm>
#include <bgfx/bgfx.h>
#include <bx/bx.h>
#include <bx/platform.h>
#include <cstddef>
#include <cstdint>
#include <darmok/collection.hpp>
#include <darmok/data.hpp>
#include <darmok/data_stream.hpp>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/protobuf/program.pb.h>
#include <darmok/protobuf/varying.pb.h>
#include <darmok/slang.hpp>
#include <darmok/stream.hpp>
#include <darmok/string.hpp>
#include <darmok/task.hpp>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <google/protobuf/repeated_ptr_field.h>
#include <iostream>
#include <iterator>
#include <limits>
#include <magic_enum/magic_enum_format.hpp>
#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <slang-com-ptr.h>
#include <slang.h>
#include <sstream>
#include <stop_token>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#define SLANG_TRY(desc, failable)                         \
    do                                                    \
    {                                                     \
        auto result = (failable);                         \
        if(SLANG_FAILED(result))                          \
            return darmok::unexpected{std::string{desc}}; \
    }                                                     \
    while(false)

namespace darmok
{
    namespace SlangBgfxShaderUtils
    {
        constexpr uint8_t uniformFragmentBit = 0x10;
        constexpr uint8_t uniformReadOnlyBit = 0x40;

        constexpr uint16_t storageBufferDescriptor = 0x0007;
        constexpr uint16_t storageImageDescriptor = 0x0003;

        constexpr uint8_t version = 11;

        static constexpr uint32_t composeMagic(char a, char b, char c, uint8_t ver)
        {
            return (static_cast<uint32_t>(a)) | (static_cast<uint32_t>(b) << 8) | (static_cast<uint32_t>(c) << 16) |
                   static_cast<uint32_t>(ver) << 24;
        }

        constexpr uint32_t magicCsh = composeMagic('C', 'S', 'H', version);
        constexpr uint32_t magicFsh = composeMagic('F', 'S', 'H', version);
        constexpr uint32_t magicVsh = composeMagic('V', 'S', 'H', version);

        static constexpr uint32_t getMagic(SlangStage stage)
        {
            switch(stage)
            {
            case SLANG_STAGE_VERTEX:
                return magicVsh;
            case SLANG_STAGE_FRAGMENT:
                return magicFsh;
            case SLANG_STAGE_COMPUTE:
                return magicCsh;
            default:
                return 0;
            }
        }

        static std::string getDiagnosticsString(slang::IBlob* diagnostics) noexcept
        {
            if(diagnostics == nullptr)
            {
                return {};
            }
            return {static_cast<const char*>(diagnostics->getBufferPointer()), diagnostics->getBufferSize()};
        }

        static expected<std::optional<protobuf::Bgfx::Attrib>, std::string> getBgfxAttrib(std::string_view semanticName, size_t semanticIndex) noexcept
        {
            auto const consecutive = [semanticIndex](protobuf::Bgfx::Attrib base, int max) -> expected<std::optional<protobuf::Bgfx::Attrib>, std::string>
            {
                if(std::cmp_greater_equal(semanticIndex, max))
                {
                    return unexpected{StringUtils::format("unsupported index {} for attrib type {}", semanticIndex, base)};
                }
                return static_cast<protobuf::Bgfx::Attrib>(static_cast<int>(base) + semanticIndex);
            };
            if(semanticName == "POSITION")
            {
                return protobuf::Bgfx::Position;
            }
            if(semanticName == "NORMAL")
            {
                return protobuf::Bgfx::Normal;
            }
            if(semanticName == "TANGENT")
            {
                return protobuf::Bgfx::Tangent;
            }
            if(semanticName == "BITANGENT")
            {
                return protobuf::Bgfx::Bitangent;
            }
            if(semanticName == "TEXCOORD")
            {
                return consecutive(protobuf::Bgfx::TexCoord0, 8);
            }
            if(semanticName == "COLOR")
            {
                return consecutive(protobuf::Bgfx::Color0, 4);
            }
            if(semanticName == "BLENDINDICES")
            {
                return protobuf::Bgfx::Indices;
            }
            if(semanticName == "BLENDWEIGHT")
            {
                return protobuf::Bgfx::Weight;
            }
            if(semanticName.starts_with("SV_"))
            {
                return std::nullopt;
            }
            return protobuf::Bgfx::Custom;
        }

        static std::optional<protobuf::Bgfx::AttribType> getBgfxAttribType(slang::TypeReflection::ScalarType scalarType) noexcept
        {
            switch(scalarType)
            {
            case slang::TypeReflection::ScalarType::UInt8:
            case slang::TypeReflection::ScalarType::UInt32:
                return protobuf::Bgfx::Uint8;
            case slang::TypeReflection::ScalarType::Int16:
                return protobuf::Bgfx::Int16;
            case slang::TypeReflection::ScalarType::Float16:
                return protobuf::Bgfx::Half;
            case slang::TypeReflection::ScalarType::Float32:
                return protobuf::Bgfx::Float;
            default:
                return std::nullopt;
            }
        }

        static expected<slang::TypeLayoutReflection*, std::string> getStructParamLayout(slang::EntryPointReflection& entryPoint) noexcept
        {
            if(entryPoint.getParameterCount() == 0)
            {
                return unexpected<std::string>{"vertex entry point without parameters"};
            }
            auto* param = entryPoint.getParameterByIndex(0);
            auto* typeLayout = param->getTypeLayout();
            if(typeLayout->getType()->getKind() != slang::TypeReflection::Kind::Struct)
            {
                return unexpected<std::string>{"vertex entry point param is not a struct"};
            }
            return typeLayout;
        }

        constexpr std::string_view vertexNormalizeAttrName = "DarmokVertexNormalize";
        constexpr std::string_view vertexAsIntAttrName = "DarmokVertexAsInt";

        static expected<protobuf::VertexLayout, std::string> createVertexLayout(slang::EntryPointReflection& entryPoint) noexcept
        {
            return catchExceptions([&] -> expected<protobuf::VertexLayout, std::string>
            {
                if(entryPoint.getStage() != SLANG_STAGE_VERTEX)
                {
                    return unexpected<std::string>{"entry point is not a vertex state"};
                }
                auto typeLayoutResult = getStructParamLayout(entryPoint);
                if(!typeLayoutResult)
                {
                    return unexpected<std::string>{std::move(typeLayoutResult).error()};
                }
                auto* typeLayout = typeLayoutResult.value();
                protobuf::VertexLayout vertexLayout;

                SlangInt const fieldCount = typeLayout->getFieldCount();
                for(SlangInt f = 0; f < fieldCount; ++f)
                {
                    auto* field = typeLayout->getFieldByIndex(f);
                    auto* fieldType = field->getTypeLayout()->getType();
                    const auto* name = field->getName();
                    const auto* semanticName = field->getSemanticName();
                    if(name == nullptr || semanticName == nullptr)
                    {
                        continue;
                    }
                    auto bgfxAttribResult = getBgfxAttrib(semanticName, field->getSemanticIndex());
                    if(!bgfxAttribResult)
                    {
                        return unexpected<std::string>{StringUtils::format("unsupported attrib {} in vertex field {}: {}", semanticName, name, bgfxAttribResult.error())};
                    }
                    auto& bgfxAttrib = bgfxAttribResult.value();
                    if(!bgfxAttrib)
                    {
                        continue;
                    }
                    auto bgfxAttribType = getBgfxAttribType(fieldType->getScalarType());
                    if(!bgfxAttribType)
                    {
                        return unexpected<std::string>{StringUtils::format("unsupported attrib type {} in vertex field {}", fieldType->getScalarType(), name)};
                    }

                    auto& vertexAttrib = *vertexLayout.add_attributes();
                    vertexAttrib.set_bgfx(*bgfxAttrib);
                    vertexAttrib.set_bgfx_type(*bgfxAttribType);
                    vertexAttrib.set_num(fieldType->getElementCount());

                    auto* var = field->getVariable();
                    unsigned const attrCount = var->getUserAttributeCount();

                    for(unsigned i = 0; i < attrCount; i++)
                    {
                        auto* attr = var->getUserAttributeByIndex(i);
                        if(attr->getName() == vertexNormalizeAttrName)
                        {
                            vertexAttrib.set_bgfx_type(protobuf::Bgfx::Uint8);
                            vertexAttrib.set_normalize(true);
                        }
                        else if(attr->getName() == vertexAsIntAttrName)
                        {
                            vertexAttrib.set_as_int(true);
                        }
                    }
                }

                return vertexLayout;
            });
        }

        static expected<protobuf::FragmentLayout, std::string> createFragmentLayout(slang::EntryPointReflection& entryPoint) noexcept
        {
            return catchExceptions([&] -> expected<protobuf::FragmentLayout, std::string>
            {
                if(entryPoint.getStage() != SLANG_STAGE_FRAGMENT)
                {
                    return unexpected<std::string>{"entry point is not a fragment state"};
                }
                auto typeLayoutResult = getStructParamLayout(entryPoint);
                if(!typeLayoutResult)
                {
                    return unexpected<std::string>{std::move(typeLayoutResult).error()};
                }
                auto* typeLayout = typeLayoutResult.value();

                protobuf::FragmentLayout fragmentLayout;

                SlangInt const fieldCount = typeLayout->getFieldCount();
                for(SlangInt f = 0; f < fieldCount; ++f)
                {
                    auto& fragAttrib = *fragmentLayout.add_attributes();
                    auto* field = typeLayout->getFieldByIndex(f);
                    auto* fieldType = field->getTypeLayout()->getType();
                    fragAttrib.set_num(fieldType->getElementCount());
                    fragAttrib.set_name(field->getName());
                }

                return fragmentLayout;
            });
        }

        using TargetProfileMap = std::unordered_map<SlangCompileTarget, std::string>;
        using RendererTargetMap = std::unordered_map<bgfx::RendererType::Enum, SlangCompileTarget>;

        const TargetProfileMap _targetProfileMap{
            {SlangCompileTarget::SLANG_DXBC, "sm_5_0"},
            {SlangCompileTarget::SLANG_DXIL, "sm_6_5"}, // -disable-payload-qualifiers option error
            {SlangCompileTarget::SLANG_METAL, "metallib_2_4"},
            {SlangCompileTarget::SLANG_SPIRV, "spirv_1_3"},
        };

        const std::vector<SlangCompileTarget> _supportedTargets{
#if BX_PLATFORM_WINDOWS
            SlangCompileTarget::SLANG_DXBC,
            SlangCompileTarget::SLANG_DXIL,
#elif BX_PLATFORM_OSX
            SlangCompileTarget::SLANG_METAL,
#endif
            SlangCompileTarget::SLANG_SPIRV,
        };

        const RendererTargetMap _rendererTargets{
            {
                bgfx::RendererType::Direct3D11,
                SlangCompileTarget::SLANG_DXBC,
            },
            {
                bgfx::RendererType::Direct3D12,
                // DXIL does not seem to work with bgfx
                // SlangCompileTarget::SLANG_DXIL,
                SlangCompileTarget::SLANG_DXBC,
            },
            {
                bgfx::RendererType::Metal,
                SlangCompileTarget::SLANG_METAL,
            },
            {
                bgfx::RendererType::Vulkan,
                SlangCompileTarget::SLANG_SPIRV,
            },
            {
                bgfx::RendererType::OpenGL,
                SlangCompileTarget::SLANG_SPIRV,
            },
            {
                bgfx::RendererType::OpenGLES,
                SlangCompileTarget::SLANG_SPIRV,
            },
        };

        struct LayoutParam final
        {
            std::string name;
            std::string qualifiedName;
            bgfx::Attrib::Enum attrib = bgfx::Attrib::Count;
        };

        enum class TextureComponentType : uint8_t
        {
            Float,
            Int,
            Uint,
            Depth,
            UnfilterableFloat,

            Unknown,
        };

        enum class TextureDimension : uint8_t
        {
            Dimension1D,
            Dimension2D,
            Dimension2DArray,
            DimensionCube,
            DimensionCubeArray,
            Dimension3D,

            Unknown,
        };

        struct Uniform final
        {
            std::string name;
            bgfx::UniformType::Enum type = bgfx::UniformType::Count;
            uint8_t num = 0;
            uint16_t regIndex = 0;
            uint16_t regCount = 0;
            TextureComponentType texComponent = TextureComponentType::Unknown;
            TextureDimension texDimension = TextureDimension::Unknown;
            bgfx::TextureFormat::Enum texFormat = bgfx::TextureFormat::Unknown;
        };

        struct UniformData final
        {
            std::vector<Uniform> uniforms;
            uint16_t bufferSize = 0;
        };

        static expected<bgfx::UniformType::Enum, std::string> convertUniformType(slang::TypeReflection& type, bool isCompute) noexcept
        {
            auto const kind = type.getKind();
            switch(kind)
            {
            case slang::TypeReflection::Kind::Resource: {
                if(isCompute || type.getResourceShape() == SlangResourceShape::SLANG_STRUCTURED_BUFFER)
                {
                    if(type.getResourceAccess() == SlangResourceAccess::SLANG_RESOURCE_ACCESS_READ)
                    {
                        return static_cast<bgfx::UniformType::Enum>(uniformReadOnlyBit | static_cast<uint8_t>(bgfx::UniformType::End));
                    }
                    return bgfx::UniformType::End;
                }
                return bgfx::UniformType::Sampler;
            }
            case slang::TypeReflection::Kind::SamplerState: {
                // skip sampler states
                return bgfx::UniformType::Count;
            }
            case slang::TypeReflection::Kind::Vector: {
                auto const count = type.getElementCount();
                if(count == 4)
                {
                    return bgfx::UniformType::Vec4;
                }
                return unexpected{StringUtils::format("unsupported uniform vector count {}", count)};
            }
            case slang::TypeReflection::Kind::Matrix: {
                auto const count = type.getRowCount();
                switch(count)
                {
                case 3:
                    return bgfx::UniformType::Mat3;
                case 4:
                    return bgfx::UniformType::Mat4;
                }
                return unexpected{StringUtils::format("unsupported uniform matrix count {}", count)};
            }
            default:
                return unexpected{StringUtils::format("unsupported uniform kind {}", kind)};
            }
        }

        static TextureComponentType convertTextureComponentType(slang::TypeReflection& type) noexcept
        {
            auto const texType = type.getResourceResultType()->getScalarType();
            switch(texType)
            {
            case slang::TypeReflection::ScalarType::Float16:
            case slang::TypeReflection::ScalarType::Float32:
            case slang::TypeReflection::ScalarType::Float64:
                return TextureComponentType::Float;
            case slang::TypeReflection::ScalarType::Int8:
            case slang::TypeReflection::ScalarType::Int16:
            case slang::TypeReflection::ScalarType::Int32:
            case slang::TypeReflection::ScalarType::Int64:
                return TextureComponentType::Int;
            case slang::TypeReflection::ScalarType::UInt8:
            case slang::TypeReflection::ScalarType::UInt16:
            case slang::TypeReflection::ScalarType::UInt32:
            case slang::TypeReflection::ScalarType::UInt64:
                return TextureComponentType::Uint;
            default:
                return TextureComponentType::Float;
            }
        }

        static TextureDimension convertTextureDimension(slang::TypeReflection& type) noexcept
        {
            auto const shape = type.getResourceShape();
            switch(shape)
            {
            case SLANG_TEXTURE_1D:
                return TextureDimension::Dimension1D;
            case SLANG_TEXTURE_2D: // original bgfx compiler vulkan compiler reports simple BgfxSampler as array so we're doing same here
            case SLANG_TEXTURE_2D_ARRAY:
                return TextureDimension::Dimension2DArray;
            case SLANG_TEXTURE_CUBE:
                return TextureDimension::DimensionCube;
            case SLANG_TEXTURE_CUBE_ARRAY:
                return TextureDimension::DimensionCubeArray;
            case SLANG_TEXTURE_3D:
                return TextureDimension::Dimension3D;
            default:
                return TextureDimension::Unknown;
            }
        }

        static ShaderType convertShaderType(SlangStage stage) noexcept
        {
            switch(stage)
            {
            case SLANG_STAGE_FRAGMENT:
                return ShaderType::Fragment;
            case SLANG_STAGE_VERTEX:
                return ShaderType::Vertex;
            case SLANG_STAGE_COMPUTE:
                return ShaderType::Compute;
            default:
                return ShaderType::Unknown;
            }
        }

        static bgfx::TextureFormat::Enum convertTextureFormat(SlangImageFormat format) noexcept
        {
            switch(format)
            {
            case SLANG_IMAGE_FORMAT_unknown:
                return bgfx::TextureFormat::Unknown;
            case SLANG_IMAGE_FORMAT_rgba32f:
                return bgfx::TextureFormat::RGBA32F;
            case SLANG_IMAGE_FORMAT_rgba16f:
                return bgfx::TextureFormat::RGBA16F;
            case SLANG_IMAGE_FORMAT_rg32f:
                return bgfx::TextureFormat::RG32F;
            case SLANG_IMAGE_FORMAT_rg16f:
                return bgfx::TextureFormat::RG16F;
            case SLANG_IMAGE_FORMAT_r11f_g11f_b10f:
                return bgfx::TextureFormat::RG11B10F;
            case SLANG_IMAGE_FORMAT_r32f:
                return bgfx::TextureFormat::R32F;
            case SLANG_IMAGE_FORMAT_r16f:
                return bgfx::TextureFormat::R16F;
            case SLANG_IMAGE_FORMAT_rgba16:
                return bgfx::TextureFormat::RGBA16;
            case SLANG_IMAGE_FORMAT_rgb10_a2:
                return bgfx::TextureFormat::RGB10A2;
            case SLANG_IMAGE_FORMAT_rgba8:
                return bgfx::TextureFormat::RGBA8;
            case SLANG_IMAGE_FORMAT_rg16:
                return bgfx::TextureFormat::RG16;
            case SLANG_IMAGE_FORMAT_rg8:
                return bgfx::TextureFormat::RG8;
            case SLANG_IMAGE_FORMAT_r16:
                return bgfx::TextureFormat::R16;
            case SLANG_IMAGE_FORMAT_r8:
                return bgfx::TextureFormat::R8;
            case SLANG_IMAGE_FORMAT_rgba16_snorm:
                return bgfx::TextureFormat::RGBA16S;
            case SLANG_IMAGE_FORMAT_rgba8_snorm:
                return bgfx::TextureFormat::RGBA8S;
            case SLANG_IMAGE_FORMAT_rg16_snorm:
                return bgfx::TextureFormat::RG16S;
            case SLANG_IMAGE_FORMAT_rg8_snorm:
                return bgfx::TextureFormat::RG8S;
            case SLANG_IMAGE_FORMAT_r16_snorm:
                return bgfx::TextureFormat::R16S;
            case SLANG_IMAGE_FORMAT_r8_snorm:
                return bgfx::TextureFormat::R8S;
            case SLANG_IMAGE_FORMAT_rgba32i:
                return bgfx::TextureFormat::RGBA32I;
            case SLANG_IMAGE_FORMAT_rgba16i:
                return bgfx::TextureFormat::RGBA16I;
            case SLANG_IMAGE_FORMAT_rgba8i:
                return bgfx::TextureFormat::RGBA8I;
            case SLANG_IMAGE_FORMAT_rg32i:
                return bgfx::TextureFormat::RG32I;
            case SLANG_IMAGE_FORMAT_rg16i:
                return bgfx::TextureFormat::RG16I;
            case SLANG_IMAGE_FORMAT_rg8i:
                return bgfx::TextureFormat::RG8I;
            case SLANG_IMAGE_FORMAT_r32i:
                return bgfx::TextureFormat::R32I;
            case SLANG_IMAGE_FORMAT_r16i:
                return bgfx::TextureFormat::R16I;
            case SLANG_IMAGE_FORMAT_r8i:
                return bgfx::TextureFormat::R8I;
            case SLANG_IMAGE_FORMAT_rgba32ui:
                return bgfx::TextureFormat::RGBA32U;
            case SLANG_IMAGE_FORMAT_rgba16ui:
                return bgfx::TextureFormat::RGBA16U;
            case SLANG_IMAGE_FORMAT_rgb10_a2ui:
                return bgfx::TextureFormat::RGB10A2;
            case SLANG_IMAGE_FORMAT_rgba8ui:
                return bgfx::TextureFormat::RGBA8U;
            case SLANG_IMAGE_FORMAT_rg32ui:
                return bgfx::TextureFormat::RG32U;
            case SLANG_IMAGE_FORMAT_rg16ui:
                return bgfx::TextureFormat::RG16U;
            case SLANG_IMAGE_FORMAT_rg8ui:
                return bgfx::TextureFormat::RG8U;
            case SLANG_IMAGE_FORMAT_r32ui:
                return bgfx::TextureFormat::R32U;
            case SLANG_IMAGE_FORMAT_r16ui:
                return bgfx::TextureFormat::R16U;
            case SLANG_IMAGE_FORMAT_r8ui:
                return bgfx::TextureFormat::R8U;
            case SLANG_IMAGE_FORMAT_r64ui:
            case SLANG_IMAGE_FORMAT_r64i:
                return bgfx::TextureFormat::Unknown;
            case SLANG_IMAGE_FORMAT_bgra8:
                return bgfx::TextureFormat::BGRA8;
            default:
                return bgfx::TextureFormat::Unknown;
            }
        }

        static std::unordered_map<bgfx::Attrib::Enum, uint16_t> attribToIdMap = {
            {bgfx::Attrib::Position, 0x0001},
            {bgfx::Attrib::Normal, 0x0002},
            {bgfx::Attrib::Tangent, 0x0003},
            {bgfx::Attrib::Bitangent, 0x0004},
            {bgfx::Attrib::Color0, 0x0005},
            {bgfx::Attrib::Color1, 0x0006},
            {bgfx::Attrib::Color2, 0x0018},
            {bgfx::Attrib::Color3, 0x0019},
            {bgfx::Attrib::Indices, 0x000e},
            {bgfx::Attrib::Weight, 0x000f},
            {bgfx::Attrib::TexCoord0, 0x0010},
            {bgfx::Attrib::TexCoord1, 0x0011},
            {bgfx::Attrib::TexCoord2, 0x0012},
            {bgfx::Attrib::TexCoord3, 0x0013},
            {bgfx::Attrib::TexCoord4, 0x0014},
            {bgfx::Attrib::TexCoord5, 0x0015},
            {bgfx::Attrib::TexCoord6, 0x0016},
            {bgfx::Attrib::TexCoord7, 0x0017},
            {bgfx::Attrib::Count, 0xFFFF},
        };

        static uint16_t attribToId(bgfx::Attrib::Enum attr)
        {
            return attribToIdMap.at(attr);
        }

        static uint16_t layoutParamToId(const LayoutParam& param, bgfx::RendererType::Enum renderer)
        {
            if(renderer == bgfx::RendererType::Vulkan && param.name.contains("data"))
            {
                return std::numeric_limits<uint16_t>::max();
            }
            return attribToId(param.attrib);
        }

        static expected<std::vector<LayoutParam>, std::string> getLayoutParams(slang::VariableLayoutReflection& layout, const std::string& prefix = "") noexcept
        {
            return catchExceptions([&] -> expected<std::vector<LayoutParam>, std::string>
            {
                std::vector<LayoutParam> params;
                auto* typeLayout = layout.getTypeLayout();

                switch(typeLayout->getKind())
                {
                case slang::TypeReflection::Kind::Struct: {
                    for(int i = 0; i < typeLayout->getFieldCount(); i++)
                    {
                        auto* field = typeLayout->getFieldByIndex(i);
                        auto const subprefix = layout.getName() != nullptr ? prefix + layout.getName() + "." : "";
                        auto subparams = getLayoutParams(*field, subprefix);
                        if(!subparams)
                        {
                            return unexpected{StringUtils::format("failed in field {}: {}", subprefix, subparams.error())};
                        }
                        params.insert(params.end(), subparams->begin(), subparams->end());
                    }
                    break;
                }
                case slang::TypeReflection::Kind::Vector:
                case slang::TypeReflection::Kind::Scalar: {
                    if(layout.getSemanticName() == nullptr)
                    {
                        return unexpected{StringUtils::format("no semantic name specified for var: {}", layout.getName())};
                    }
                    auto attribResult = getBgfxAttrib(layout.getSemanticName(), layout.getSemanticIndex());
                    if(!attribResult)
                    {
                        return unexpected{StringUtils::format("unsupported semantic name: {}", layout.getSemanticName())};
                    }
                    if(auto& attrib = attribResult.value())
                    {
                        params.emplace_back(layout.getName(), prefix + layout.getName(), static_cast<bgfx::Attrib::Enum>(*attrib));
                    }
                    break;
                }
                default:
                    return unexpected{StringUtils::format("Unsupported type of param: {}", layout.getName())};
                }
                return params;
            });
        }

        static expected<std::vector<Uniform>, std::string> getUniforms(slang::VariableLayoutReflection& param, SlangStage stage)
        {
            auto& paramType = *param.getType();
            auto const paramKind = paramType.getKind();
            auto const isCompute = stage == SLANG_STAGE_COMPUTE;
            const auto* paramName = param.getName();

            std::vector<Uniform> uniforms;

            if(paramKind == slang::TypeReflection::Kind::ConstantBuffer)
            {
                auto& paramLayout = *param.getTypeLayout();
                auto& elementsVarLayout = *paramLayout.getElementVarLayout();
                auto& elementsTypeLayout = *elementsVarLayout.getTypeLayout();

                auto const paramCount = elementsTypeLayout.getFieldCount();
                for(unsigned int i = 0; i < paramCount; i++)
                {
                    auto& subparam = *elementsTypeLayout.getFieldByIndex(i);
                    auto fieldResult = getUniforms(subparam, stage);
                    if(!fieldResult)
                    {
                        return unexpected{StringUtils::format("getting uniform for field {}: {}", subparam.getName(), fieldResult.error())};
                    }
                    uniforms.insert(uniforms.end(), fieldResult->begin(), fieldResult->end());
                }
                return uniforms;
            }

            bool const isArray = paramKind == slang::TypeReflection::Kind::Array;
            auto& elementType = isArray ? *paramType.getElementType() : paramType;
            auto convertResult = convertUniformType(elementType, isCompute);
            if(!convertResult)
            {
                return unexpected{StringUtils::format("faied to convert param {}: {}", paramName, convertResult.error())};
            }
            auto const convertedType = *convertResult;
            if(convertedType == bgfx::UniformType::Count)
            {
                return uniforms;
            }
            bool const isBuffer = elementType.getKind() == slang::TypeReflection::Kind::Resource &&
                                  elementType.getResourceShape() == SlangResourceShape::SLANG_STRUCTURED_BUFFER;
            bool const isSampler = convertedType == bgfx::UniformType::Sampler && !isCompute;
            bool const isStorageImage = elementType.getKind() == slang::TypeReflection::Kind::Resource && !isBuffer && !isCompute;

            auto& uniform = uniforms.emplace_back();

            uniform.name = paramName;
            uniform.type = convertedType;
            uniform.num = isArray ? paramType.getElementCount() : 1;

            if(isSampler)
            {
                uniform.regIndex = param.getBindingIndex();
                uniform.regCount = uniform.num;
            }
            else if(isBuffer)
            {
                uniform.regIndex = param.getBindingIndex();
                uniform.regCount = storageBufferDescriptor;
            }
            else if(isStorageImage)
            {
                uniform.regIndex = param.getBindingIndex();
                uniform.regCount = storageImageDescriptor;
            }
            else
            {
                uniform.regIndex = param.getOffset();
                uniform.regCount = elementType.getRowCount() * uniform.num;
            }

            if(isSampler || isStorageImage)
            {
                uniform.texComponent = convertTextureComponentType(paramType);
                uniform.texDimension = convertTextureDimension(paramType);
                uniform.texFormat = convertTextureFormat(param.getImageFormat());
            }

            return uniforms;
        }

        static expected<UniformData, std::string> getUniforms(slang::ProgramLayout& layout, SlangStage stage) noexcept
        {
            auto& varsLayout = *layout.getGlobalParamsVarLayout();
            auto& typeLayout = *varsLayout.getTypeLayout();
            UniformData data;

            auto& elementsVarLayout = *typeLayout.getElementVarLayout();
            auto& elementsTypeLayout = *elementsVarLayout.getTypeLayout();

            auto const paramCount = elementsTypeLayout.getFieldCount();
            for(unsigned int i = 0; i < paramCount; i++)
            {
                auto& param = *elementsTypeLayout.getFieldByIndex(i);
                auto fieldResult = getUniforms(param, stage);
                if(!fieldResult)
                {
                    return unexpected{StringUtils::format("getting uniform for field {}: {}", param.getName(), fieldResult.error())};
                }
                data.uniforms.insert(data.uniforms.end(), fieldResult->begin(), fieldResult->end());
            }

            data.bufferSize = static_cast<uint16_t>(elementsTypeLayout.getSize());
            return data;
        }

        static uint32_t hashLayoutParams(const std::vector<LayoutParam>& params) noexcept
        {
            uint32_t hash = 0;
            std::vector<std::string> names(params.size());
            std::ranges::transform(params, names.begin(), [](const auto& p)
            {
                return p.name;
            });
            std::ranges::sort(names);
            std::hash<std::string> const hasher;
            for(const auto& name : names)
            {
                hash ^= hasher(name);
            }
            return hash;
        }

        static expected<protobuf::Shader, std::string> createShader(slang::IComponentType& linkedProgram, bgfx::RendererType::Enum renderer, const std::unordered_set<std::string>& defines) noexcept
        {
            return catchExceptions([&] -> expected<protobuf::Shader, std::string>
            {
                protobuf::Shader shader;

                for(const auto& define : defines)
                {
                    *shader.add_defines() = define;
                }

                SlangInt const entryPointIdx = 0;
                SlangInt const targetIdx = 0;

                Slang::ComPtr<slang::IBlob> data;
                Slang::ComPtr<slang::IBlob> diagnostics;
                if(SLANG_FAILED(linkedProgram.getEntryPointCode(entryPointIdx, targetIdx, data.writeRef(), diagnostics.writeRef())))
                {
                    return unexpected{getDiagnosticsString(diagnostics)};
                }
                std::string shaderData{static_cast<const char*>(data->getBufferPointer()), data->getBufferSize()};

                auto* programLayout = linkedProgram.getLayout(targetIdx, diagnostics.writeRef());
                if(programLayout == nullptr)
                {
                    return unexpected{getDiagnosticsString(diagnostics)};
                }
                auto* entryPoint = programLayout->getEntryPointByIndex(entryPointIdx);
                auto const stage = entryPoint->getStage();

                std::vector<LayoutParam> inputParams;
                {
                    for(int i = 0; i < entryPoint->getParameterCount(); i++)
                    {
                        auto* varLayout = entryPoint->getParameterByIndex(i);
                        auto result = getLayoutParams(*varLayout);
                        if(!result)
                        {
                            return unexpected<std::string>{StringUtils::format("could not get input param {} layout: {}", i, result.error())};
                        }
                        inputParams.insert(inputParams.begin(), result->begin(), result->end());
                    }
                }

                std::vector<LayoutParam> outputParams;
                {
                    auto* varLayout = entryPoint->getResultVarLayout();
                    if(varLayout == nullptr)
                    {
                        return unexpected<std::string>{"could not get result layout"};
                    }
                    auto result = getLayoutParams(*varLayout);
                    if(!result)
                    {
                        return unexpected<std::string>{StringUtils::format("could not get result layout: {}", result.error())};
                    }
                    outputParams = std::move(result).value();
                }

                Slang::ComPtr<slang::IMetadata> metadata;
                if(SLANG_FAILED(linkedProgram.getEntryPointMetadata(entryPointIdx, targetIdx, metadata.writeRef(), diagnostics.writeRef())))
                {
                    return unexpected{getDiagnosticsString(diagnostics)};
                }

                auto uniformsResult = getUniforms(*programLayout, stage);
                if(!uniformsResult)
                {
                    return unexpected{StringUtils::format("getting uniforms: {}", uniformsResult.error())};
                }
                auto const uniformData = std::move(uniformsResult).value();

                if(GlslCompiler::supports(renderer))
                {
                    auto const profile = ShaderParser::getRendererProfile(renderer);
                    auto bgfxResult = GlslCompiler::compileToBgfx(shaderData, convertShaderType(stage), profile);
                    if(!bgfxResult)
                    {
                        return unexpected{StringUtils::format("failed to compile bgfx glsl profile {}: {}", profile, bgfxResult.error())};
                    }
                    shaderData = std::move(bgfxResult).value();
                }
                else if(MetalCompiler::supports(renderer))
                {
                    std::string const entryName = entryPoint->getName();
                    auto metalResult = MetalCompiler::postProcess(std::move(shaderData), entryName);
                    if(!metalResult)
                    {
                        return unexpected{StringUtils::format("Metal MSL post-process failed: {}", metalResult.error())};
                    }
                    shaderData = std::move(metalResult).value();
                }

                Data bgfxShaderData;
                DataOutputStream out{bgfxShaderData};

                out.writebin(SlangBgfxShaderUtils::getMagic(stage));

                if(stage == SLANG_STAGE_FRAGMENT)
                {
                    out.writebin(hashLayoutParams(inputParams));
                    out.writebin<uint32_t>(0);
                }
                else
                {
                    out.writebin<uint32_t>(0);
                    out.writebin(hashLayoutParams(outputParams));
                }

                out.writebin(static_cast<uint16_t>(uniformData.uniforms.size()));

                const uint8_t fragmentBit = stage == SLANG_STAGE_FRAGMENT ? uniformFragmentBit : 0;

                for(const auto& uniform : uniformData.uniforms)
                {
                    out.writebin<uint8_t>(uniform.name.size());
                    out.writebin(&uniform.name.front(), sizeof(std::string::value_type) * uniform.name.size());
                    out.writebin(static_cast<uint8_t>(uniform.type | fragmentBit));
                    out.writebin(uniform.num);
                    out.writebin(uniform.regIndex);
                    out.writebin(uniform.regCount);
                    out.writebin(static_cast<uint8_t>(uniform.texComponent));
                    out.writebin(static_cast<uint8_t>(uniform.texDimension));
                    out.writebin(static_cast<uint16_t>(uniform.texFormat));
                }

                out.writebin<uint32_t>(shaderData.size());
                out.writebin(&shaderData.front(), shaderData.size());
                out.writebin<uint8_t>(0);

                out.writebin<uint8_t>(inputParams.size());
                for(const auto& param : inputParams)
                {
                    out.writebin(layoutParamToId(param, renderer));
                }
                out.writebin(uniformData.bufferSize);

                auto dataStr = bgfxShaderData.view(0, out.tellp()).toString();
                shader.set_data(std::move(dataStr));

                return shader;
            });
        }

        static expected<bool, std::string> updateShader(protobuf::RendererProgram& rendererProg, slang::IComponentType& linkedProgram, SlangStage stage, bgfx::RendererType::Enum renderer, const std::unordered_set<std::string>& defines) noexcept
        {
            return catchExceptions([&] -> expected<bool, std::string>
            {
                auto result = createShader(linkedProgram, renderer, defines);
                if(!result)
                {
                    return unexpected{StringUtils::format("failed to create shader: {}", result.error())};
                }
                auto shader = std::move(result).value();
                google::protobuf::RepeatedPtrField<protobuf::Shader>* shaders = nullptr;
                if(stage == SLANG_STAGE_VERTEX)
                {
                    shaders = rendererProg.mutable_vertex_shaders();
                }
                else if(stage == SLANG_STAGE_FRAGMENT)
                {
                    shaders = rendererProg.mutable_fragment_shaders();
                }
                else
                {
                    return unexpected{StringUtils::format("invalid shader stage: {}", stage)};
                }

                /* possible optimization
                for (auto& oldShader : *shaders)
                {
                    if (oldShader.data() == shader.data())
                    {
                        return false;
                    }
                }
                */

                shaders->Add(std::move(shader));
                return true;
            });
        }

        static std::vector<slang::CompilerOptionEntry> getSessionCompilerOptions(
            bgfx::RendererType::Enum renderer, SlangStage stage,
            const SlangProgramCompilerConfig& config) noexcept
        {
            using Option = slang::CompilerOptionName;
            using Entry = slang::CompilerOptionEntry;

            std::vector<Entry> options;

            const auto addIntOption = [&options](Option name, int value0, int value1 = 0)
            {
                options.push_back(Entry{
                    .name = name,
                    .value = {
                        .kind = slang::CompilerOptionValueKind::Int,
                        .intValue0 = value0,
                        .intValue1 = value1,
                    },
                });
            };

            const auto addStringOption = [&options](Option name, const char* value0, const char* value1 = nullptr)
            {
                options.push_back(Entry{
                    .name = name,
                    .value = {
                        .kind = slang::CompilerOptionValueKind::String,
                        .stringValue0 = value0,
                        .stringValue1 = value1,
                    },
                });
            };

            if(config.optimizationLevel)
            {
                addIntOption(Option::Optimization, *config.optimizationLevel);
            }
            else if(config.includeDebugInfo)
            {
                addIntOption(
                    Option::Optimization,
                    SlangOptimizationLevel::SLANG_OPTIMIZATION_LEVEL_NONE);
            }

            if(config.includeDebugInfo)
            {
                addIntOption(
                    Option::DebugInformation,
                    SlangDebugInfoLevel::SLANG_DEBUG_INFO_LEVEL_MAXIMAL);

                if(renderer == bgfx::RendererType::Direct3D11 ||
                   renderer == bgfx::RendererType::Direct3D12)
                {
                    addIntOption(
                        Option::DebugInformationFormat,
                        SlangDebugInfoFormat::SLANG_DEBUG_INFO_FORMAT_PDB);
                }

                addIntOption(
                    Option::LineDirectiveMode,
                    SlangLineDirectiveMode::SLANG_LINE_DIRECTIVE_MODE_STANDARD);
            }

            addIntOption(Option::NoMangle, 1);

            constexpr int slangShiftKindConstantBuffer = 0;
            constexpr int slangShiftKindSampler = 1;
            constexpr int slangShiftKindShaderResource = 2;
            constexpr int slangShiftKindUnorderedAccess = 3;

            constexpr int vulkanVertexGlobalsBinding = 0;
            constexpr int vulkanFragmentGlobalsBinding = 1;
            constexpr int vulkanConstantBufferShift = 0;
            constexpr int vulkanSamplerShift = 2;
            constexpr int vulkanTextureShift = 2;

            const auto addVulkanShift =
                [&addIntOption](int kind, int shift)
            {
                addIntOption(Option::VulkanBindShiftAll, kind, shift);
            };

            if(renderer == bgfx::RendererType::OpenGL || renderer == bgfx::RendererType::OpenGLES)
            {
                addVulkanShift(slangShiftKindConstantBuffer, 0);
                addVulkanShift(slangShiftKindSampler, 0);
                addVulkanShift(slangShiftKindShaderResource, 0);
                addVulkanShift(slangShiftKindUnorderedAccess, 0);
            }
            else if(renderer == bgfx::RendererType::Vulkan)
            {
                const int globalsBinding =
                    stage == SLANG_STAGE_FRAGMENT
                        ? vulkanFragmentGlobalsBinding
                        : vulkanVertexGlobalsBinding;
                addIntOption(Option::VulkanBindGlobals, globalsBinding);

                addVulkanShift(slangShiftKindConstantBuffer, vulkanConstantBufferShift);
                addVulkanShift(slangShiftKindSampler, vulkanSamplerShift);
                addVulkanShift(slangShiftKindShaderResource, vulkanTextureShift);
                addVulkanShift(slangShiftKindUnorderedAccess, vulkanTextureShift);
            }

            if(stage == SLANG_STAGE_VERTEX)
            {
                addStringOption(slang::CompilerOptionName::MacroDefine, "DARMOK_STAGE_VERTEX", "1");
            }
            else if(stage == SLANG_STAGE_FRAGMENT)
            {
                addStringOption(slang::CompilerOptionName::MacroDefine, "DARMOK_STAGE_FRAGMENT", "1");
            }

            return options;
        }

        static expected<void, std::string> updateVarying(protobuf::Varying& varying, slang::EntryPointReflection& entryPoint, SlangStage stage)
        {
            if(stage == SLANG_STAGE_VERTEX)
            {
                auto result = createVertexLayout(entryPoint);
                if(!result)
                {
                    return unexpected<std::string>{"failed to create vertex layout: " + result.error()};
                }
                *varying.mutable_vertex() = std::move(result).value();
            }
            else if(stage == SLANG_STAGE_FRAGMENT)
            {
                auto result = createFragmentLayout(entryPoint);
                if(!result)
                {
                    return unexpected<std::string>{"failed to create fragment layout: " + result.error()};
                }
                *varying.mutable_fragment() = std::move(result).value();
            }
            return {};
        }
    } // namespace SlangBgfxShaderUtils

    void SlangProgramCompilerConfig::read(const nlohmann::json& json, const ReadConfig& config) noexcept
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
            auto const itr = json.find("includeDirs");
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
        });
    }

    SlangProgramCompilerImpl::SlangProgramCompilerImpl(Slang::ComPtr<slang::IGlobalSession> globalSession, const Config& config) noexcept
        : _globalSession{std::move(globalSession)}, _config{config}, _searchPathStrings(config.includePaths.size()), _searchPathChars(config.includePaths.size())
    {
        std::ranges::transform(config.includePaths,
                               _searchPathStrings.begin(), [](const std::filesystem::path& p)
        {
            return p.string();
        });
        std::ranges::transform(_searchPathStrings,
                               _searchPathChars.begin(), [](const std::string& str)
        {
            return str.c_str();
        });

        _sessionDesc.defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_COLUMN_MAJOR;
        _sessionDesc.searchPaths = _searchPathChars.empty() ? nullptr : _searchPathChars.data();
        _sessionDesc.searchPathCount = _searchPathChars.size();
    }

    expected<SlangProgramCompilerImpl, std::string> SlangProgramCompilerImpl::create(const Config& config) noexcept
    {
        Slang::ComPtr<slang::IGlobalSession> globalSession;
        SlangGlobalSessionDesc const globalDesc = {};
        SLANG_TRY("creating global slang session",
                  slang::createGlobalSession(&globalDesc, globalSession.writeRef()));

        return SlangProgramCompilerImpl{std::move(globalSession), config};
    }

    expected<Slang::ComPtr<slang::ISession>, std::string> SlangProgramCompilerImpl::createSession(bgfx::RendererType::Enum renderer, SlangStage stage, const std::unordered_set<std::string>& defines) noexcept
    {
        using namespace SlangBgfxShaderUtils;
        auto sessionDesc = _sessionDesc;
        std::vector<slang::PreprocessorMacroDesc> macros;

        std::unordered_set<std::string> fdefines;
        std::ranges::transform(defines, std::inserter(fdefines, fdefines.end()), [](const std::string& define)
        {
            return "DARMOK_VARIANT_" + define;
        });
        for(const auto& define : fdefines)
        {
            macros.emplace_back(define.c_str(), "1");
        }
        if(renderer == bgfx::RendererType::Direct3D11 || renderer == bgfx::RendererType::Direct3D12)
        {
            macros.emplace_back("DARMOK_HLSL", "1");
        }
        else if(renderer == bgfx::RendererType::OpenGL || renderer == bgfx::RendererType::OpenGLES)
        {
            macros.emplace_back("DARMOK_GLSL", "1");
        }
        else if(renderer == bgfx::RendererType::Vulkan)
        {
            macros.emplace_back("DARMOK_VULKAN", "1");
        }
        else if(renderer == bgfx::RendererType::Metal)
        {
            macros.emplace_back("DARMOK_METAL", "1");
        }

        sessionDesc.preprocessorMacroCount = macros.size();
        sessionDesc.preprocessorMacros = macros.data();

        auto options = getSessionCompilerOptions(renderer, stage, _config);
        sessionDesc.compilerOptionEntryCount = options.size();
        sessionDesc.compilerOptionEntries = options.data();

        auto const itr = _rendererTargets.find(renderer);
        if(itr == _rendererTargets.end())
        {
            return unexpected{StringUtils::format("unsupported renderer: {}", renderer)};
        }
        auto const target = itr->second;
        slang::TargetDesc targetDesc{.format = target};
        auto const itr2 = _targetProfileMap.find(target);
        if(itr2 != _targetProfileMap.end())
        {
            targetDesc.profile = _globalSession->findProfile(itr2->second.c_str());
        }

        std::vector<slang::TargetDesc> targetDescs{targetDesc};
        sessionDesc.targetCount = targetDescs.size();
        sessionDesc.targets = targetDescs.data();

        Slang::ComPtr<slang::ISession> session;

        SLANG_TRY("creating slang session",
                  _globalSession->createSession(sessionDesc, session.writeRef()));

        return session;
    }

    void SlangProgramCompilerImpl::addLog(const std::string& msg) const noexcept
    {
        if(_config.log)
        {
            *_config.log << msg << "\n";
        }
    };

    expected<Slang::ComPtr<slang::IComponentType>, std::string> SlangProgramCompilerImpl::linkProgram(const Source& src, bgfx::RendererType::Enum /*renderer*/, SlangStage stage, slang::ISession& session) noexcept
    {
        using namespace SlangBgfxShaderUtils;

        auto const path = src.name() + ".slang";
        Slang::ComPtr<slang::IBlob> diagnostics;

        addLog("loading program source...");
        Slang::ComPtr<slang::IModule> const module{session.loadModuleFromSourceString(src.name().c_str(), path.c_str(), src.data().c_str(), diagnostics.writeRef())};
        if(module == nullptr)
        {
            return std::unexpected{getDiagnosticsString(diagnostics)};
        }

        auto const entryPointCount = module->getDefinedEntryPointCount();
        for(SlangInt32 i = 0; i < entryPointCount; i++)
        {
            Slang::ComPtr<slang::IEntryPoint> entryPoint;
            SlangResult result = module->getDefinedEntryPoint(i, entryPoint.writeRef());
            if(SLANG_FAILED(result))
            {
                return unexpected{getDiagnosticsString(diagnostics)};
            }

            auto* layout = entryPoint->getLayout();

            if((layout == nullptr) || layout->getEntryPointCount() == 0)
            {
                return std::unexpected{
                    StringUtils::format("invalid layout for entry point {}", i)};
            }

            const SlangStage entryPointStage =
                layout->getEntryPointByIndex(0)->getStage();

            if(entryPointStage != stage)
            {
                continue;
            }

            std::vector<slang::IComponentType*> components{module, entryPoint};
            Slang::ComPtr<slang::IComponentType> composite;
            result =
                session.createCompositeComponentType(components.data(), components.size(), composite.writeRef(), diagnostics.writeRef());
            if(SLANG_FAILED(result))
            {
                return std::unexpected{getDiagnosticsString(diagnostics)};
            }

            addLog(StringUtils::format("linking program for entry point {} stage {}...", i, stage));

            Slang::ComPtr<slang::IComponentType> program;
            result = composite->link(
                program.writeRef(),
                diagnostics.writeRef());

            if(SLANG_FAILED(result))
            {
                return std::unexpected{getDiagnosticsString(diagnostics)};
            }
            return program;
        }

        return std::unexpected{StringUtils::format("could not find entry point for stage {}...", stage)};
    }

    expected<void, std::string> SlangProgramCompilerImpl::compileProgram(const Source& src, protobuf::Program& progDef, bgfx::RendererType::Enum renderer, const std::unordered_set<std::string>& defines) noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            using namespace SlangBgfxShaderUtils;

            if(_config.log)
            {
                addLog(StringUtils::format("compiling for {} with defines {}...", renderer, StringUtils::join(", ", defines)));
            }

            auto const itr = _rendererTargets.find(renderer);
            if(itr == _rendererTargets.end())
            {
                return unexpected{StringUtils::format("unsupported renderer: {}", renderer)};
            }
            auto const target = itr->second;

            std::vector<SlangStage> const stages{SLANG_STAGE_VERTEX, SLANG_STAGE_FRAGMENT};
            auto& rendererProg = ProgramDefinitionWrapper{progDef}.getRendererProgram(renderer);
            Slang::ComPtr<slang::IBlob> diagnostics;

            for(auto const stage : stages)
            {
                auto sessionResult = createSession(renderer, stage, defines);
                if(!sessionResult)
                {
                    return unexpected{StringUtils::format("failed to create session for stage {}: {}", stage, sessionResult.error())};
                }
                auto session = sessionResult.value();
                auto linkResult = linkProgram(src, renderer, stage, *session);
                if(!linkResult)
                {
                    return unexpected{StringUtils::format("failed to link program for stage {}: {}", stage, linkResult.error())};
                }
                auto linkedProgram = std::move(linkResult).value();
                auto* layout = linkedProgram->getLayout(0, diagnostics.writeRef());
                if(layout == nullptr)
                {
                    return unexpected{
                        StringUtils::format("failed to get linked program layout: {}",
                                            getDiagnosticsString(diagnostics))};
                }
                if(layout->getEntryPointCount() != 1)
                {
                    return unexpected{
                        StringUtils::format("expected one entry point, got {}",
                                            layout->getEntryPointCount())};
                }

                auto* entryPoint = layout->getEntryPointByIndex(0);
                auto varyingResult = updateVarying(*progDef.mutable_varying(), *entryPoint, stage);
                if(!varyingResult)
                {
                    return unexpected{StringUtils::format("failed to update varying: {}", varyingResult.error())};
                }
                auto shaderResult = updateShader(rendererProg, *linkedProgram, stage, renderer, defines);
                if(!shaderResult)
                {
                    return unexpected{StringUtils::format("failed to update {} shader: {}", stage, shaderResult.error())};
                }
            }
            return {};
        });
    }

    expected<protobuf::Program, std::string> SlangProgramCompilerImpl::operator()(const Source& src) noexcept
    {
        using namespace SlangBgfxShaderUtils;

        ShaderParser::Defines defines;
        {
            ShaderParser const shaderParser{_config.includePaths};
            std::istringstream in{src.data()};
            shaderParser.getDefines(in, defines);
        }

        protobuf::Program programDef;
        programDef.set_name(src.name());
        ProgramDefinitionWrapper const progWrap{programDef};

        for(auto const& defineComb : CollectionUtils::combinations(defines))
        {
            for(const auto& [renderer, target] : _rendererTargets)
            {
                auto const itr = std::ranges::find(_supportedTargets, target);
                if(itr == _supportedTargets.end())
                {
                    continue;
                }
                auto result = compileProgram(src, programDef, renderer, defineComb);
                if(!result)
                {
                    return unexpected{StringUtils::format("failed to compile for renderer {}: {}", renderer, result.error())};
                }
            }
        }

        return programDef;
    }

    SlangProgramCompiler::SlangProgramCompiler(Config config) noexcept
        : _config{std::move(config)}
    {
    }

    SlangProgramCompiler::~SlangProgramCompiler() noexcept = default;

    expected<protobuf::Program, std::string> SlangProgramCompiler::operator()(const Source& src) noexcept
    {
        if(!_impl)
        {
            auto result = SlangProgramCompilerImpl::create(_config);
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            _impl = std::make_unique<SlangProgramCompilerImpl>(*std::move(result));
        }
        return (*_impl)(src);
    }

    void SlangProgramFileImporterImpl::addIncludePath(const std::filesystem::path& path) noexcept
    {
        _defaultConfig.includePaths.insert(path);
    }

    void SlangProgramFileImporterImpl::setIncludeDebugInfo(bool debug) noexcept
    {
        _defaultConfig.includeDebugInfo = debug;
    }

    void SlangProgramFileImporterImpl::setOptimizationLevel(int level) noexcept
    {
        _defaultConfig.optimizationLevel = level;
    }

    expected<void, std::string> SlangProgramFileImporterImpl::init(OptionalRef<std::ostream> log) noexcept
    {
        _defaultConfig.log = log;
        return {};
    }

    expected<SlangProgramFileImporterImpl::Effect, std::string> SlangProgramFileImporterImpl::prepare(const Input& input) noexcept
    {
        return catchExceptions([&] -> expected<SlangProgramFileImporterImpl::Effect, std::string>
        {
            Effect effect;
            if(input.config.is_null())
            {
                auto const filename = input.path.filename().string();
                auto const pos = filename.find('.');
                if(pos == std::string::npos)
                {
                    return effect;
                }
                auto const ext = filename.substr(pos);
                if(ext != ".slang")
                {
                    return effect;
                }
            }
            if(std::filesystem::is_directory(input.path))
            {
                return effect;
            }

            if(!std::filesystem::exists(input.path))
            {
                return unexpected{StringUtils::format("file does not exist: {}", input.path.string())};
            }

            _config = _defaultConfig;
            SlangProgramCompilerConfig::ReadConfig const readConfig{
                .rootPath = input.basePath,
                .basePath = input.basePath / input.getRelativePath().parent_path(),
            };

            _config->read(input.dirConfig, readConfig);
            _config->read(input.config, readConfig);

            _src.emplace();
            _src->set_name(input.getRelativePath().stem().string());
            auto readResult = StreamUtils::readString(input.path);
            if(!readResult)
            {
                return unexpected{std::move(readResult).error()};
            }
            _src->set_data(std::move(readResult).value());

            effect.outputs.emplace_back(input.getOutputPath(protobuf::getExtension()), true);

            ShaderParser const parser{_config ? _config->includePaths : ShaderParser::IncludePaths{}};
            {
                std::istringstream in{_src->data()};
                parser.getDependencies(in, effect.dependencies);
            }

            return effect;
        });
    }

    expected<void, std::string> SlangProgramFileImporterImpl::operator()(const Input& input, ImportConfig& config) noexcept
    {
        if(!_src || !_config)
        {
            return {};
        }

        SlangProgramCompiler compiler{*_config};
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

    const std::string& SlangProgramFileImporterImpl::getName() const noexcept
    {
        static const std::string name{"slang"};
        return name;
    }

    SlangProgramFileImporter::SlangProgramFileImporter() noexcept
        : _impl{std::make_unique<SlangProgramFileImporterImpl>()}
    {
    }

    SlangProgramFileImporter::~SlangProgramFileImporter() noexcept = default;

    const std::string& SlangProgramFileImporter::getName() const noexcept
    {
        return _impl->getName();
    }

    SlangProgramFileImporter& SlangProgramFileImporter::addIncludePath(const std::filesystem::path& path) noexcept
    {
        _impl->addIncludePath(path);
        return *this;
    }

    SlangProgramFileImporter& SlangProgramFileImporter::setIncludeDebugInfo(bool debug) noexcept
    {
        _impl->setIncludeDebugInfo(debug);
        return *this;
    }

    SlangProgramFileImporter& SlangProgramFileImporter::setOptimizationLevel(int level) noexcept
    {
        _impl->setOptimizationLevel(level);
        return *this;
    }

    expected<void, std::string> SlangProgramFileImporter::init(OptionalRef<std::ostream> log) noexcept
    {
        return _impl->init(log);
    }

    Task<expected<SlangProgramFileImporter::Effect, std::string>> SlangProgramFileImporter::prepare(std::stop_token /*stop*/, const Input& input) noexcept
    {
        co_return _impl->prepare(input);
    }

    Task<expected<void, std::string>> SlangProgramFileImporter::run(std::stop_token /*stop*/, const Input& input, Config& config) noexcept
    {
        co_return (*_impl)(input, config);
    }
} // namespace darmok
