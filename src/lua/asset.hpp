#pragma once

#include "lua/lua.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace darmok
{
    class IAssetContext;
    class ILuaYieldInstruction;
    class Program;
    class Texture;
    class TextureAtlas;
    class Skeleton;
    class SkeletalAnimation;
    class Sound;
    class Music;
    class LuaSceneDefinition;

    namespace protobuf
    {
        class Scene;
        class SkeletalAnimator;
        class Mesh;
    } // namespace protobuf
    using SkeletalAnimatorDefinition = protobuf::SkeletalAnimator;
    using MeshDefinition = protobuf::Mesh;

    class LuaAssetContext final
    {
      public:
        static void bind(lua_State* L);

      private:
        static expected<std::shared_ptr<Program>, std::string> loadProgram(IAssetContext& assets, const std::string& path);
        static expected<std::shared_ptr<Texture>, std::string> loadTexture(IAssetContext& assets, const std::string& path);
        static expected<std::shared_ptr<TextureAtlas>, std::string> loadTextureAtlas(IAssetContext& assets, const std::string& path);
        static expected<std::shared_ptr<MeshDefinition>, std::string> loadMeshDefinition(IAssetContext& assets, const std::string& path);

        static expected<std::shared_ptr<Sound>, std::string> loadSound(IAssetContext& assets, const std::string& path);
        static expected<std::shared_ptr<Music>, std::string> loadMusic(IAssetContext& assets, const std::string& path);

        static LuaSceneDefinition loadSceneDefinition(IAssetContext& assets, const std::string& path);

        static expected<std::shared_ptr<Skeleton>, std::string> loadSkeleton(IAssetContext& assets, const std::string& pathe);
        static expected<std::shared_ptr<SkeletalAnimation>, std::string> loadSkeletalAnimation(IAssetContext& assets, const std::string& path);
        static expected<std::shared_ptr<SkeletalAnimatorDefinition>, std::string> loadSkeletalAnimatorDefinition(IAssetContext& assets, const std::string& path);
        static LuaRef loadSkeletalAnimations(IAssetContext& assets, const SkeletalAnimatorDefinition& def, lua_State* L);

        // async versions return a yield instruction, use them inside a coroutine:
        // local tex, err = coroutine.yield(assets:load_texture_async(path))
        static std::shared_ptr<ILuaYieldInstruction> loadProgramAsync(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<ILuaYieldInstruction> loadTextureAsync(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<ILuaYieldInstruction> loadTextureAtlasAsync(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<ILuaYieldInstruction> loadSoundAsync(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<ILuaYieldInstruction> loadMusicAsync(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<ILuaYieldInstruction> loadSkeletonAsync(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<ILuaYieldInstruction> loadSkeletalAnimationAsync(IAssetContext& assets, const std::string& path);
    };
} // namespace darmok