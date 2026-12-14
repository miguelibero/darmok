#include "lua/material.hpp"
#include "lua/glm.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene_serialize.hpp"
#include "lua/utils.hpp"
#include <cstdint>
#include <darmok/color_fwd.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/material.hpp>
#include <darmok/program.hpp>
#include <darmok/protobuf/material.pb.h>
#include <darmok/protobuf/math.pb.h>
#include <darmok/texture.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <string>
#include <utility>

namespace luabridge
{
    template <>
    struct Stack<darmok::protobuf::Material::PrimitiveType> : Enum<darmok::protobuf::Material::PrimitiveType>
    {
    };

    template <>
    struct Stack<darmok::protobuf::Material::OpacityType> : Enum<darmok::protobuf::Material::OpacityType>
    {
    };

    template <>
    struct Stack<darmok::protobuf::Material::ShadingModel> : Enum<darmok::protobuf::Material::ShadingModel>
    {
    };

    template <>
    struct Stack<darmok::protobuf::MaterialTexture::Type> : Enum<darmok::protobuf::MaterialTexture::Type>
    {
    };
} // namespace luabridge

namespace darmok
{
    std::shared_ptr<Material> LuaMaterial::create1(const std::shared_ptr<Texture>& tex)
    {
        auto mat = std::make_shared<Material>();
        mat->textures[Material::TextureDefinition::BaseColor] = tex;
        return mat;
    }

    std::shared_ptr<Material> LuaMaterial::create2(const LuaTableArg<Color>& color)
    {
        auto mat = std::make_shared<Material>();
        mat->baseColor = color;
        return mat;
    }

    void LuaMaterial::setTexture1(Material& mat, const std::shared_ptr<Texture>& tex)
    {
        setTexture2(mat, Material::TextureDefinition::BaseColor, tex);
    }

    void LuaMaterial::setTexture2(Material& mat, MaterialTextureType type, const std::shared_ptr<Texture>& tex)
    {
        mat.textures[type] = tex;
    }

    void LuaMaterial::setTexture3(Material& mat, const std::string& name, uint8_t stage, const std::shared_ptr<Texture>& tex)
    {
        mat.uniformTextures[Texture::createUniformKey(name, stage)] = tex;
    }

    std::shared_ptr<Texture> LuaMaterial::getTexture1(const Material& mat)
    {
        return getTexture2(mat, Material::TextureDefinition::BaseColor);
    }

    std::shared_ptr<Texture> LuaMaterial::getTexture2(const Material& mat, MaterialTextureType type)
    {
        auto const itr = mat.textures.find(type);
        if(itr == mat.textures.end())
        {
            return nullptr;
        }
        return itr->second;
    }

    std::shared_ptr<Texture> LuaMaterial::getTexture3(const Material& mat, const std::string& name, uint8_t stage)
    {
        auto const itr = mat.uniformTextures.find(Texture::createUniformKey(name, stage));
        if(itr == mat.uniformTextures.end())
        {
            return nullptr;
        }
        return itr->second;
    }

    void LuaMaterial::setUniform1(Material& mat, const std::string& name, const LuaTableArg<glm::vec4>& val)
    {
        mat.uniformValues[name] = val;
    }

    void LuaMaterial::setUniform2(Material& mat, const std::string& name, const LuaTableArg<glm::mat4>& val)
    {
        mat.uniformValues[name] = val;
    }

    void LuaMaterial::setUniform3(Material& mat, const std::string& name, const LuaTableArg<glm::mat3>& val)
    {
        mat.uniformValues[name] = val;
    }

    void LuaMaterial::bind(lua_State* L)
    {
        LuaUtils::newEnum<MaterialPrimitiveType>(L, "MaterialPrimitiveType");
        LuaUtils::newEnum<MaterialTextureType>(L, "MaterialTextureType");
        LuaUtils::newEnum<MaterialOpacityType>(L, "MaterialOpacityType");
        LuaUtils::newEnum<MaterialShadingModel>(L, "MaterialShadingModel");

        {
            auto def = luabridge::getGlobalNamespace(L).beginClass<Material::Definition>("MaterialDefinition", luaClassOptions);
            def.addConstructor(luaFactory<Material::Definition>([]
            {
                return Material::createDefinition();
            }));
            luaAdd(def, "get_scene_asset", [](LuaSceneDefinition& scene, const std::string& path)
            {
                return scene.getAsset<Material::Definition>(path);
            });
            LuaProtobufBinding{std::move(def)}
                .protobufProperty<protobuf::MaterialTexture>("textures")
                .protobufProperty<protobuf::UniformValue>("uniform_values")
                .convertProtobufProperty<Color, protobuf::Color>("base_color")
                .convertProtobufProperty<Color3, protobuf::Color3>("emissive_color")
                .convertProtobufProperty<Color3, protobuf::Color3>("specular_color");
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Material>("Material", luaClassOptions);
        cls.addConstructorFrom<std::shared_ptr<Material>>(
            []
        {
            return std::make_shared<Material>();
        },
            &LuaMaterial::create1,
            &LuaMaterial::create2);
        luaAdd(cls, "shading_model", &Material::shadingModel);
        luaAdd(cls, "primitive_type", &Material::primitiveType);
        luaAdd(cls, "set_texture", &LuaMaterial::setTexture1, &LuaMaterial::setTexture2, &LuaMaterial::setTexture3);
        luaAdd(cls, "get_texture", &LuaMaterial::getTexture1, &LuaMaterial::getTexture2, &LuaMaterial::getTexture3);
        luaAdd(cls, "set_uniform", &LuaMaterial::setUniform1, &LuaMaterial::setUniform2, &LuaMaterial::setUniform3);
        luaAdd(cls, "base_color", &Material::baseColor);
        luaAdd(cls, "specular_color", &Material::specularColor);
        luaAdd(cls, "metallic_factor", &Material::metallicFactor);
        luaAdd(cls, "roughness_factor", &Material::roughnessFactor);
        luaAdd(cls, "normal_scale", &Material::normalScale);
        luaAdd(cls, "occlusion_strength", &Material::occlusionStrength);
        luaAdd(cls, "emissive_color", &Material::emissiveColor);
        luaAdd(cls, "two_sided", &Material::twoSided);
        luaAdd(cls, "multiple_scattering", &Material::multipleScattering);
        luaAdd(cls, "alpha_cutoff", &Material::alphaCutoff);
        luaAdd(cls, "white_furnance_factor", &Material::whiteFurnanceFactor);
    }
} // namespace darmok
