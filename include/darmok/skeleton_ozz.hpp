#pragma once

#include <bx/bx.h>
#include <darmok/asset_core.hpp>
#include <darmok/export.h>
#include <darmok/skeleton.hpp>
#include <string>

namespace ozz::animation::offline
{
    struct RawSkeleton;
}

namespace darmok
{
    class IDataLoader;

    class DARMOK_EXPORT OzzSkeletonLoader final : public DataDecodingLoader<ISkeletonLoader>
    {
      public:
        OzzSkeletonLoader(IDataLoader& dataLoader) noexcept;
        Result decode(const std::filesystem::path& path, Data&& data) noexcept override;
    };

    class DARMOK_EXPORT OzzSkeletalAnimationLoader final : public DataDecodingLoader<ISkeletalAnimationLoader>
    {
      public:
        OzzSkeletalAnimationLoader(IDataLoader& dataLoader) noexcept;
        Result decode(const std::filesystem::path& path, Data&& data) noexcept override;
    };
} // namespace darmok