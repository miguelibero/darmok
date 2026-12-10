#pragma once

#include <darmok/audio.hpp>

namespace darmok
{
    class IDataLoader;

    class DARMOK_EXPORT MiniaudioSoundLoader final : public DataDecodingLoader<ISoundLoader>
    {
      public:
        MiniaudioSoundLoader(IDataLoader& dataLoader) noexcept;
        Result decode(const std::filesystem::path& path, Data&& data) noexcept override;

      private:
    };

    class DARMOK_EXPORT MiniaudioMusicLoader final : public DataDecodingLoader<IMusicLoader>
    {
      public:
        MiniaudioMusicLoader(IDataLoader& dataLoader) noexcept;
        Result decode(const std::filesystem::path& path, Data&& data) noexcept override;

      private:
    };
} // namespace darmok