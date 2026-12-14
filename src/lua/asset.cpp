#include "lua/asset.hpp"
#include "lua/asset_pack.hpp"
#include "lua/coroutine.hpp"
#include "lua/material.hpp"
#include "lua/mesh.hpp"
#include "lua/program.hpp"
#include "lua/scene.hpp"
#include "lua/scene_serialize.hpp"
#include "lua/skeleton.hpp"
#include "lua/texture.hpp"
#include "lua/utils.hpp"
#include <darmok/asset.hpp>
#include <darmok/audio.hpp>
#include <darmok/program.hpp>
#include <darmok/scene_assimp.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/shape.hpp>
#include <darmok/skeleton.hpp>
#include <darmok/texture.hpp>
#include <darmok/texture_atlas.hpp>
#include <memory>
#include <string>

namespace darmok
{
    std::shared_ptr<Program> LuaAssetContext::loadProgram(IAssetContext& assets, const std::string& path)
    {
        return LuaUtils::unwrapExpected(assets.getProgramLoader().load(path));
    }

    std::shared_ptr<Texture> LuaAssetContext::loadTexture(IAssetContext& assets, const std::string& path)
    {
        return LuaUtils::unwrapExpected(assets.getTextureLoader().load(path));
    }

    std::shared_ptr<TextureAtlas> LuaAssetContext::loadTextureAtlas(IAssetContext& assets, const std::string& path)
    {
        return LuaUtils::unwrapExpected(assets.getTextureAtlasLoader().load(path));
    }

    std::shared_ptr<MeshDefinition> LuaAssetContext::loadMeshDefinition(IAssetContext& assets, const std::string& path)
    {
        return LuaUtils::unwrapExpected(assets.getMeshLoader().loadDefinition(path));
    }

    std::shared_ptr<Sound> LuaAssetContext::loadSound(IAssetContext& assets, const std::string& path)
    {
        return LuaUtils::unwrapExpected(assets.getSoundLoader().load(path));
    }

    std::shared_ptr<Music> LuaAssetContext::loadMusic(IAssetContext& assets, const std::string& path)
    {
        return LuaUtils::unwrapExpected(assets.getMusicLoader().load(path));
    }

    LuaSceneDefinition LuaAssetContext::loadSceneDefinition(IAssetContext& assets, const std::string& path)
    {
        return {LuaUtils::unwrapExpected(assets.getSceneDefinitionLoader().load(path))};
    }

    std::shared_ptr<Skeleton> LuaAssetContext::loadSkeleton(IAssetContext& assets, const std::string& path)
    {
        return LuaUtils::unwrapExpected(assets.getSkeletonLoader().load(path));
    }

    std::shared_ptr<SkeletalAnimation> LuaAssetContext::loadSkeletalAnimation(IAssetContext& assets, const std::string& path)
    {
        return LuaUtils::unwrapExpected(assets.getSkeletalAnimationLoader().load(path));
    }

    std::shared_ptr<SkeletalAnimatorDefinition> LuaAssetContext::loadSkeletalAnimatorDefinition(IAssetContext& assets, const std::string& path)
    {
        return LuaUtils::unwrapExpected(assets.getSkeletalAnimatorDefinitionLoader().load(path));
    }

    LuaTable LuaAssetContext::loadSkeletalAnimations(IAssetContext& assets, const SkeletalAnimatorDefinition& def, lua_State* L)
    {
        auto t = luabridge::newTable(L);
        auto map = ConstSkeletalAnimatorDefinitionWrapper{def}.loadAnimations(assets.getSkeletalAnimationLoader());
        for(auto& [name, anim] : map)
        {
            t[name] = anim;
        }
        return t;
    }

    std::shared_ptr<ILuaYieldInstruction> LuaAssetContext::loadProgramAsync(IAssetContext& assets, const std::string& path)
    {
        return makeLuaLoadYield(assets.getProgramLoader(), path);
    }

    std::shared_ptr<ILuaYieldInstruction> LuaAssetContext::loadTextureAsync(IAssetContext& assets, const std::string& path)
    {
        return makeLuaLoadYield(assets.getTextureLoader(), path);
    }

    std::shared_ptr<ILuaYieldInstruction> LuaAssetContext::loadTextureAtlasAsync(IAssetContext& assets, const std::string& path)
    {
        return makeLuaLoadYield(assets.getTextureAtlasLoader(), path);
    }

    std::shared_ptr<ILuaYieldInstruction> LuaAssetContext::loadSoundAsync(IAssetContext& assets, const std::string& path)
    {
        return makeLuaLoadYield(assets.getSoundLoader(), path);
    }

    std::shared_ptr<ILuaYieldInstruction> LuaAssetContext::loadMusicAsync(IAssetContext& assets, const std::string& path)
    {
        return makeLuaLoadYield(assets.getMusicLoader(), path);
    }

    std::shared_ptr<ILuaYieldInstruction> LuaAssetContext::loadSkeletonAsync(IAssetContext& assets, const std::string& path)
    {
        return makeLuaLoadYield(assets.getSkeletonLoader(), path);
    }

    std::shared_ptr<ILuaYieldInstruction> LuaAssetContext::loadSkeletalAnimationAsync(IAssetContext& assets, const std::string& path)
    {
        return makeLuaLoadYield(assets.getSkeletalAnimationLoader(), path);
    }

    void LuaAssetContext::bind(lua_State* L)
    {
        LuaProgram::bind(L);
        LuaTexture::bind(L);
        LuaTextureAtlas::bind(L);
        LuaMaterial::bind(L);
        LuaMesh::bind(L);
        LuaSkeleton::bind(L);

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<IAssetContext>("IAssetContext", luaClassOptions);
            luaAdd(cls, "load_program", &LuaAssetContext::loadProgram);
            luaAdd(cls, "load_texture", &LuaAssetContext::loadTexture);
            luaAdd(cls, "load_texture_atlas", &LuaAssetContext::loadTextureAtlas);
            luaAdd(cls, "load_mesh_definition", &LuaAssetContext::loadMeshDefinition);
            luaAdd(cls, "load_sound", &LuaAssetContext::loadSound);
            luaAdd(cls, "load_music", &LuaAssetContext::loadMusic);
            luaAdd(cls, "load_model", &LuaAssetContext::loadSceneDefinition);
            luaAdd(cls, "load_scene_definition", &LuaAssetContext::loadSceneDefinition);
            luaAdd(cls, "load_skeleton", &LuaAssetContext::loadSkeleton);
            luaAdd(cls, "load_skeletal_animation", &LuaAssetContext::loadSkeletalAnimation);
            luaAdd(cls, "load_skeletal_animator_definition", &LuaAssetContext::loadSkeletalAnimatorDefinition);
            luaAdd(cls, "load_skeletal_animations", &LuaAssetContext::loadSkeletalAnimations);
            luaAdd(cls, "load_program_async", &LuaAssetContext::loadProgramAsync);
            luaAdd(cls, "load_texture_async", &LuaAssetContext::loadTextureAsync);
            luaAdd(cls, "load_texture_atlas_async", &LuaAssetContext::loadTextureAtlasAsync);
            luaAdd(cls, "load_sound_async", &LuaAssetContext::loadSoundAsync);
            luaAdd(cls, "load_music_async", &LuaAssetContext::loadMusicAsync);
            luaAdd(cls, "load_skeleton_async", &LuaAssetContext::loadSkeletonAsync);
            luaAdd(cls, "load_skeletal_animation_async", &LuaAssetContext::loadSkeletalAnimationAsync);
        }

        LuaAssetPack::bind(L);

        luabridge::getGlobalNamespace(L).deriveClass<AssetContext, IAssetContext>("AssetContext", luaClassOptions);
    }
} // namespace darmok
