#pragma once

#include <darmok/app.hpp>
#include <darmok/color.hpp>
#include <darmok/export.h>
#include <darmok/loader.hpp>
#include <darmok/program.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/protobuf/material.pb.h>
#include <darmok/texture.hpp>
#include <darmok/uniform.hpp>

#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <bgfx/bgfx.h>
#include <bx/bx.h>

namespace darmok
{
    class Texture;
    class Program;
    class App;

    class DARMOK_EXPORT ConstMaterialDefinitionWrapper
    {
      public:
        using Definition = protobuf::Material;
        using TextureType = protobuf::MaterialTexture::Type;
        ConstMaterialDefinitionWrapper(const Definition& def) noexcept;

        std::optional<std::string> getTexturePath(TextureType textureType) noexcept;
        std::optional<std::string> getTexturePath(const TextureUniformKey& uniformKey) noexcept;

      private:
        const Definition& _def;
    };

    class DARMOK_EXPORT MaterialDefinitionWrapper final : public ConstMaterialDefinitionWrapper
    {
      public:
        MaterialDefinitionWrapper(Definition& def) noexcept;

        bool setTexturePath(TextureType textureType, const std::string& texturePath) noexcept;
        bool setTexturePath(const TextureUniformKey& uniformKey, const std::string& texturePath) noexcept;

      private:
        Definition& _def;

        using MaterialTextures = google::protobuf::RepeatedPtrField<darmok::protobuf::MaterialTexture>;
        bool setTexturePath(MaterialTextures& textures, MaterialTextures::iterator itr, const std::string& texturePath) noexcept;
    };

    struct DARMOK_EXPORT MaterialRenderConfig final
    {
        using TextureType = protobuf::MaterialTexture::Type;

        std::unordered_map<TextureType, TextureUniformKey> textureUniformKeys;
        UniformHandleContainer uniformHandles;

        struct FixedTextureConfig
        {
            uint8_t stage;
            UniformHandle uniform;
            std::shared_ptr<Texture> texture;
        };

        std::vector<FixedTextureConfig> fixedTextures;

        UniformHandle baseColorUniform;
        UniformHandle specularColorUniform;
        UniformHandle metallicRoughnessNormalOcclusionUniform;
        UniformHandle emissiveColorUniform;
        UniformHandle hasTexturesUniform;
        UniformHandle multipleScatteringUniform;
        BasicUniforms basicUniforms;
        std::shared_ptr<Texture> defaultTexture;
        std::unordered_map<TextureType, std::shared_ptr<Texture>> defaultTextures;

        MaterialRenderConfig() = default;
        MaterialRenderConfig(const MaterialRenderConfig& other) = delete;
        MaterialRenderConfig& operator=(const MaterialRenderConfig& other) = delete;
        MaterialRenderConfig(MaterialRenderConfig&& other) = default;
        MaterialRenderConfig& operator=(MaterialRenderConfig&& other) = default;

        static MaterialRenderConfig createDefault(bool pbr = false) noexcept;

        expected<std::shared_ptr<Texture>, std::string> addDefaultColorCubemap(TextureType type, const Color& color, OptionalRef<bx::AllocatorI> alloc = {});

        template <typename T>
        expected<std::reference_wrapper<FixedTextureConfig>, std::string> addFixedTexture(const std::string& name, uint8_t stage, const T& mem)
        {
            Texture::Definition def;
            std::shared_ptr<Texture> tex;
            auto readResult = protobuf::readStaticMem<T>(def, mem);
            if(!readResult)
            {
                return unexpected{std::move(readResult).error()};
            }
            auto texResult = Texture::load(def);
            if(!texResult)
            {
                return unexpected{std::move(texResult).error()};
            }
            tex = std::make_shared<Texture>(*std::move(texResult));

            fixedTextures.push_back(FixedTextureConfig{
                .stage = stage,
                .uniform = {name, bgfx::UniformType::Sampler},
                .texture = tex,
            });
            return fixedTextures.back();
        };

        void renderBind(bgfx::Encoder& encoder) const noexcept;

        void reset() noexcept;
    };

    struct DARMOK_EXPORT Material final : public std::enable_shared_from_this<Material>
    {
        using TextureType = protobuf::MaterialTexture::Type;
        using PrimitiveType = protobuf::Material::PrimitiveType;
        using DepthTest = protobuf::Material::DepthTest;
        using OpacityType = protobuf::Material::OpacityType;
        using ShadingModel = protobuf::Material::ShadingModel;
        using Definition = protobuf::Material;
        using TextureDefinition = protobuf::MaterialTexture;
        using RenderConfig = MaterialRenderConfig;

        ShadingModel shadingModel = Definition::Lit;

        UniformValueMap uniformValues;
        UniformTextureMap uniformTextures;

        // PBR
        Color baseColor = Colors::white();
        Color3 emissiveColor = {};

        float metallicFactor = 0.F;
        float roughnessFactor = 0.5F;
        float normalScale = 1.F;
        float occlusionStrength = 0.F;

        bool multipleScattering = false;
        float whiteFurnanceFactor = 0.0F;

        // Phong
        Color3 specularColor = {};
        uint16_t shininess = 32;

        // alpha below this value is discarded when opacityType is Mask
        float alphaCutoff = 0.5F;

        std::unordered_map<TextureType, std::shared_ptr<Texture>> textures;

        DepthTest depthTest = Definition::DepthLessEqual;
        OpacityType opacityType = Definition::Opaque;
        bool twoSided = false;
        PrimitiveType primitiveType = Definition::Triangle;
        bool writeDepth = true;

        Material() = default;
        Material(std::shared_ptr<Texture> tex, ShadingModel shading = Definition::Lit) noexcept;
        Material(const Color& color, ShadingModel shading = Definition::Lit) noexcept;

        expected<void, std::string> load(const Definition& def, ITextureLoader& texLoader) noexcept;

        [[nodiscard]] static Definition createDefinition() noexcept;
        [[nodiscard]] uint64_t getRenderState() const noexcept;
        void renderBind(bgfx::Encoder& encoder, OptionalRef<const RenderConfig> config = nullptr) const noexcept;
        void shadowRenderBind(bgfx::Encoder& encoder, OptionalRef<const RenderConfig> config = nullptr) const noexcept;

        static uint16_t getDepthTestFlag(Definition::DepthTest /*depthTest*/) noexcept;
    };

    class DARMOK_EXPORT MaterialAppComponent : public ITypeAppComponent<MaterialAppComponent>
    {
      public:
        using RenderConfig = MaterialRenderConfig;
        MaterialAppComponent(RenderConfig config = RenderConfig::createDefault()) noexcept;
        expected<void, std::string> init(App& app) noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        void renderBind(bgfx::Encoder& encoder, const Material& material) const noexcept;
        void shadowRenderBind(bgfx::Encoder& encoder, const Material& material) const noexcept;
        expected<void, std::string> beforeRenderLight(bgfx::Encoder& encoder) const noexcept;

      private:
        std::optional<RenderConfig> _renderConfig;
    };

    class DARMOK_EXPORT BX_NO_VTABLE IMaterialDefinitionLoader : public ILoader<Material::Definition>
    {
    };
    class DARMOK_EXPORT BX_NO_VTABLE IMaterialLoader : public ILoader<Material>
    {
    };
    class DARMOK_EXPORT BX_NO_VTABLE IMaterialFromDefinitionLoader : public IFromDefinitionLoader<IMaterialLoader, Material::Definition>
    {
    };

    class DARMOK_EXPORT MaterialLoader final : public FromDefinitionLoader<IMaterialFromDefinitionLoader, IMaterialDefinitionLoader>
    {
      public:
        MaterialLoader(IMaterialDefinitionLoader& defLoader, ITextureLoader& texLoader) noexcept;

      private:
        Result create(std::shared_ptr<Definition> def) noexcept override;
        ITextureLoader& _texLoader;
    };

    using DataMaterialDefinitionLoader = DataProtobufLoader<IMaterialDefinitionLoader>;
} // namespace darmok
