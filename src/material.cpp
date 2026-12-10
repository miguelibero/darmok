#include <darmok/app.hpp>
#include <darmok/asset.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/image.hpp>
#include <darmok/light.hpp>
#include <darmok/material.hpp>
#include <darmok/program.hpp>
#include <darmok/string.hpp>
#include <darmok/texture.hpp>
#include <darmok/texture_pbr.hpp>
#include <ranges>

#include <glm/gtc/type_ptr.hpp>

#include "detail/render_samplers.hpp"
#include "generated/textures/albedo_lut.h"
#include "generated/textures/brdf_lut.h"
#include <algorithm>
#include <bgfx/bgfx.h>
#include <bgfx/defines.h>
#include <bx/allocator.h>
#include <cstdint>
#include <darmok/color.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/loader.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/uniform.hpp>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

namespace darmok
{
    ConstMaterialDefinitionWrapper::ConstMaterialDefinitionWrapper(const Definition& def) noexcept
        : _def{def}
    {
    }

    std::optional<std::string> ConstMaterialDefinitionWrapper::getTexturePath(TextureType textureType) noexcept
    {
        const auto& textures = _def.textures();
        auto const itr = std::ranges::find(textures, textureType, &Material::TextureDefinition::type);
        if(itr != textures.end())
        {
            return itr->texture_path();
        }
        return std::nullopt;
    }

    std::optional<std::string> ConstMaterialDefinitionWrapper::getTexturePath(const TextureUniformKey& uniformKey) noexcept
    {
        const auto& textures = _def.textures();
        auto const itr = std::ranges::find_if(textures,
                                              [uniformKey](const Material::TextureDefinition& tex)
                                              {
                                                  return tex.has_uniform() && tex.uniform().SerializeAsString() == uniformKey.SerializeAsString();
                                              });
        if(itr != textures.end())
        {
            return itr->texture_path();
        }
        return std::nullopt;
    }

    MaterialDefinitionWrapper::MaterialDefinitionWrapper(Definition& def) noexcept
        : ConstMaterialDefinitionWrapper(def), _def{def}
    {
    }

    bool MaterialDefinitionWrapper::setTexturePath(MaterialTextures& textures, MaterialTextures::iterator itr, const std::string& texturePath) noexcept
    {
        if(texturePath.empty())
        {
            if(itr != textures.end())
            {
                textures.erase(itr);
                return true;
            }
            return false;
        }
        if(itr->texture_path() != texturePath)
        {
            itr->set_texture_path(texturePath);
            return true;
        }
        return false;
    }

    bool MaterialDefinitionWrapper::setTexturePath(TextureType textureType, const std::string& texturePath) noexcept
    {
        auto& textures = *_def.mutable_textures();
        auto itr = std::ranges::find_if(textures,
                                        [textureType](const Material::TextureDefinition& tex)
                                        {
                                            return tex.has_type() && tex.type() == textureType;
                                        });
        if(itr == textures.end())
        {
            auto* texDef = textures.Add();
            texDef->set_type(textureType);
            itr = textures.end() - 1;
        }
        return setTexturePath(textures, itr, texturePath);
    }

    bool MaterialDefinitionWrapper::setTexturePath(const TextureUniformKey& uniformKey, const std::string& texturePath) noexcept
    {
        auto& textures = *_def.mutable_textures();
        auto itr = std::ranges::find_if(textures,
                                        [uniformKey](const Material::TextureDefinition& tex)
                                        {
                                            return tex.has_uniform() && tex.uniform().SerializeAsString() == uniformKey.SerializeAsString();
                                        });
        if(itr == textures.end())
        {
            auto* texDef = textures.Add();
            *texDef->mutable_uniform() = uniformKey;
            itr = textures.end() - 1;
        }
        return setTexturePath(textures, itr, texturePath);
    }

    Material::Material(std::shared_ptr<Texture> tex, ShadingModel shading) noexcept
        : shadingModel{shading}, textures{{Material::TextureDefinition::BaseColor, tex}}
    {
    }

    Material::Material(const Color& color, ShadingModel shading) noexcept
        : shadingModel{shading}, baseColor{color}
    {
    }

    expected<void, std::string> Material::load(const Definition& def, ITextureLoader& texLoader) noexcept
    {
        return catchExceptions([&]() -> expected<void, std::string>
                               {
        shadingModel = def.shading_model();
        textures.clear();
        textures.reserve(def.textures_size());
        uniformTextures.clear();
        uniformTextures.reserve(def.textures_size());
        for(const auto& defTex : def.textures())
        {
            auto loadResult = texLoader.load(defTex.texture_path());
            if(!loadResult)
            {
                return unexpected{"failed to load texture: " + loadResult.error()};
            }
            auto const tex = loadResult.value();
            if(defTex.has_type())
            {
                textures[defTex.type()] = tex;
            }
            else if(defTex.has_uniform())
            {
                uniformTextures[defTex.uniform()] = tex;
            }
        }

        baseColor = convert<Color>(def.base_color());
        emissiveColor = convert<Color3>(def.emissive_color());
        metallicFactor = def.metallic_factor();
        roughnessFactor = def.roughness_factor();
        normalScale = def.normal_scale();
        occlusionStrength = def.occlusion_strength();
        multipleScattering = def.multiple_scattering();
        whiteFurnanceFactor = def.white_furnance_factor();
        specularColor = convert<Color3>(def.specular_color());
        shininess = def.shininess();
        alphaCutoff = def.alpha_cutoff();
        depthTest = def.depth_test();
        opacityType = def.opacity_type();
        twoSided = def.twosided();
        primitiveType = def.primitive_type();

        uniformValues.clear();
        uniformValues.reserve(def.uniform_values_size());
        for(const auto& [key, defVal] : def.uniform_values())
        {
            uniformValues.emplace(key, defVal);
        }

        return {}; });
    }

    Material::Definition Material::createDefinition() noexcept
    {
        Definition def;
        *def.mutable_base_color() = convert<protobuf::Color>(Colors::white());
        def.set_opacity_type(Material::Definition::Opaque);
        def.set_shininess(32.0F);
        def.set_alpha_cutoff(0.5F);
        def.set_depth_test(Material::Definition::DepthLess);
        return def;
    }

    uint16_t Material::getDepthTestFlag(Definition::DepthTest depthTest) noexcept
    {
        switch(depthTest)
        {
        case Definition::DepthNoTest:
            return 0;
        case Definition::DepthLess:
            return BGFX_STATE_DEPTH_TEST_LESS;
        case Definition::DepthLessEqual:
            return BGFX_STATE_DEPTH_TEST_LEQUAL;
        case Definition::DepthEqual:
            return BGFX_STATE_DEPTH_TEST_EQUAL;
        case Definition::DepthGreaterEqual:
            return BGFX_STATE_DEPTH_TEST_GEQUAL;
        case Definition::DepthGreater:
            return BGFX_STATE_DEPTH_TEST_GREATER;
        case Definition::DepthNotEqual:
            return BGFX_STATE_DEPTH_TEST_NOTEQUAL;
        case Definition::DepthNever:
            return BGFX_STATE_DEPTH_TEST_NEVER;
        case Definition::DepthAlways:
            return BGFX_STATE_DEPTH_TEST_ALWAYS;
        default:
            break;
        }
        return 0;
    }

    uint64_t Material::getRenderState() const noexcept
    {
        uint64_t state = BGFX_STATE_DEFAULT;
        state = (state & ~BGFX_STATE_DEPTH_TEST_MASK) | getDepthTestFlag(depthTest);
        if(twoSided)
        {
            state &= ~BGFX_STATE_CULL_MASK;
        }
        if(primitiveType == Material::Definition::Line)
        {
            state &= ~BGFX_STATE_MSAA;
            state |= BGFX_STATE_PT_LINES;
            state |= BGFX_STATE_LINEAA;
        }
        auto const opa = opacityType;
        // mask materials are cut out in the shader, they stay opaque
        if(opa == Material::Definition::Transparent)
        {
            state |= BGFX_STATE_BLEND_ALPHA;
        }
        else
        {
            state &= ~BGFX_STATE_WRITE_A;
        }
        if(!writeDepth)
        {
            state &= ~BGFX_STATE_WRITE_Z;
        }
        return state;
    }

    void Material::shadowRenderBind(bgfx::Encoder& encoder, OptionalRef<const RenderConfig> optConfig) const noexcept
    {
        std::optional<RenderConfig> defConfig;
        if(!optConfig)
        {
            defConfig = RenderConfig::createDefault();
        }
        const auto& config = optConfig ? *optConfig : *defConfig;
        glm::vec4 hasTextures{0};
        hasTextures.y = opacityType == Material::Definition::Mask ? alphaCutoff : 0.F;
        encoder.setUniform(config.hasTexturesUniform, glm::value_ptr(hasTextures));
    }

    void Material::renderBind(bgfx::Encoder& encoder, OptionalRef<const RenderConfig> optConfig) const noexcept
    {
        std::optional<RenderConfig> defConfig;
        if(!optConfig)
        {
            defConfig = RenderConfig::createDefault();
        }
        const auto& config = optConfig ? *optConfig : *defConfig;
        glm::vec4 hasTextures{0};
        uint8_t maxTextureMips = 0;

        for(const auto& [type, key] : config.textureUniformKeys)
        {
            auto itr = textures.find(type);
            std::shared_ptr<Texture> tex;
            if(itr != textures.end())
            {
                hasTextures.x += 1 << static_cast<int>(type);
                tex = itr->second;
            }
            else
            {
                itr = config.defaultTextures.find(type);
                if(itr != config.defaultTextures.end())
                {
                    tex = itr->second;
                }
                else
                {
                    tex = config.defaultTexture;
                }
            }
            if(tex)
            {
                maxTextureMips = std::max(maxTextureMips, tex->getMipsCount());
                config.uniformHandles.configure(encoder, key, tex->getHandle());
            }
        }

        for(const auto& fixedConfig : config.fixedTextures)
        {
            auto const tex = fixedConfig.texture ? fixedConfig.texture : config.defaultTexture;
            encoder.setTexture(fixedConfig.stage, fixedConfig.uniform, tex->getHandle());
        }
        auto val = Colors::normalize(baseColor);
        encoder.setUniform(config.baseColorUniform, glm::value_ptr(val));
        val = glm::vec4{metallicFactor, roughnessFactor, normalScale, occlusionStrength};
        encoder.setUniform(config.metallicRoughnessNormalOcclusionUniform, glm::value_ptr(val));
        val = glm::vec4{Colors::normalize(emissiveColor), maxTextureMips - 1};
        encoder.setUniform(config.emissiveColorUniform, glm::value_ptr(val));
        val = glm::vec4{multipleScattering ? 1.F : 0.F, whiteFurnanceFactor, 0, 0};
        encoder.setUniform(config.multipleScatteringUniform, glm::value_ptr(val));

        // phong
        val = glm::vec4{Colors::normalize(specularColor), shininess};
        encoder.setUniform(config.specularColorUniform, glm::value_ptr(val));

        hasTextures.y = opacityType == Material::Definition::Mask ? alphaCutoff : 0.F;
        hasTextures.z = shadingModel == Material::Definition::Lit ? 1.F : 0.F;
        encoder.setUniform(config.hasTexturesUniform, glm::value_ptr(hasTextures));
        config.basicUniforms.configure(encoder);
        config.uniformHandles.configure(encoder, uniformValues);
    }

    MaterialRenderConfig MaterialRenderConfig::createDefault(bool pbr) noexcept
    {
        MaterialRenderConfig config;
        config.textureUniformKeys = std::unordered_map<TextureType, TextureUniformKey>{
            {Material::TextureDefinition::BaseColor, Texture::createUniformKey("s_texBaseColor", RenderSamplers::MATERIAL_ALBEDO)},
            {Material::TextureDefinition::MetallicRoughness, Texture::createUniformKey("s_texMetallicRoughness", RenderSamplers::MATERIAL_METALLIC_ROUGHNESS)},
            {Material::TextureDefinition::Normal, Texture::createUniformKey("s_texNormal", RenderSamplers::MATERIAL_NORMAL)},
            {Material::TextureDefinition::Occlusion, Texture::createUniformKey("s_texOcclusion", RenderSamplers::MATERIAL_OCCLUSION)},
            {Material::TextureDefinition::Emissive, Texture::createUniformKey("s_texEmissive", RenderSamplers::MATERIAL_EMISSIVE)},
            {Material::TextureDefinition::Specular, Texture::createUniformKey("s_texSpecular", RenderSamplers::MATERIAL_SPECULAR)},
            {Material::TextureDefinition::EnvironmentIrradiance, Texture::createUniformKey("s_irradiance", RenderSamplers::MATERIAL_ENV_IRRADIANCE)},
            {Material::TextureDefinition::EnvironmentPrefiltered, Texture::createUniformKey("s_prefilteredEnv", RenderSamplers::MATERIAL_ENV_PREFILTERED)},
        };

        if(pbr)
        {
            (void)config.addFixedTexture("s_albedoLut", RenderSamplers::PBR_ALBEDO_LUT, darmok_texture_albedo_lut);
            (void)config.addFixedTexture("s_brdfLut", RenderSamplers::PBR_BRDF_LUT, darmok_texture_brdf_lut);
        }

        (void)config.addDefaultColorCubemap(Material::TextureDefinition::EnvironmentIrradiance, Colors::white());
        (void)config.addDefaultColorCubemap(Material::TextureDefinition::EnvironmentPrefiltered, Colors::white());

        config.baseColorUniform = {"u_baseColorFactor", bgfx::UniformType::Vec4};
        config.specularColorUniform = {"u_specularFactorVec", bgfx::UniformType::Vec4};
        config.metallicRoughnessNormalOcclusionUniform = {"u_metallicRoughnessNormalOcclusionFactor", bgfx::UniformType::Vec4};
        config.emissiveColorUniform = {"u_emissiveFactorVec", bgfx::UniformType::Vec4};
        config.hasTexturesUniform = {"u_hasTextures", bgfx::UniformType::Vec4};
        config.multipleScatteringUniform = {"u_multipleScatteringVec", bgfx::UniformType::Vec4};

        return config;
    }

    expected<std::shared_ptr<Texture>, std::string> MaterialRenderConfig::addDefaultColorCubemap(TextureType type, const Color& color, OptionalRef<bx::AllocatorI> alloc)
    {
        PixelArray3d pixels{6, 1, 1};
        auto const v = Colors::normalize(color);
        for(auto side = 0; side < 6; ++side)
        {
            pixels[side][0][0] = v;
        }

        bx::DefaultAllocator defAlloc;
        Image const img{pixels, alloc ? *alloc : defAlloc};

        auto texResult = Texture::load(img);
        if(!texResult)
        {
            return unexpected{std::move(texResult).error()};
        }
        auto ptr = std::make_shared<Texture>(std::move(texResult).value());
        defaultTextures[type] = ptr;
        return ptr;
    }

    void MaterialRenderConfig::renderBind(bgfx::Encoder& encoder) const noexcept
    {
        glm::vec4 hasTextures{0};
        uint8_t maxTextureMips = 0;

        for(const auto& [type, key] : textureUniformKeys)
        {
            auto const itr = defaultTextures.find(type);
            if(itr == defaultTextures.end())
            {
                continue;
            }
            auto const tex = itr->second;
            maxTextureMips = std::max(maxTextureMips, tex->getMipsCount());
            uniformHandles.configure(encoder, key, tex->getHandle());
        }
        for(const auto& fixedConfig : fixedTextures)
        {
            auto const tex = fixedConfig.texture ? fixedConfig.texture : defaultTexture;
            encoder.setTexture(fixedConfig.stage, fixedConfig.uniform, tex->getHandle());
        }
        auto val = Colors::normalize(Colors::white());
        encoder.setUniform(baseColorUniform, glm::value_ptr(val));
        val = glm::vec4{0};
        encoder.setUniform(metallicRoughnessNormalOcclusionUniform, glm::value_ptr(val));
        val = glm::vec4{Colors::normalize(Colors::white3()), maxTextureMips - 1};
        encoder.setUniform(emissiveColorUniform, glm::value_ptr(val));
        val = glm::vec4{0};
        encoder.setUniform(multipleScatteringUniform, glm::value_ptr(val));
        val = glm::vec4{Colors::normalize(Colors::white3()), 0};
        encoder.setUniform(specularColorUniform, glm::value_ptr(val));
        val = glm::vec4{0};
        encoder.setUniform(hasTexturesUniform, glm::value_ptr(hasTextures));
        basicUniforms.configure(encoder);
    }

    void MaterialRenderConfig::reset() noexcept
    {
        fixedTextures.clear();
        baseColorUniform.reset();
        specularColorUniform.reset();
        metallicRoughnessNormalOcclusionUniform.reset();
        emissiveColorUniform.reset();
        hasTexturesUniform.reset();
        multipleScatteringUniform.reset();
        textureUniformKeys.clear();
        defaultTexture.reset();
        basicUniforms.clear();
        uniformHandles.clear();
    }

    MaterialLoader::MaterialLoader(IMaterialDefinitionLoader& defLoader, ITextureLoader& texLoader) noexcept
        : FromDefinitionLoader<IMaterialFromDefinitionLoader, IMaterialDefinitionLoader>(defLoader), _texLoader{texLoader}
    {
    }

    MaterialLoader::Result MaterialLoader::create(std::shared_ptr<Definition> def) noexcept
    {
        if(!def)
        {
            return unexpected{"null definition pointer"};
        }
        auto mat = std::make_shared<Material>();
        auto result = mat->load(*def, _texLoader);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }

        return mat;
    }

    MaterialAppComponent::MaterialAppComponent(RenderConfig config) noexcept
        : _renderConfig{std::move(config)}
    {
    }

    expected<void, std::string> MaterialAppComponent::init(App& app) noexcept
    {
        return catchExceptions([&]() -> expected<void, std::string>
                               {
        auto texResult = Texture::load(Image{Colors::cyan(), app.getAssets().getAllocator()});
        if(!texResult)
        {
            return unexpected{std::move(texResult).error()};
        }
        _renderConfig->defaultTexture = std::make_shared<Texture>(std::move(texResult).value());
        return {}; });
    }

    expected<void, std::string> MaterialAppComponent::update(float deltaTime) noexcept
    {
        if(_renderConfig)
        {
            _renderConfig->basicUniforms.update(deltaTime);
        }
        return {};
    }

    expected<void, std::string> MaterialAppComponent::shutdown() noexcept
    {
        _renderConfig.reset();
        return {};
    }

    void MaterialAppComponent::renderBind(bgfx::Encoder& encoder, const Material& material) const noexcept
    {
        if(_renderConfig)
        {
            material.renderBind(encoder, *_renderConfig);
        }
    }

    void MaterialAppComponent::shadowRenderBind(bgfx::Encoder& encoder, const Material& material) const noexcept
    {
        if(_renderConfig)
        {
            material.shadowRenderBind(encoder, *_renderConfig);
        }
    }

    expected<void, std::string> MaterialAppComponent::beforeRenderLight(bgfx::Encoder& encoder) const noexcept
    {
        if(_renderConfig)
        {
            _renderConfig->renderBind(encoder);
        }
        return {};
    }
} // namespace darmok
