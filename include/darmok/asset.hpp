#pragma once

#include <darmok/asset_core.hpp>
#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/scene_fwd.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <type_traits>

#include <bx/allocator.h>
#include <bx/bx.h>

namespace darmok
{
    class IDataLoader;
    class ISceneDefinitionLoader;
    class IProgramFromDefinitionLoader;
    class IMeshFromDefinitionLoader;
    class ITextureFromDefinitionLoader;
    class ITextureAtlasFromDefinitionLoader;
    class IMaterialFromDefinitionLoader;
    class IArmatureFromDefinitionLoader;
    class IFontLoader;
    class ISkeletonLoader;
    class ISkeletalAnimationLoader;
    class ISkeletalAnimatorDefinitionLoader;
    class ISoundLoader;
    class IMusicLoader;
    class IImageLoader;

    class Program;
    class Texture;
    class Mesh;
    struct Material;
    class Armature;
    struct TextureAtlas;
    class IFont;
    class Skeleton;
    class SkeletalAnimation;
    class SkeletalAnimator;
    class Sound;
    class Music;
    class Scene;

    class DARMOK_EXPORT BX_NO_VTABLE IAssetContext
    {
      public:
        virtual ~IAssetContext() = default;

        [[nodiscard]] virtual IDataLoader& getDataLoader() noexcept = 0;
        [[nodiscard]] virtual bx::AllocatorI& getAllocator() noexcept = 0;
        [[nodiscard]] virtual IProgramFromDefinitionLoader& getProgramLoader() noexcept = 0;
        [[nodiscard]] virtual ITextureFromDefinitionLoader& getTextureLoader() noexcept = 0;
        [[nodiscard]] virtual IMeshFromDefinitionLoader& getMeshLoader() noexcept = 0;
        [[nodiscard]] virtual IMaterialFromDefinitionLoader& getMaterialLoader() noexcept = 0;
        [[nodiscard]] virtual IArmatureFromDefinitionLoader& getArmatureLoader() noexcept = 0;
        [[nodiscard]] virtual ITextureAtlasFromDefinitionLoader& getTextureAtlasLoader() noexcept = 0;
        [[nodiscard]] virtual ISceneDefinitionLoader& getSceneDefinitionLoader() noexcept = 0;
        [[nodiscard]] virtual IFontLoader& getFontLoader() noexcept = 0;
        [[nodiscard]] virtual ISkeletonLoader& getSkeletonLoader() noexcept = 0;
        [[nodiscard]] virtual ISkeletalAnimationLoader& getSkeletalAnimationLoader() noexcept = 0;
        [[nodiscard]] virtual ISkeletalAnimatorDefinitionLoader& getSkeletalAnimatorDefinitionLoader() noexcept = 0;
        [[nodiscard]] virtual ISoundLoader& getSoundLoader() noexcept = 0;
        [[nodiscard]] virtual IMusicLoader& getMusicLoader() noexcept = 0;

        template <typename T>
        [[nodiscard]] auto& getLoader() noexcept
        {
            if constexpr(std::is_same_v<T, Program>)
            {
                return getProgramLoader();
            }
            else if constexpr(std::is_same_v<T, Texture>)
            {
                return getTextureLoader();
            }
            else if constexpr(std::is_same_v<T, Mesh>)
            {
                return getMeshLoader();
            }
            else if constexpr(std::is_same_v<T, Material>)
            {
                return getMaterialLoader();
            }
            else if constexpr(std::is_same_v<T, Armature>)
            {
                return getArmatureLoader();
            }
            else if constexpr(std::is_same_v<T, TextureAtlas>)
            {
                return getTextureAtlasLoader();
            }
            else if constexpr(std::is_same_v<T, IFont>)
            {
                return getFontLoader();
            }
            else if constexpr(std::is_same_v<T, Skeleton>)
            {
                return getSkeletonLoader();
            }
            else if constexpr(std::is_same_v<T, SkeletalAnimation>)
            {
                return getSkeletalAnimationLoader();
            }
            else if constexpr(std::is_same_v<T, SkeletalAnimator>)
            {
                return getSkeletalAnimatorDefinitionLoader();
            }
            else if constexpr(std::is_same_v<T, Sound>)
            {
                return getSoundLoader();
            }
            else if constexpr(std::is_same_v<T, Music>)
            {
                return getMusicLoader();
            }
            else if constexpr(std::is_same_v<T, Scene>)
            {
                return getSceneDefinitionLoader();
            }
            else
            {
                static_assert(!std::is_same_v<T, T>, "no loader for this asset type");
            }
        }

        template <typename T>
        expected<void, std::string> reloadAsset(const std::filesystem::path& path) noexcept
        {
            auto& loader = getLoader<T>();
            if constexpr(requires { loader.reloadCache(path); })
            {
                auto result = loader.reloadCache(path);
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
            }
            return {};
        }

        template <typename T>
        bool removeAsset(const std::filesystem::path& path) noexcept
        {
            auto& loader = getLoader<T>();
            if constexpr(requires { loader.releaseCache(path); })
            {
                return loader.releaseCache(path);
            }
            else
            {
                return false;
            }
        }
    };

    class AssetContextImpl;

    struct AssetContextConfig final
    {
        IDataLoader& dataLoader;
        bx::AllocatorI& allocator;
    };

    class DARMOK_EXPORT AssetContext final : public IAssetContext
    {
      public:
        using Config = AssetContextConfig;
        AssetContext(Config&& config) noexcept;
        ~AssetContext() noexcept override;
        AssetContext(const AssetContext&) = delete;
        AssetContext(AssetContext&&) = delete;
        AssetContext& operator=(const AssetContext&) = delete;
        AssetContext& operator=(AssetContext&&) = delete;

        [[nodiscard]] IDataLoader& getDataLoader() noexcept override;
        [[nodiscard]] IImageLoader& getImageLoader() noexcept;
        [[nodiscard]] bx::AllocatorI& getAllocator() noexcept override;
        [[nodiscard]] IProgramFromDefinitionLoader& getProgramLoader() noexcept override;
        [[nodiscard]] ITextureFromDefinitionLoader& getTextureLoader() noexcept override;
        [[nodiscard]] IMeshFromDefinitionLoader& getMeshLoader() noexcept override;
        [[nodiscard]] IMaterialFromDefinitionLoader& getMaterialLoader() noexcept override;
        [[nodiscard]] IArmatureFromDefinitionLoader& getArmatureLoader() noexcept override;
        [[nodiscard]] ITextureAtlasFromDefinitionLoader& getTextureAtlasLoader() noexcept override;
        [[nodiscard]] ISceneDefinitionLoader& getSceneDefinitionLoader() noexcept override;
        [[nodiscard]] IFontLoader& getFontLoader() noexcept override;
        [[nodiscard]] ISkeletonLoader& getSkeletonLoader() noexcept override;
        [[nodiscard]] ISkeletalAnimationLoader& getSkeletalAnimationLoader() noexcept override;
        [[nodiscard]] ISkeletalAnimatorDefinitionLoader& getSkeletalAnimatorDefinitionLoader() noexcept override;
        [[nodiscard]] ISoundLoader& getSoundLoader() noexcept override;
        [[nodiscard]] IMusicLoader& getMusicLoader() noexcept override;

        [[nodiscard]] AssetContextImpl& getImpl() noexcept;
        [[nodiscard]] const AssetContextImpl& getImpl() const noexcept;

      private:
        std::unique_ptr<AssetContextImpl> _impl;
    };

    class ProgramFileImporter;
    class AssimpSceneFileImporter;

    class DARMOK_EXPORT DarmokAssetFileImporter final
    {
      public:
        using Paths = std::vector<std::filesystem::path>;
        DarmokAssetFileImporter(const CommandLineFileImporterConfig& config) noexcept;
        DarmokAssetFileImporter(const std::filesystem::path& inputPath) noexcept;
        DarmokAssetFileImporter& setCachePath(const std::filesystem::path& cachePath) noexcept;
        DarmokAssetFileImporter& setOutputPath(const std::filesystem::path& outputPath) noexcept;
        DarmokAssetFileImporter& setBgfxShadercPath(const std::filesystem::path& path) noexcept;
        DarmokAssetFileImporter& addBgfxShaderIncludePath(const std::filesystem::path& path) noexcept;
        DarmokAssetFileImporter& addSlangShaderIncludePath(const std::filesystem::path& path) noexcept;
        Task<expected<Paths, std::string>> getOutputPaths(std::stop_token stop) const noexcept;
        Task<bool> run(std::stop_token stop, std::ostream& log) const noexcept;

      private:
        bx::DefaultAllocator _alloc;
        FileImporter _importer;
        ProgramFileImporter& _progImporter;
        SlangProgramFileImporter& _slangImporter;
#ifdef DARMOK_ASSIMP
        AssimpSceneFileImporter& _sceneImporter;
#endif
    };
} // namespace darmok
