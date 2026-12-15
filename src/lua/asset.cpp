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
    expected<std::shared_ptr<Program>, std::string> LuaAssetContext::loadProgram(IAssetContext& assets, const std::string& path)
    {
        return assets.getProgramLoader().load(path);
    }

    expected<std::shared_ptr<Texture>, std::string> LuaAssetContext::loadTexture(IAssetContext& assets, const std::string& path)
    {
        return assets.getTextureLoader().load(path);
    }

    expected<std::shared_ptr<TextureAtlas>, std::string> LuaAssetContext::loadTextureAtlas(IAssetContext& assets, const std::string& path)
    {
        return assets.getTextureAtlasLoader().load(path);
    }

    expected<std::shared_ptr<MeshDefinition>, std::string> LuaAssetContext::loadMeshDefinition(IAssetContext& assets, const std::string& path)
    {
        return assets.getMeshLoader().loadDefinition(path);
    }

    expected<std::shared_ptr<Sound>, std::string> LuaAssetContext::loadSound(IAssetContext& assets, const std::string& path)
    {
        return assets.getSoundLoader().load(path);
    }

    expected<std::shared_ptr<Music>, std::string> LuaAssetContext::loadMusic(IAssetContext& assets, const std::string& path)
    {
        return assets.getMusicLoader().load(path);
    }

    LuaSceneDefinition LuaAssetContext::loadSceneDefinition(IAssetContext& assets, const std::string& path)
    {
        return {LuaUtils::unwrapExpected(assets.getSceneDefinitionLoader().load(path))};
    }

    expected<std::shared_ptr<Skeleton>, std::string> LuaAssetContext::loadSkeleton(IAssetContext& assets, const std::string& path)
    {
        return assets.getSkeletonLoader().load(path);
    }

    expected<std::shared_ptr<SkeletalAnimation>, std::string> LuaAssetContext::loadSkeletalAnimation(IAssetContext& assets, const std::string& path)
    {
        return assets.getSkeletalAnimationLoader().load(path);
    }

    expected<std::shared_ptr<SkeletalAnimatorDefinition>, std::string> LuaAssetContext::loadSkeletalAnimatorDefinition(IAssetContext& assets, const std::string& path)
    {
        return assets.getSkeletalAnimatorDefinitionLoader().load(path);
    }

    LuaRef LuaAssetContext::loadSkeletalAnimations(IAssetContext& assets, const SkeletalAnimatorDefinition& def, lua_State* L)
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
            cls.addFunction("load_program", &LuaAssetContext::loadProgram);
            cls.addFunction("load_texture", &LuaAssetContext::loadTexture);
            cls.addFunction("load_texture_atlas", &LuaAssetContext::loadTextureAtlas);
            cls.addFunction("load_mesh_definition", &LuaAssetContext::loadMeshDefinition);
            cls.addFunction("load_sound", &LuaAssetContext::loadSound);
            cls.addFunction("load_music", &LuaAssetContext::loadMusic);
            cls.addFunction("load_model", &LuaAssetContext::loadSceneDefinition);
            cls.addFunction("load_scene_definition", &LuaAssetContext::loadSceneDefinition);
            cls.addFunction("load_skeleton", &LuaAssetContext::loadSkeleton);
            cls.addFunction("load_skeletal_animation", &LuaAssetContext::loadSkeletalAnimation);
            cls.addFunction("load_skeletal_animator_definition", &LuaAssetContext::loadSkeletalAnimatorDefinition);
            cls.addFunction("load_skeletal_animations", &LuaAssetContext::loadSkeletalAnimations);
            cls.addFunction("load_program_async", &LuaAssetContext::loadProgramAsync);
            cls.addFunction("load_texture_async", &LuaAssetContext::loadTextureAsync);
            cls.addFunction("load_texture_atlas_async", &LuaAssetContext::loadTextureAtlasAsync);
            cls.addFunction("load_sound_async", &LuaAssetContext::loadSoundAsync);
            cls.addFunction("load_music_async", &LuaAssetContext::loadMusicAsync);
            cls.addFunction("load_skeleton_async", &LuaAssetContext::loadSkeletonAsync);
            cls.addFunction("load_skeletal_animation_async", &LuaAssetContext::loadSkeletalAnimationAsync);
        }

        LuaAssetPack::bind(L);

        luabridge::getGlobalNamespace(L).deriveClass<AssetContext, IAssetContext>("AssetContext", luaClassOptions);
    }
} // namespace darmok
