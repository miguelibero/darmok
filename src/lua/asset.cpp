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

    sol::table LuaAssetContext::loadSkeletalAnimations(IAssetContext& assets, const SkeletalAnimatorDefinition& def, sol::this_state ts)
    {
        sol::table t = sol::state_view{ts}.create_table();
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

    void LuaAssetContext::bind(sol::state_view& lua) noexcept
    {
        LuaProgram::bind(lua);
        LuaTexture::bind(lua);
        LuaTextureAtlas::bind(lua);
        LuaMaterial::bind(lua);
        LuaMesh::bind(lua);
        LuaSkeleton::bind(lua);

        lua.new_usertype<IAssetContext>("IAssetContext", sol::no_constructor,
                                        "load_program", &LuaAssetContext::loadProgram,
                                        "load_texture", &LuaAssetContext::loadTexture,
                                        "load_texture_atlas", &LuaAssetContext::loadTextureAtlas,
                                        "load_mesh_definition", &LuaAssetContext::loadMeshDefinition,
                                        "load_sound", &LuaAssetContext::loadSound,
                                        "load_music", &LuaAssetContext::loadMusic,
                                        "load_model", &LuaAssetContext::loadSceneDefinition,
                                        "load_scene_definition", &LuaAssetContext::loadSceneDefinition,
                                        "load_skeleton", &LuaAssetContext::loadSkeleton,
                                        "load_skeletal_animation", &LuaAssetContext::loadSkeletalAnimation,
                                        "load_skeletal_animator_definition", &LuaAssetContext::loadSkeletalAnimatorDefinition,
                                        "load_skeletal_animations", &LuaAssetContext::loadSkeletalAnimations,
                                        "load_program_async", &LuaAssetContext::loadProgramAsync,
                                        "load_texture_async", &LuaAssetContext::loadTextureAsync,
                                        "load_texture_atlas_async", &LuaAssetContext::loadTextureAtlasAsync,
                                        "load_sound_async", &LuaAssetContext::loadSoundAsync,
                                        "load_music_async", &LuaAssetContext::loadMusicAsync,
                                        "load_skeleton_async", &LuaAssetContext::loadSkeletonAsync,
                                        "load_skeletal_animation_async", &LuaAssetContext::loadSkeletalAnimationAsync);

        LuaAssetPack::bind(lua);

        lua.new_usertype<AssetContext>(
            "AssetContext", sol::no_constructor,
            sol::base_classes, sol::bases<IAssetContext>());
    }
} // namespace darmok