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
        static void bind(sol::state_view& lua) noexcept;

      private:
        static std::shared_ptr<Program> loadProgram(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<Texture> loadTexture(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<TextureAtlas> loadTextureAtlas(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<MeshDefinition> loadMeshDefinition(IAssetContext& assets, const std::string& path);

        static std::shared_ptr<Sound> loadSound(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<Music> loadMusic(IAssetContext& assets, const std::string& path);

        static LuaSceneDefinition loadSceneDefinition(IAssetContext& assets, const std::string& path);

        static std::shared_ptr<Skeleton> loadSkeleton(IAssetContext& assets, const std::string& pathe);
        static std::shared_ptr<SkeletalAnimation> loadSkeletalAnimation(IAssetContext& assets, const std::string& path);
        static std::shared_ptr<SkeletalAnimatorDefinition> loadSkeletalAnimatorDefinition(IAssetContext& assets, const std::string& path);
        static sol::table loadSkeletalAnimations(IAssetContext& assets, const SkeletalAnimatorDefinition& def, sol::this_state ts);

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