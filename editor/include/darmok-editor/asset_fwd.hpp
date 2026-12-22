#pragma once

#include <darmok/scene_fwd.hpp>

#include <variant>
#include <filesystem>

namespace darmok::editor
{
    using SelectableObject = std::variant<
        EntityId,
        std::filesystem::path // asset path
    >;

    enum class AssetType
    {
        Unknown,
        Folder,
        Program,
        Texture,
        Mesh,
        Material,
        Armature,
        SkeletalAnimator,
        FreetypeFont,
        Scene
    };
}
