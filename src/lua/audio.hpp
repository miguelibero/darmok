#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include <darmok/audio_fwd.hpp>
#include <darmok/optional_ref.hpp>
#include <memory>

namespace luabridge
{
    template <>
    struct Stack<darmok::MusicState> : Enum<darmok::MusicState>
    {
    };
} // namespace luabridge

namespace darmok
{
    class AudioSystem;
    class Sound;
    class Music;

    class LuaAudioSystem final
    {
      public:
        static void bind(lua_State* L);

      private:
        static void play1(AudioSystem& audio, const std::shared_ptr<Sound>& sound);
        static void play2(AudioSystem& audio, const std::shared_ptr<Sound>& sound, const LuaTableArg<glm::vec3>& pos);
        static void play3(AudioSystem& audio, const std::shared_ptr<Music>& music);

        static float getSoundVolume(const AudioSystem& audio);
        static void setSoundVolume(AudioSystem& audio, float v);

        static float getMusicVolume(const AudioSystem& audio);
        static void setMusicVolume(AudioSystem& audio, float v);

        static bool getMusicPlaying(const AudioSystem& audio);
        static bool getMusicStopped(const AudioSystem& audio);
        static bool getMusicPaused(const AudioSystem& audio);

        static void stopMusic(AudioSystem& audio);
        static void pauseMusic(AudioSystem& audio);
    };
} // namespace darmok