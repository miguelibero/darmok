#include <bx/allocator.h>
#include <darmok/asset_pack.hpp>
#include <darmok/audio.hpp>
#include <darmok/expected.hpp>
#include <darmok/material.hpp>
#include <darmok/mesh_core.hpp>
#include <darmok/program.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/skeleton.hpp>
#include <darmok/string.hpp>
#include <darmok/text.hpp>
#include <darmok/texture.hpp>
#include <darmok/texture_atlas.hpp>
#include <filesystem>
#include <format>
#include <string>

namespace darmok
{
    AssetPack::AssetPack(const Definition& def, const AssetPackConfig& config)
        : _def{def}, _alloc{config.fallback ? config.fallback->getAllocator() : _defaultAlloc}, _progDefLoader{def}, _texDefLoader{def}, _meshDefLoader{def}, _matDefLoader{def}, _armDefLoader{def}, _sceneDefLoader{def}

          ,
          _progSrcLoader{def}, _progDefFromSrcLoader{_progSrcLoader, config.programCompilerConfig}, _texSrcLoader{def}, _texDefFromSrcLoader{_texSrcLoader, *_alloc}, _meshSrcLoader{def}, _meshDefFromSrcLoader{_meshSrcLoader}

          ,
          _programLoader{_multiProgramDefLoader}, _textureLoader{_multiTextureDefLoader}, _meshLoader{_multiMeshDefLoader}, _materialLoader{_matDefLoader, _multiTextureLoader}, _armatureLoader{_armDefLoader}, _multiProgramDefLoader{_progDefLoader, _progDefFromSrcLoader}, _multiTextureDefLoader{_texDefLoader, _texDefFromSrcLoader}, _multiMeshDefLoader{_meshDefLoader, _meshDefFromSrcLoader}, _multiProgramLoader{_programLoader}, _multiTextureLoader{_textureLoader}, _multiMeshLoader{_meshLoader}, _multiMaterialLoader{_materialLoader}, _multiArmatureLoader{_armatureLoader}
    {
        if(config.fallback)
        {
            _multiProgramLoader.addBack(config.fallback->getProgramLoader());
            _multiTextureLoader.addBack(config.fallback->getTextureLoader());
            _multiMeshLoader.addBack(config.fallback->getMeshLoader());
            _multiMaterialLoader.addBack(config.fallback->getMaterialLoader());
            _multiArmatureLoader.addBack(config.fallback->getArmatureLoader());
            _multiTexAtlasLoader.addBack(config.fallback->getTextureAtlasLoader());
            _multiFontLoader.addBack(config.fallback->getFontLoader());
            _multiSkelLoader.addBack(config.fallback->getSkeletonLoader());
            _multiSkelAnimLoader.addBack(config.fallback->getSkeletalAnimationLoader());
            _multiSkelAnimDefLoader.addBack(config.fallback->getSkeletalAnimatorDefinitionLoader());
            _multiSoundLoader.addBack(config.fallback->getSoundLoader());
            _multiMusicLoader.addBack(config.fallback->getMusicLoader());
        }
    }

    bx::AllocatorI& AssetPack::getAllocator() noexcept
    {
        return *_alloc;
    }

    IProgramFromDefinitionLoader& AssetPack::getProgramLoader() noexcept
    {
        return _programLoader;
    }

    ITextureFromDefinitionLoader& AssetPack::getTextureLoader() noexcept
    {
        return _textureLoader;
    }

    IMeshFromDefinitionLoader& AssetPack::getMeshLoader() noexcept
    {
        return _meshLoader;
    }

    IMaterialFromDefinitionLoader& AssetPack::getMaterialLoader() noexcept
    {
        return _materialLoader;
    }

    IArmatureFromDefinitionLoader& AssetPack::getArmatureLoader() noexcept
    {
        return _armatureLoader;
    }

    ITextureAtlasFromDefinitionLoader& AssetPack::getTextureAtlasLoader() noexcept
    {
        return _multiTexAtlasLoader;
    }

    ISceneDefinitionLoader& AssetPack::getSceneDefinitionLoader() noexcept
    {
        return _sceneDefLoader;
    }

    IFontLoader& AssetPack::getFontLoader() noexcept
    {
        return _multiFontLoader;
    }

    ISkeletonLoader& AssetPack::getSkeletonLoader() noexcept
    {
        return _multiSkelLoader;
    }

    ISkeletalAnimationLoader& AssetPack::getSkeletalAnimationLoader() noexcept
    {
        return _multiSkelAnimLoader;
    }

    ISkeletalAnimatorDefinitionLoader& AssetPack::getSkeletalAnimatorDefinitionLoader() noexcept
    {
        return _multiSkelAnimDefLoader;
    }

    ISoundLoader& AssetPack::getSoundLoader() noexcept
    {
        return _multiSoundLoader;
    }

    IMusicLoader& AssetPack::getMusicLoader() noexcept
    {
        return _multiMusicLoader;
    }

    namespace AssetPackDetail
    {
        template <typename T, typename E>
        static expected<void, E> expectedVoid(expected<T, E>&& v)
        {
            if(!v)
            {
                return unexpected{std::move(v).error()};
            }
            return {};
        }
    } // namespace AssetPackDetail

    expected<void, std::string> AssetPack::removeAsset(const std::filesystem::path& path)
    {
        const auto& assets = _def->assets();
        auto const itr = assets.find(path.string());
        if(itr == assets.end())
        {
            return unexpected{StringUtils::format("asset pack path \"{}\" not found", path.string())};
        }
        const auto& asset = itr->second;
        auto const typeId = protobuf::getTypeId(asset);
        if(typeId == protobuf::getTypeId<Mesh::Source>())
        {
            _meshDefFromSrcLoader.releaseCache(path);
            _meshLoader.releaseCache(path);
            return {};
        }
        if(typeId == protobuf::getTypeId<Material::Definition>())
        {
            _materialLoader.releaseCache(path);
            return {};
        }
        if(typeId == protobuf::getTypeId<Armature::Definition>())
        {
            _armatureLoader.releaseCache(path);
            return {};
        }
        return unexpected{"type loader not found"};
    }

    expected<void, std::string> AssetPack::reloadAsset(const std::filesystem::path& path)
    {
        const auto& assets = _def->assets();
        auto const itr = assets.find(path.string());
        if(itr == assets.end())
        {
            return unexpected{StringUtils::format("asset pack path \"{}\" not found", path.string())};
        }
        const auto& asset = itr->second;
        auto typeId = protobuf::getTypeId(asset);
        if(typeId == protobuf::getTypeId<Texture::Source>())
        {
            auto result = _texDefFromSrcLoader.forceLoad(path);
            if(!result)
            {
                return unexpected{result.error()};
            }
            typeId = protobuf::getTypeId<Texture::Definition>();
        }
        if(typeId == protobuf::getTypeId<Texture::Definition>())
        {
            return AssetPackDetail::expectedVoid(_textureLoader.forceLoad(path));
        }
        if(typeId == protobuf::getTypeId<Mesh::Source>())
        {
            auto result = _meshDefFromSrcLoader.forceLoad(path);
            if(!result)
            {
                return unexpected{result.error()};
            }
            typeId = protobuf::getTypeId<Mesh::Definition>();
        }
        if(typeId == protobuf::getTypeId<Mesh::Definition>())
        {
            return AssetPackDetail::expectedVoid(_meshLoader.forceLoad(path));
        }
        if(typeId == protobuf::getTypeId<Program::Source>())
        {
            auto result = _progDefFromSrcLoader.forceLoad(path);
            if(!result)
            {
                return unexpected{result.error()};
            }
            typeId = protobuf::getTypeId<Program::Definition>();
        }
        if(typeId == protobuf::getTypeId<Program::Definition>())
        {
            return AssetPackDetail::expectedVoid(_programLoader.forceLoad(path));
        }
        if(typeId == protobuf::getTypeId<Material::Definition>())
        {
            return AssetPackDetail::expectedVoid(_materialLoader.forceLoad(path));
        }
        if(typeId == protobuf::getTypeId<Armature::Definition>())
        {
            return AssetPackDetail::expectedVoid(_armatureLoader.forceLoad(path));
        }
        return {};
    }
} // namespace darmok
