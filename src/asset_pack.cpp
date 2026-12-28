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
        : _def{def}, _alloc{config.fallback ? config.fallback->getAllocator() : _defaultAlloc}, _dataLoader{config.fallback ? config.fallback->getDataLoader() : _defaultDataLoader}, _progDefLoader{def}, _texDefLoader{def}, _meshDefLoader{def}, _matDefLoader{def}, _armDefLoader{def}, _sceneDefLoader{def}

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

    IDataLoader& AssetPack::getDataLoader() noexcept
    {
        return *_dataLoader;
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
} // namespace darmok
