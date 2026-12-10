#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include <darmok/audio_fwd.hpp>
#include <memory>

namespace darmok
{
    class AudioSystem;
    class Sound;
    class Music;

    class LuaAudioSystem final
    {
      public:
        static void bind(sol::state_view& lua) noexcept;

      private:
        static void play1(AudioSystem& audio, const std::shared_ptr<Sound>& sound);
        static void play2(AudioSystem& audio, const std::shared_ptr<Sound>& sound, const VarLuaTable<glm::vec3>& pos);
        static void play3(AudioSystem& audio, const std::shared_ptr<Music>& music);

        static float getSoundVolume(const AudioSystem& audio);
        static void setSoundVolume(AudioSystem& audio, float v);

        static float getMusicVolume(const AudioSystem& audio);
        static void setMusicVolume(AudioSystem& audio, float v);

        static bool getMusicPlaying(const AudioSystem& audio) noexcept;
        static bool getMusicStopped(const AudioSystem& audio) noexcept;
        static bool getMusicPaused(const AudioSystem& audio) noexcept;

        static void stopMusic(AudioSystem& audio);
        static void pauseMusic(AudioSystem& audio);
    };
} // namespace darmok