#pragma once

#include <darmok/audio.hpp>

namespace darmok
{
    class IDataLoader;

    class DARMOK_EXPORT MiniaudioSoundLoader final : public ThreadSafeLoader<ISoundLoader>
    {
    public:
        MiniaudioSoundLoader(IDataLoader& dataLoader) noexcept;
        Result operator()(std::filesystem::path path) noexcept override;
    private:
        IDataLoader& _dataLoader;
    };

    class DARMOK_EXPORT MiniaudioMusicLoader final : public ThreadSafeLoader<IMusicLoader>
    {
    public:
        MiniaudioMusicLoader(IDataLoader& dataLoader) noexcept;
        Result operator()(std::filesystem::path path) noexcept override;
    private:
        IDataLoader& _dataLoader;
    };
}