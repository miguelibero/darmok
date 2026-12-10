#include "detail/asset.hpp"

#include <bx/allocator.h>
#include <darmok/app.hpp>
#include <darmok/asset.hpp>
#include <darmok/asset_core.hpp>
#include <darmok/asset_pack.hpp>
#include <darmok/audio.hpp>
#include <darmok/data.hpp>
#include <darmok/expected.hpp>
#include <darmok/image.hpp>
#include <darmok/material.hpp>
#include <darmok/mesh_core.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/program.hpp>
#include <darmok/program_core.hpp>
#include <darmok/scene_assimp.hpp>
#include <darmok/scene_serialize.hpp>
#include <darmok/skeleton.hpp>
#include <darmok/skeleton_assimp.hpp>
#include <darmok/slang.hpp>
#include <darmok/task.hpp>
#include <darmok/text.hpp>
#include <darmok/text_freetype.hpp>
#include <darmok/texture.hpp>
#include <darmok/texture_atlas.hpp>
#include <darmok/texture_pbr.hpp>
#include <memory>
#include <ostream>
#include <stop_token>
#include <utility>

namespace darmok
{

    AssetContextImpl::AssetContextImpl(IAssetContext& /*assets*/, Config&& config)
        : _config{std::move(config)}, _imageLoader{getDataLoader(), getAllocator()}, _dataProgDefLoader{getDataLoader()}, _dataTexDefLoader{getDataLoader()}, _imgTexDefLoader{_imageLoader}, _texDefLoader{_imgTexDefLoader, _dataTexDefLoader}, _dataMeshDefLoader{getDataLoader()}, _progLoader{_dataProgDefLoader}, _texLoader{_texDefLoader}, _dataMatDefLoader{getDataLoader()}, _materialLoader{_dataMatDefLoader, _texLoader}, _meshLoader{_dataMeshDefLoader}, _dataArmDefLoader{getDataLoader()}, _armatureLoader{_dataArmDefLoader}, _dataTexAtlasDefLoader{getDataLoader()}, _texPackerDefLoader{getDataLoader(), _texDefLoader}, _texAtlasDefLoader{_texPackerDefLoader, _dataTexAtlasDefLoader}, _texAtlasLoader{{_texPackerDefLoader}, _texLoader}, _texAtlasFontLoader{_texAtlasLoader}, _dataSkelAnimDefLoader{getDataLoader()}

#ifdef DARMOK_ASSIMP
          ,
          _assimpSceneDefLoader{getDataLoader(), getAllocator()}, _sceneDefLoader{_assimpSceneDefLoader, _dataSceneDefLoader}
#else
          ,
          _sceneDefLoader{_dataSceneDefLoader}
#endif
          ,
          _dataSceneDefLoader{getDataLoader()}
#ifdef DARMOK_OZZ
          ,
          _ozzSkeletonLoader{getDataLoader()}, _ozzSkeletalAnimationLoader{getDataLoader()}, _skelLoader{_ozzSkeletonLoader}, _skelAnimLoader{_ozzSkeletalAnimationLoader}
#endif
#ifdef DARMOK_FREETYPE
          ,
          _freetypeFontDefLoader{getDataLoader()}, _freetypeFontLoader{_freetypeFontDefLoader, getAllocator()}, _fontLoader{_freetypeFontLoader, _texAtlasFontLoader}
#else
          ,
          _fontLoader{_texAtlasFontLoader}
#endif
#ifdef DARMOK_MINIAUDIO
          ,
          _miniaudioSoundLoader{getDataLoader()}, _miniaudioMusicLoader{getDataLoader()}
#endif
    {
        _fontLoader.addFront(_texAtlasFontLoader, ".xml");
    }

    bx::AllocatorI& AssetContextImpl::getAllocator() noexcept
    {
        return _config.allocator;
    }

    IDataLoader& AssetContextImpl::getDataLoader() noexcept
    {
        return _config.dataLoader;
    }

    IImageLoader& AssetContextImpl::getImageLoader() noexcept
    {
        return _imageLoader;
    }

    IProgramFromDefinitionLoader& AssetContextImpl::getProgramLoader() noexcept
    {
        return _progLoader;
    }

    ITextureFromDefinitionLoader& AssetContextImpl::getTextureLoader() noexcept
    {
        return _texLoader;
    }

    ITextureAtlasFromDefinitionLoader& AssetContextImpl::getTextureAtlasLoader() noexcept
    {
        return _texAtlasLoader;
    }

    IMaterialFromDefinitionLoader& AssetContextImpl::getMaterialLoader() noexcept
    {
        return _materialLoader;
    }

    IMeshFromDefinitionLoader& AssetContextImpl::getMeshLoader() noexcept
    {
        return _meshLoader;
    }

    IArmatureFromDefinitionLoader& AssetContextImpl::getArmatureLoader() noexcept
    {
        return _armatureLoader;
    }

    IFontLoader& AssetContextImpl::getFontLoader() noexcept
    {
        return _fontLoader;
    }

    ISceneDefinitionLoader& AssetContextImpl::getSceneDefinitionLoader() noexcept
    {
        return _sceneDefLoader;
    }

#ifdef DARMOK_OZZ
    ISkeletonLoader& AssetContextImpl::getSkeletonLoader() noexcept
    {
        return _skelLoader;
    }

    ISkeletalAnimationLoader& AssetContextImpl::getSkeletalAnimationLoader() noexcept
    {
        return _skelAnimLoader;
    }

    ISkeletalAnimatorDefinitionLoader& AssetContextImpl::getSkeletalAnimatorDefinitionLoader() noexcept
    {
        return _dataSkelAnimDefLoader;
    }
#endif

#ifdef DARMOK_MINIAUDIO
    ISoundLoader& AssetContextImpl::getSoundLoader() noexcept
    {
        return _miniaudioSoundLoader;
    }

    IMusicLoader& AssetContextImpl::getMusicLoader() noexcept
    {
        return _miniaudioMusicLoader;
    }
#endif

    void AssetContextImpl::setWorkCallQueue(OptionalRef<ICallQueue> worker) noexcept
    {
        // the loaders that are thread safe read and decode from the worker queue, the ones that create
        // the resources work on the thread of the loading task (see FromDefinitionLoader)
        _imageLoader.setWorkCallQueue(worker);
        _dataProgDefLoader.setWorkCallQueue(worker);
        _dataTexDefLoader.setWorkCallQueue(worker);
        _imgTexDefLoader.setWorkCallQueue(worker);
        _dataMeshDefLoader.setWorkCallQueue(worker);
        _dataMatDefLoader.setWorkCallQueue(worker);
        _dataArmDefLoader.setWorkCallQueue(worker);
        _dataTexAtlasDefLoader.setWorkCallQueue(worker);
        _texPackerDefLoader.setWorkCallQueue(worker);
        _dataSkelAnimDefLoader.setWorkCallQueue(worker);
        _dataSceneDefLoader.setWorkCallQueue(worker);
#ifdef DARMOK_ASSIMP
        _assimpSceneDefLoader.setWorkCallQueue(worker);
#endif
#ifdef DARMOK_OZZ
        _ozzSkeletonLoader.setWorkCallQueue(worker);
        _ozzSkeletalAnimationLoader.setWorkCallQueue(worker);
#endif
#ifdef DARMOK_FREETYPE
        _freetypeFontDefLoader.setWorkCallQueue(worker);
#endif
#ifdef DARMOK_MINIAUDIO
        _miniaudioSoundLoader.setWorkCallQueue(worker);
        _miniaudioMusicLoader.setWorkCallQueue(worker);
#endif
    }

    expected<void, std::string> AssetContextImpl::init(App& app) noexcept
    {
#ifdef DARMOK_FREETYPE
        auto result = _freetypeFontLoader.init(app);
        if(!result)
        {
            return result;
        }
#endif
        return {};
    }

    expected<void, std::string> AssetContextImpl::update() noexcept
    {
        _progLoader.pruneCache();
        _texLoader.pruneCache();
        _meshLoader.pruneCache();
        _texAtlasLoader.pruneCache();
#ifdef DARMOK_FREETYPE
        _freetypeFontLoader.pruneCache();
#endif
        return {};
    }

    expected<void, std::string> AssetContextImpl::shutdown() noexcept
    {
#ifdef DARMOK_FREETYPE
        auto result = _freetypeFontLoader.shutdown();
        if(!result)
        {
            return result;
        }
#endif
        return {};
    }

    AssetContext::AssetContext(Config&& config) noexcept
        : _impl{std::make_unique<AssetContextImpl>(*this, std::move(config))}
    {
    }

    AssetContext::~AssetContext() noexcept = default;

    IDataLoader& AssetContext::getDataLoader() noexcept
    {
        return _impl->getDataLoader();
    }

    IImageLoader& AssetContext::getImageLoader() noexcept
    {
        return _impl->getImageLoader();
    }

    IProgramFromDefinitionLoader& AssetContext::getProgramLoader() noexcept
    {
        return _impl->getProgramLoader();
    }

    ITextureFromDefinitionLoader& AssetContext::getTextureLoader() noexcept
    {
        return _impl->getTextureLoader();
    }

    IMeshFromDefinitionLoader& AssetContext::getMeshLoader() noexcept
    {
        return _impl->getMeshLoader();
    }

    ITextureAtlasFromDefinitionLoader& AssetContext::getTextureAtlasLoader() noexcept
    {
        return _impl->getTextureAtlasLoader();
    }

    IMaterialFromDefinitionLoader& AssetContext::getMaterialLoader() noexcept
    {
        return _impl->getMaterialLoader();
    }

    IArmatureFromDefinitionLoader& AssetContext::getArmatureLoader() noexcept
    {
        return _impl->getArmatureLoader();
    }

    ISceneDefinitionLoader& AssetContext::getSceneDefinitionLoader() noexcept
    {
        return _impl->getSceneDefinitionLoader();
    }

    IFontLoader& AssetContext::getFontLoader() noexcept
    {
        return _impl->getFontLoader();
    }

    ISkeletonLoader& AssetContext::getSkeletonLoader() noexcept
    {
        return _impl->getSkeletonLoader();
    }

    ISkeletalAnimationLoader& AssetContext::getSkeletalAnimationLoader() noexcept
    {
        return _impl->getSkeletalAnimationLoader();
    }

    ISkeletalAnimatorDefinitionLoader& AssetContext::getSkeletalAnimatorDefinitionLoader() noexcept
    {
        return _impl->getSkeletalAnimatorDefinitionLoader();
    }

    ISoundLoader& AssetContext::getSoundLoader() noexcept
    {
        return _impl->getSoundLoader();
    }

    IMusicLoader& AssetContext::getMusicLoader() noexcept
    {
        return _impl->getMusicLoader();
    }

    bx::AllocatorI& AssetContext::getAllocator() noexcept
    {
        return _impl->getAllocator();
    }

    AssetContextImpl& AssetContext::getImpl() noexcept
    {
        return *_impl;
    }

    const AssetContextImpl& AssetContext::getImpl() const noexcept
    {
        return *_impl;
    }

    DarmokAssetFileImporter::DarmokAssetFileImporter(const CommandLineFileImporterConfig& config) noexcept
        : DarmokAssetFileImporter(config.inputPath)
    {
        if(!config.cachePath.empty())
        {
            setCachePath(config.cachePath);
        }
        if(!config.outputPath.empty())
        {
            setOutputPath(config.outputPath);
        }
        if(!config.bgfxShadercPath.empty())
        {
            setBgfxShadercPath(config.bgfxShadercPath);
        }
        for(const auto& path : config.bgfxShaderIncludePaths)
        {
            addBgfxShaderIncludePath(path);
        }
        for(const auto& path : config.slangShaderIncludePaths)
        {
            addSlangShaderIncludePath(path);
        }
    }

    DarmokAssetFileImporter::DarmokAssetFileImporter(const std::filesystem::path& inputPath) noexcept
        : _importer{inputPath}, _progImporter{_importer.addTypeImporter<ProgramFileImporter>()}, _slangImporter{_importer.addTypeImporter<SlangProgramFileImporter>()}
#ifdef DARMOK_ASSIMP
          ,
          _sceneImporter{_importer.addTypeImporter<AssimpSceneFileImporter>(_alloc)}
#endif
    {
#ifdef DARMOK_ASSIMP
        _importer.addTypeImporter<SkeletalAnimatorDefinitionFileImporter>();
        _importer.addTypeImporter<AssimpSkeletonFileImporter>();
        _importer.addTypeImporter<AssimpSkeletalAnimationFileImporter>();
#endif
#ifdef DARMOK_FREETYPE
        _importer.addTypeImporter<FreetypeFontFileImporter>();
#endif
        _importer.addTypeImporter<CopyFileImporter>();
        _importer.addTypeImporter<ImageFileImporter>(_alloc);
        _importer.addTypeImporter<TextureFileImporter>();
        _importer.addTypeImporter<TexturePackerAtlasFileImporter>();
        _importer.addTypeImporter<EnvironmentTextureFileImporter>(_alloc);
    }

    DarmokAssetFileImporter& DarmokAssetFileImporter::setCachePath(const std::filesystem::path& cachePath) noexcept
    {
        _importer.setCachePath(cachePath);
        return *this;
    }

    DarmokAssetFileImporter& DarmokAssetFileImporter::setOutputPath(const std::filesystem::path& outputPath) noexcept
    {
        _importer.setOutputPath(outputPath);
        return *this;
    }

    DarmokAssetFileImporter& DarmokAssetFileImporter::setBgfxShadercPath(const std::filesystem::path& path) noexcept
    {
        _progImporter.setShadercPath(path);
#ifdef DARMOK_ASSIMP
        _sceneImporter.setBgfxShadercPath(path);
#endif
        return *this;
    }

    DarmokAssetFileImporter& DarmokAssetFileImporter::addBgfxShaderIncludePath(const std::filesystem::path& path) noexcept
    {
        _progImporter.addIncludePath(path);
#ifdef DARMOK_ASSIMP
        _sceneImporter.addBgfxShaderIncludePath(path);
#endif
        return *this;
    }

    DarmokAssetFileImporter& DarmokAssetFileImporter::addSlangShaderIncludePath(const std::filesystem::path& path) noexcept
    {
        _slangImporter.addIncludePath(path);
#ifdef DARMOK_ASSIMP
        _sceneImporter.addSlangShaderIncludePath(path);
#endif
        return *this;
    }

    Task<expected<DarmokAssetFileImporter::Paths, std::string>> DarmokAssetFileImporter::getOutputPaths(std::stop_token stop) const noexcept
    {
        return _importer.getOutputPaths(std::move(stop));
    }

    Task<bool> DarmokAssetFileImporter::run(std::stop_token stop, std::ostream& log) const noexcept
    {
        return _importer.run(std::move(stop), log);
    }
} // namespace darmok
