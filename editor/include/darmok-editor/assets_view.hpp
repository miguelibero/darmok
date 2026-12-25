#pragma once

#include <darmok/optional_ref.hpp>
#include <darmok/string.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/protobuf/scene.pb.h>
#include <darmok-editor/asset_fwd.hpp>

#include <bx/bx.h>

#include <string>
#include <optional>
#include <filesystem>
#include <unordered_map>

namespace darmok
{
    class ConstSceneDefinitionWrapper;
}

namespace darmok::editor
{
    class BX_NO_VTABLE IEditorAssetsViewDelegate
    {
    public:
        ~IEditorAssetsViewDelegate() = default;
        virtual std::optional<std::filesystem::path> getSelectedAssetPath() const noexcept = 0;
        virtual void onAssetPathSelected(const std::filesystem::path& assetPath) noexcept = 0;
        virtual void onAssetFolderEntered(const std::filesystem::path& assetPath) noexcept = 0;
        virtual expected<void, std::string> deleteAsset(const std::filesystem::path& path, AssetType type) noexcept = 0;
        virtual expected<std::filesystem::path, std::string> changeAssetPath(const std::filesystem::path& oldPath, const std::filesystem::path& newPath) noexcept = 0;
    };

    class EditorAssetsView final
    {
    public:
        using SceneDefinition = protobuf::Scene;
		using Message = google::protobuf::Message;

        static const std::string& getWindowName() noexcept;

        expected<void, std::string> init(const ConstSceneDefinitionWrapper& scene, IEditorAssetsViewDelegate& delegate) noexcept;
        expected<void, std::string> shutdown() noexcept;
        expected<bool, std::string> render() noexcept;
        void focus() noexcept;

        std::optional<std::string> getAssetDragType(uint32_t assetType) const noexcept;
        std::optional<std::string> getAssetTypeName(uint32_t assetType) const noexcept;

        std::filesystem::path getNewAssetPath(const Message& asset) noexcept;

    private:
        OptionalRef<const ConstSceneDefinitionWrapper> _scene;
        OptionalRef<IEditorAssetsViewDelegate> _delegate;
		std::filesystem::path _currentPath;
        std::string _filter;
        std::optional<AssetType> _typeFilter;

        std::unordered_map<uint32_t, std::string> _assetNames;
        std::unordered_map<uint32_t, AssetType> _assetTypes;

		template<typename T>
        void addAsset(std::string name, AssetType type) noexcept
        {
            auto typeId = protobuf::getTypeId<T>();
            _assetNames.emplace(typeId, std::move(name));
            _assetTypes.emplace(typeId, type);
        };

        expected<bool, std::string> drawFolder(const std::filesystem::path& path, bool selected, bool editable) noexcept;
        expected<bool, std::string> drawAsset(const google::protobuf::Any& asset, const std::filesystem::path& path, bool selected) noexcept;
        AssetType getAssetType(const google::protobuf::Any& asset) const noexcept;
    };
    
}
