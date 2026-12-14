#include "lua/texture.hpp"
#include "lua/glm.hpp"
#include "lua/protobuf.hpp"
#include "lua/utils.hpp"
#include <bgfx/bgfx.h>
#include <bgfx/defines.h>
#include <cstdint>
#include <darmok/anim.hpp>
#include <darmok/convert.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/image.hpp>
#include <darmok/mesh.hpp>
#include <darmok/protobuf/math.pb.h>
#include <darmok/texture.hpp>
#include <darmok/texture_atlas.hpp>
#include <LuaBridge/Vector.h>
#include <glm/ext/vector_uint2.hpp>
#include <memory>
#include <string>
#include <utility>

namespace luabridge
{
    template <>
    struct Stack<darmok::Texture::Type> : Enum<darmok::Texture::Type>
    {
    };

    template <>
    struct Stack<darmok::Texture::Format> : Enum<darmok::Texture::Format>
    {
    };

    template <>
    struct Stack<bgfx::TextureFormat::Enum> : Enum<bgfx::TextureFormat::Enum>
    {
    };
} // namespace luabridge

namespace darmok
{
    static int luaSamplerBorderColor(lua_State* L)
    {
        auto const v = static_cast<uint32_t>(luaL_checkinteger(L, 1));
        lua_pushinteger(L, static_cast<lua_Integer>(BGFX_SAMPLER_BORDER_COLOR(v)));
        return 1;
    }

    void LuaTexture::bind(lua_State* L)
    {
        auto textureFlagTable = luabridge::newTable(L);
        for(const auto& [name, flag] : Texture::getTextureFlags())
        {
            textureFlagTable[name] = flag;
        }
        luabridge::setGlobal(L, textureFlagTable, "TextureFlag");

        auto samplerFlagTable = luabridge::newTable(L);
        for(const auto& [name, flag] : Texture::getSamplerFlags())
        {
            samplerFlagTable[name] = flag;
        }
        samplerFlagTable["BORDER_COLOR"] = static_cast<lua_CFunction>(&luaSamplerBorderColor);
        luabridge::setGlobal(L, samplerFlagTable, "SamplerFlag");

        LuaUtils::newEnum<Texture::Type>(L, "TextureType");
        LuaUtils::newEnum<Texture::Format>(L, "TextureFormat");
        LuaProtobufBinding<Texture::Config>{L, "TextureConfig"}
            .convertProtobufProperty<glm::uvec2, protobuf::Uvec2>("size");

        LuaProtobufBinding<Texture::Source>{L, "TextureSource"};
        LuaProtobufBinding<Texture::Definition>{L, "TextureDefinition"}
            .protobufProperty<Texture::Config>("config");

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Texture>("Texture", luaClassOptions);
        cls.addConstructorFrom<std::shared_ptr<Texture>>(
            [](const Image& img)
        {
            auto tex = LuaUtils::unwrapExpected(Texture::load(img));
            return std::make_shared<Texture>(std::move(tex));
        },
            [](const Image& img, uint64_t flags)
        {
            auto tex = LuaUtils::unwrapExpected(Texture::load(img, flags));
            return std::make_shared<Texture>(std::move(tex));
        },
            [](const Texture::Config& config)
        {
            auto tex = LuaUtils::unwrapExpected(Texture::load(config));
            return std::make_shared<Texture>(std::move(tex));
        },
            [](const Texture::Config& config, uint64_t flags)
        {
            auto tex = LuaUtils::unwrapExpected(Texture::load(config, flags));
            return std::make_shared<Texture>(std::move(tex));
        },
            [](const LuaTableArg<glm::uvec2>& size)
        {
            auto tex = LuaUtils::unwrapExpected(Texture::load(createSizeConfig(size)));
            return std::make_shared<Texture>(std::move(tex));
        },
            [](const LuaTableArg<glm::uvec2>& size, uint64_t flags)
        {
            auto tex = LuaUtils::unwrapExpected(Texture::load(createSizeConfig(size), flags));
            return std::make_shared<Texture>(std::move(tex));
        },
            [](const LuaTableArg<glm::uvec2>& size, Texture::Format format)
        {
            auto config = createSizeConfig(size);
            config.set_format(format);
            auto tex = LuaUtils::unwrapExpected(Texture::load(config));
            return std::make_shared<Texture>(std::move(tex));
        },
            [](const LuaTableArg<glm::uvec2>& size, Texture::Format format, uint64_t flags)
        {
            auto config = createSizeConfig(size);
            config.set_format(format);
            auto tex = LuaUtils::unwrapExpected(Texture::load(config, flags));
            return std::make_shared<Texture>(std::move(tex));
        });
        cls.addProperty("type", &Texture::getType);
        cls.addProperty("size", &Texture::getSize);
        cls.addProperty("format", &Texture::getFormat);
        cls.addProperty("layers", &Texture::getLayerCount);
        cls.addProperty("depth", &Texture::getDepth);
        cls.addProperty("mips", &Texture::hasMips);
        // the name can only be written, reading returns nil
        cls.addProperty("name", [](const Texture& /*tex*/) -> std::optional<std::string>
        {
            return std::nullopt;
        }, [](Texture& tex, const std::string& name)
        {
            tex.setName(name);
        });
        cls.addFunction("__tostring", &Texture::toString);
    }

    Texture::Config LuaTexture::createSizeConfig(const LuaTableArg<glm::uvec2>& size)
    {
        Texture::Config config;
        *config.mutable_size() = convert<protobuf::Uvec2>(glm::uvec2(size));
        return config;
    };

    void LuaTextureAtlas::bind(lua_State* L)
    {
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<AnimationFrame>("AnimationFrame", luaClassOptions);
            luaAdd(cls, "mesh", &AnimationFrame::mesh);
            luaAdd(cls, "duration", &AnimationFrame::duration);
        }

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<TextureAtlasMeshConfig>("TextureAtlasMeshConfig", luaClassOptions);
            cls.addConstructor<void()>();
            luaAdd(cls, "scale", &TextureAtlasMeshConfig::scale);
            luaAdd(cls, "offset", &TextureAtlasMeshConfig::offset);
            luaAdd(cls, "color", &TextureAtlasMeshConfig::color);
            luaAdd(cls, "amount", &TextureAtlasMeshConfig::amount);
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<TextureAtlas>("TextureAtlas", luaClassOptions);
        luaAdd(cls, "texture", &TextureAtlas::texture);
        luaAdd(cls, "create_sprite", [](const TextureAtlas& atlas, const std::string& name, const bgfx::VertexLayout& layout)
        {
            return std::shared_ptr<Mesh>{LuaUtils::unwrapExpected(atlas.createSprite(name, layout))};
        }, [](const TextureAtlas& atlas, const std::string& name, const bgfx::VertexLayout& layout, const TextureAtlas::MeshConfig& config)
        {
            return std::shared_ptr<Mesh>{LuaUtils::unwrapExpected(atlas.createSprite(name, layout, config))};
        });
        luaAdd(cls, "create_animation", [](const TextureAtlas& atlas, const bgfx::VertexLayout& layout)
        {
            return atlas.createAnimation(layout);
        }, [](const TextureAtlas& atlas, const bgfx::VertexLayout& layout, const std::string& namePrefix)
        {
            return atlas.createAnimation(layout, namePrefix);
        }, [](const TextureAtlas& atlas, const bgfx::VertexLayout& layout, const std::string& namePrefix, float frameDuration)
        {
            return atlas.createAnimation(layout, namePrefix, frameDuration);
        }, [](const TextureAtlas& atlas, const bgfx::VertexLayout& layout, const std::string& namePrefix, float frameDuration, const TextureAtlas::MeshConfig& config)
        {
            return atlas.createAnimation(layout, namePrefix, frameDuration, config);
        });
    }

} // namespace darmok
