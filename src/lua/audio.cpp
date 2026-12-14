#include "lua/audio.hpp"
#include "lua/glm.hpp"
#include "lua/utils.hpp"
#include <darmok/audio.hpp>
#include <darmok/audio_fwd.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>

namespace darmok
{
    void LuaAudioSystem::play1(AudioSystem& audio, const std::shared_ptr<Sound>& sound)
    {
        LuaUtils::unwrapExpected(audio.play(sound));
    }

    void LuaAudioSystem::play2(AudioSystem& audio, const std::shared_ptr<Sound>& sound, const LuaTableArg<glm::vec3>& pos)
    {
        LuaUtils::unwrapExpected(audio.play(sound, pos));
    }

    void LuaAudioSystem::play3(AudioSystem& audio, const std::shared_ptr<Music>& music)
    {
        LuaUtils::unwrapExpected(audio.play(music));
    }

    float LuaAudioSystem::getSoundVolume(const AudioSystem& audio)
    {
        return audio.getVolume(AudioGroup::Sound);
    }

    void LuaAudioSystem::setSoundVolume(AudioSystem& audio, float v)
    {
        return audio.setVolume(AudioGroup::Sound, v);
    }

    float LuaAudioSystem::getMusicVolume(const AudioSystem& audio)
    {
        return audio.getVolume(AudioGroup::Music);
    }

    void LuaAudioSystem::setMusicVolume(AudioSystem& audio, float v)
    {
        return audio.setVolume(AudioGroup::Music, v);
    }

    bool LuaAudioSystem::getMusicPlaying(const AudioSystem& audio)
    {
        return audio.getMusicState() == MusicState::Playing;
    }

    bool LuaAudioSystem::getMusicStopped(const AudioSystem& audio)
    {
        return audio.getMusicState() == MusicState::Stopped;
    }

    bool LuaAudioSystem::getMusicPaused(const AudioSystem& audio)
    {
        return audio.getMusicState() == MusicState::Paused;
    }

    void LuaAudioSystem::stopMusic(AudioSystem& audio)
    {
        audio.stopMusic();
    }

    void LuaAudioSystem::pauseMusic(AudioSystem& audio)
    {
        LuaUtils::unwrapExpected(audio.pauseMusic());
    }

    void LuaAudioSystem::bind(lua_State* L)
    {
        LuaUtils::newEnum<MusicState>(L, "MusicState");

        luabridge::getGlobalNamespace(L).beginClass<Sound>("Sound", luaClassOptions);
        luabridge::getGlobalNamespace(L).beginClass<Music>("Music", luaClassOptions);

        auto cls = luabridge::getGlobalNamespace(L).beginClass<AudioSystem>("AudioSystem", luaClassOptions);
        luaAdd(cls, "play", &LuaAudioSystem::play1, &LuaAudioSystem::play2, &LuaAudioSystem::play3);
        cls.addProperty("sound_volume", &LuaAudioSystem::getSoundVolume, &LuaAudioSystem::setSoundVolume);
        cls.addProperty("music_volume", &LuaAudioSystem::getMusicVolume, &LuaAudioSystem::setMusicVolume);
        luaAdd(cls, "stop_music", &LuaAudioSystem::stopMusic);
        luaAdd(cls, "pause_music", &LuaAudioSystem::pauseMusic);
        cls.addProperty("music_state", &AudioSystem::getMusicState);
        cls.addProperty("music_paused", &LuaAudioSystem::getMusicPaused);
        cls.addProperty("music_playing", &LuaAudioSystem::getMusicPlaying);
        cls.addProperty("music_stopped", &LuaAudioSystem::getMusicStopped);
    }
} // namespace darmok
