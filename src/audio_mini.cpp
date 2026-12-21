
#ifdef __APPLE__
#define MA_NO_RUNTIME_LINKING
#endif
#define MINIAUDIO_IMPLEMENTATION

#include <darmok/audio.hpp>
#include <darmok/audio_fwd.hpp>
#include <darmok/audio_mini.hpp>
#include <darmok/data.hpp>
#include <darmok/expected.hpp>
#include <darmok/loader.hpp>
#include <darmok/optional_ref.hpp>

#include "detail/audio_mini.hpp"

#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include <bx/bx.h>
#include <glm/ext/vector_float3.hpp>
#include <miniaudio.h>

namespace darmok
{
    namespace MiniaudioDetail
    {
        static expected<void, std::string> wrapExpected(ma_result result)
        {
            if(result != MA_SUCCESS)
            {
                return unexpected<std::string>{ma_result_description(result)};
            }
            return {};
        }
    }; // namespace MiniaudioDetail

    SoundImpl::SoundImpl(Data data, float duration) noexcept
        : _data{std::move(data)}, _duration{duration}
    {
    }

    expected<SoundImpl, std::string> SoundImpl::create(Data data) noexcept
    {
        auto result = MiniaudioDecoder::create(data);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        auto duration = result->getDuration();
        if(!duration)
        {
            return unexpected{std::move(duration).error()};
        }
        return SoundImpl{std::move(data), *duration};
    }

    float SoundImpl::getDuration() const noexcept
    {
        return _duration;
    }

    DataView SoundImpl::getData() noexcept
    {
        return _data;
    }

    Sound::Sound(std::unique_ptr<SoundImpl> impl) noexcept
        : _impl(std::move(impl))
    {
    }

    Sound::~Sound() noexcept = default;

    float Sound::getDuration() const noexcept
    {
        return _impl->getDuration();
    }

    SoundImpl& Sound::getImpl() noexcept
    {
        return *_impl;
    }

    const SoundImpl& Sound::getImpl() const noexcept
    {
        return *_impl;
    }

    MusicImpl::MusicImpl(Data data, float duration) noexcept
        : _data{std::move(data)}, _duration{duration}
    {
    }

    expected<MusicImpl, std::string> MusicImpl::create(Data data) noexcept
    {
        auto result = MiniaudioDecoder::create(data);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        auto duration = result->getDuration();
        if(!duration)
        {
            return unexpected{std::move(duration).error()};
        }
        return MusicImpl{std::move(data), *duration};
    }

    float MusicImpl::getDuration() const noexcept
    {
        return _duration;
    }

    DataView MusicImpl::getData() noexcept
    {
        return _data;
    }

    Music::Music(std::unique_ptr<MusicImpl> impl) noexcept
        : _impl{std::move(impl)}
    {
    }

    Music::~Music() noexcept = default;

    float Music::getDuration() const noexcept
    {
        return _impl->getDuration();
    }

    MusicImpl& Music::getImpl() noexcept
    {
        return *_impl;
    }

    const MusicImpl& Music::getImpl() const noexcept
    {
        return *_impl;
    }

    MiniaudioSoundLoader::MiniaudioSoundLoader(IDataLoader& dataLoader) noexcept
        : DataDecodingLoader<ISoundLoader>{dataLoader}
    {
    }

    MiniaudioSoundLoader::Result MiniaudioSoundLoader::decode(const std::filesystem::path& /*path*/, Data&& data) noexcept
    {
        auto implResult = SoundImpl::create(std::move(data));
        if(!implResult)
        {
            return unexpected{std::move(implResult).error()};
        }
        auto impl = std::make_unique<SoundImpl>(*std::move(implResult));
        return std::make_shared<Sound>(std::move(impl));
    }

    MiniaudioMusicLoader::MiniaudioMusicLoader(IDataLoader& dataLoader) noexcept
        : DataDecodingLoader<IMusicLoader>{dataLoader}
    {
    }

    MiniaudioMusicLoader::Result MiniaudioMusicLoader::decode(const std::filesystem::path& /*path*/, Data&& data) noexcept
    {
        auto implResult = MusicImpl::create(std::move(data));
        if(!implResult)
        {
            return unexpected{std::move(implResult).error()};
        }
        auto impl = std::make_unique<MusicImpl>(*std::move(implResult));
        return std::make_shared<Music>(std::move(impl));
    }

    expected<MiniaudioDecoder, std::string> MiniaudioDecoder::create(DataView data) noexcept
    {
        auto decoder = std::make_unique<ma_decoder>();
        auto const maResult = ma_decoder_init_memory(data.ptr(), data.size(), nullptr, decoder.get());
        auto initResult = MiniaudioDetail::wrapExpected(maResult);
        if(!initResult)
        {
            return unexpected{std::move(initResult).error()};
        }
        return MiniaudioDecoder{std::move(decoder)};
    }

    MiniaudioDecoder::MiniaudioDecoder(std::unique_ptr<ma_decoder> decoder) noexcept
        : _decoder{std::move(decoder)}
    {
        // ma_decoder_seek_to_pcm_frame(_decoder.get(), 0);
    }

    bool MiniaudioDecoder::uninit() noexcept
    {
        if(_decoder)
        {
            ma_decoder_uninit(_decoder.get());
            _decoder.reset();
            return true;
        }
        return false;
    }

    MiniaudioDecoder::~MiniaudioDecoder() noexcept
    {
        uninit();
    }

    MiniaudioDecoder& MiniaudioDecoder::operator=(MiniaudioDecoder&& other) noexcept
    {
        if(this == &other)
        {
            return *this;
        }
        uninit();
        _decoder = std::move(other)._decoder;
        return *this;
    }

    expected<float, std::string> MiniaudioDecoder::getDuration() const noexcept
    {
        if(!_decoder)
        {
            return unexpected<std::string>{"uninitialized"};
        }
        float len = 0;
        auto const maResult = ma_data_source_get_length_in_seconds(_decoder.get(), &len);
        auto result = MiniaudioDetail::wrapExpected(maResult);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        return len;
    }

    MiniaudioDecoder::operator ma_decoder*() noexcept
    {
        return _decoder.get();
    }

    expected<MiniaudioSoundGroup, std::string> MiniaudioSoundGroup::create(ma_engine& engine, ma_uint32 flags) noexcept
    {
        auto group = std::make_unique<ma_sound_group>();
        auto const maResult = ma_sound_group_init(&engine, flags, nullptr, group.get());
        auto initResult = MiniaudioDetail::wrapExpected(maResult);
        if(!initResult)
        {
            return unexpected{std::move(initResult).error()};
        }
        return MiniaudioSoundGroup{std::move(group)};
    }

    MiniaudioSoundGroup::MiniaudioSoundGroup(std::unique_ptr<ma_sound_group> group) noexcept
        : _group{std::move(group)}
    {
    }

    MiniaudioSoundGroup& MiniaudioSoundGroup::operator=(MiniaudioSoundGroup&& other) noexcept
    {
        if(this == &other)
        {
            return *this;
        }
        uninit();
        _group = std::move(other)._group;
        return *this;
    }

    bool MiniaudioSoundGroup::uninit() noexcept
    {
        if(_group)
        {
            ma_sound_group_uninit(_group.get());
            _group.reset();
            return true;
        }
        return false;
    }

    MiniaudioSoundGroup::~MiniaudioSoundGroup() noexcept
    {
        uninit();
    }

    MiniaudioSoundGroup::operator ma_sound_group*() noexcept
    {
        return _group.get();
    }

    float MiniaudioSoundGroup::getVolume() const noexcept
    {
        if(!_group)
        {
            return 0.0F;
        }
        return ma_sound_group_get_volume(_group.get());
    }

    void MiniaudioSoundGroup::setVolume(float v) noexcept
    {
        if(_group)
        {
            ma_sound_group_set_volume(_group.get(), v);
        }
    }

    expected<MiniaudioSound, std::string> MiniaudioSound::create(DataView data, ma_engine& engine, const OptionalRef<MiniaudioSoundGroup>& group) noexcept
    {
        auto decoderResult = MiniaudioDecoder::create(data);
        if(!decoderResult)
        {
            return unexpected{std::move(decoderResult).error()};
        }
        auto decoder = std::move(*decoderResult);
        auto config = ma_sound_config_init();
        config.pDataSource = decoder;
        if(group)
        {
            config.pInitialAttachment = *group;
        }
        auto sound = std::make_unique<ma_sound>();
        auto const maResult = ma_sound_init_ex(&engine, &config, sound.get());
        auto initResult = MiniaudioDetail::wrapExpected(maResult);
        if(!initResult)
        {
            return unexpected{std::move(initResult).error()};
        }
        return MiniaudioSound{std::move(sound), std::move(decoder)};
    }

    MiniaudioSound::MiniaudioSound(std::unique_ptr<ma_sound> sound, MiniaudioDecoder decoder) noexcept
        : _sound{std::move(sound)}, _decoder{std::move(decoder)}
    {
    }

    MiniaudioSound::~MiniaudioSound() noexcept
    {
        uninit();
    }

    bool MiniaudioSound::uninit() noexcept
    {
        if(_sound)
        {
            ma_sound_uninit(_sound.get());
            _sound.reset();
            return true;
        }
        return false;
    }

    MiniaudioSound& MiniaudioSound::operator=(MiniaudioSound&& other) noexcept
    {
        if(this == &other)
        {
            return *this;
        }
        uninit();
        _sound = std::move(other)._sound;
        _decoder = std::move(other)._decoder;
        return *this;
    }

    bool MiniaudioSound::atEnd() const noexcept
    {
        if(!_sound)
        {
            return true;
        }
        return ma_sound_at_end(_sound.get()) != 0U;
    }

    bool MiniaudioSound::isPlaying() const noexcept
    {
        if(!_sound)
        {
            return false;
        }
        return ma_sound_is_playing(_sound.get()) != 0U;
    }

    void MiniaudioSound::setPosition(const glm::vec3& pos) noexcept
    {
        if(!_sound)
        {
            return;
        }
        ma_sound_set_position(_sound.get(), pos.x, pos.y, pos.z);
    }

    void MiniaudioSound::setLooping(bool v) noexcept
    {
        if(!_sound)
        {
            return;
        }
        ma_sound_set_looping(_sound.get(), static_cast<ma_bool32>(v));
    }

    expected<void, std::string> MiniaudioSound::start() noexcept
    {
        if(!_sound)
        {
            return unexpected<std::string>{"uninitialized"};
        }
        auto const maResult = ma_sound_start(_sound.get());
        return MiniaudioDetail::wrapExpected(maResult);
    }

    expected<void, std::string> MiniaudioSound::stop() noexcept
    {
        if(!_sound)
        {
            return unexpected<std::string>{"uninitialized"};
        }
        auto const maResult = ma_sound_stop(_sound.get());
        return MiniaudioDetail::wrapExpected(maResult);
    }

    AudioSystemImpl::~AudioSystemImpl() noexcept
    {
        shutdown();
    }

    expected<void, std::string> AudioSystemImpl::init(tf::Executor& executor) noexcept
    {
        shutdown();
        _resourceManager = std::make_unique<ma_resource_manager>();
        auto rmConfig = ma_resource_manager_config_init();
        rmConfig.jobThreadCount = 0;
        rmConfig.flags = MA_RESOURCE_MANAGER_FLAG_NON_BLOCKING;
        auto rmResult = MiniaudioDetail::wrapExpected(ma_resource_manager_init(&rmConfig, _resourceManager.get()));
        if(!rmResult)
        {
            _resourceManager.reset();
            return unexpected{std::move(rmResult).error()};
        }
        _jobSystem.emplace();
        _jobSystem->init(executor, *_resourceManager);
        _engine = std::make_unique<ma_engine>();
        auto config = ma_engine_config_init();
        config.pResourceManager = _resourceManager.get();
        auto const maResult = ma_engine_init(&config, _engine.get());
        auto initResult = MiniaudioDetail::wrapExpected(maResult);
        if(!initResult)
        {
            // the engine was not initialized, shutdown must not uninitialize it
            _engine.reset();
            return unexpected{std::move(initResult).error()};
        }
        auto groupResult = MiniaudioSoundGroup::create(*_engine);
        if(!groupResult)
        {
            return unexpected{std::move(groupResult).error()};
        }
        _soundGroup = std::move(*groupResult);
        groupResult = MiniaudioSoundGroup::create(*_engine);
        if(!groupResult)
        {
            return unexpected{std::move(groupResult).error()};
        }
        _musicGroup = std::move(*groupResult);
        return {};
    }

    MiniaudioJobSystemTaskflow::MiniaudioJobSystemTaskflow() noexcept
        : _pendingJobs{0}
    {
    }

    MiniaudioJobSystemTaskflow::~MiniaudioJobSystemTaskflow() noexcept
    {
        shutdown();
    }

    void MiniaudioJobSystemTaskflow::init(tf::Executor& executor, ma_resource_manager& resourceManager) noexcept
    {
        _taskExecutor = executor;
        _resourceManager = resourceManager;
    }

    void MiniaudioJobSystemTaskflow::shutdown() noexcept
    {
        for(auto pending = _pendingJobs.load(); pending > 0; pending = _pendingJobs.load())
        {
            _pendingJobs.wait(pending);
        }
        _taskExecutor.reset();
        _resourceManager.reset();
    }

    void MiniaudioJobSystemTaskflow::update() noexcept
    {
        if(!_taskExecutor || !_resourceManager || _pendingJobs.load() > 0)
        {
            return;
        }
        ++_pendingJobs;
        _taskExecutor->silent_async([this]
        {
            while(ma_resource_manager_process_next_job(&*_resourceManager) == MA_SUCCESS)
            {
            }
            if(--_pendingJobs == 0)
            {
                _pendingJobs.notify_all();
            }
        });
    }

    void AudioSystemImpl::shutdown() noexcept
    {
        if(_jobSystem)
        {
            _jobSystem->shutdown();
            _jobSystem.reset();
        }
        _sounds.clear();
        _music.reset();
        _soundGroup.reset();
        _musicGroup.reset();
        if(_engine)
        {
            ma_engine_uninit(&*_engine);
            _engine.reset();
        }
        if(_resourceManager)
        {
            ma_resource_manager_uninit(_resourceManager.get());
            _resourceManager.reset();
        }
    }

    void AudioSystemImpl::update() noexcept
    {
        if(_jobSystem)
        {
            _jobSystem->update();
        }
        std::erase_if(_sounds, [](auto& elm)
        {
            return elm.miniaudio.atEnd();
        });
    }

    expected<std::reference_wrapper<MiniaudioSound>, std::string> AudioSystemImpl::createMiniaudioSound(const std::shared_ptr<Sound>& sound) noexcept
    {
        if(!_engine)
        {
            return unexpected<std::string>{"engine unitialized"};
        }
        auto* soundGroupPtr = _soundGroup ? &*_soundGroup : nullptr;
        auto result = MiniaudioSound::create(sound->getImpl().getData(), *_engine, soundGroupPtr);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        auto& elm = _sounds.emplace_back(std::move(*result), sound);
        return std::ref(elm.miniaudio);
    }

    expected<void, std::string> AudioSystemImpl::startLastSound() noexcept
    {
        auto result = _sounds.back().miniaudio.start();
        if(!result)
        {
            _sounds.pop_back();
        }
        return result;
    }

    expected<void, std::string> AudioSystemImpl::play(const std::shared_ptr<Sound>& sound) noexcept
    {
        auto result = createMiniaudioSound(sound);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        return startLastSound();
    }

    expected<void, std::string> AudioSystemImpl::play(const std::shared_ptr<Sound>& sound, const glm::vec3& pos) noexcept
    {
        auto result = createMiniaudioSound(sound);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        result->get().setPosition(pos);
        return startLastSound();
    }

    expected<void, std::string> AudioSystemImpl::play(const std::shared_ptr<Music>& music) noexcept
    {
        if(!_engine)
        {
            return unexpected<std::string>{"engine unitialized"};
        }
        auto* musicGroupPtr = _musicGroup ? &*_musicGroup : nullptr;
        auto result = MiniaudioSound::create(music->getImpl().getData(), *_engine, musicGroupPtr);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        result->setLooping(true);
        auto startResult = result->start();
        if(!startResult)
        {
            return unexpected{std::move(startResult).error()};
        }
        _music = {.miniaudio = std::move(*result), .darmok = music};
        return {};
    }

    float AudioSystemImpl::getVolume(AudioGroup group) const noexcept
    {
        switch(group)
        {
        case AudioGroup::Sound:
            if(_soundGroup)
            {
                return _soundGroup->getVolume();
            }
            break;
        case AudioGroup::Music:
            if(_musicGroup)
            {
                return _musicGroup->getVolume();
            }
            break;
        }
        return 0.F;
    }

    void AudioSystemImpl::setVolume(AudioGroup group, float v) noexcept
    {
        switch(group)
        {
        case AudioGroup::Sound:
            if(_soundGroup)
            {
                _soundGroup->setVolume(v);
            }
            break;
        case AudioGroup::Music:
            if(_musicGroup)
            {
                _musicGroup->setVolume(v);
            }
            break;
        }
    }

    void AudioSystemImpl::stopMusic() noexcept
    {
        _music.reset();
    }

    expected<void, std::string> AudioSystemImpl::pauseMusic() noexcept
    {
        if(!_music)
        {
            return unexpected<std::string>{"music not initialized"};
        }
        if(_music->miniaudio.isPlaying())
        {
            auto stopResult = _music->miniaudio.stop();
            if(!stopResult)
            {
                return unexpected{std::move(stopResult).error()};
            }
        }
        else
        {
            auto startResult = _music->miniaudio.start();
            if(!startResult)
            {
                return unexpected{std::move(startResult).error()};
            }
        }

        return {};
    }

    MusicState AudioSystemImpl::getMusicState() const noexcept
    {
        if(!_music)
        {
            return MusicState::Stopped;
        }
        const auto& audio = _music->miniaudio;
        return audio.isPlaying() ? MusicState::Playing : MusicState::Paused;
    }

    AudioSystem::AudioSystem() noexcept
        : _impl(std::make_unique<AudioSystemImpl>())
    {
    }

    AudioSystem::~AudioSystem() noexcept
    {
        // empty on purpose
    }

    const AudioSystemImpl& AudioSystem::getImpl() const noexcept
    {
        return *_impl;
    }

    AudioSystemImpl& AudioSystem::getImpl() noexcept
    {
        return *_impl;
    }

    expected<void, std::string> AudioSystem::play(const std::shared_ptr<Sound>& sound) noexcept
    {
        return _impl->play(sound);
    }

    expected<void, std::string> AudioSystem::play(const std::shared_ptr<Sound>& sound, const glm::vec3& pos) noexcept
    {
        return _impl->play(sound, pos);
    }

    expected<void, std::string> AudioSystem::play(const std::shared_ptr<Music>& music) noexcept
    {
        return _impl->play(music);
    }

    float AudioSystem::getVolume(AudioGroup group) const noexcept
    {
        return _impl->getVolume(group);
    }

    void AudioSystem::setVolume(AudioGroup group, float v) noexcept
    {
        _impl->setVolume(group, v);
    }

    void AudioSystem::stopMusic() noexcept
    {
        return _impl->stopMusic();
    }

    expected<void, std::string> AudioSystem::pauseMusic() noexcept
    {
        return _impl->pauseMusic();
    }

    MusicState AudioSystem::getMusicState() const noexcept
    {
        return _impl->getMusicState();
    }
} // namespace darmok
