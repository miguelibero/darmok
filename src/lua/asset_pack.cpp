#include "lua/asset_pack.hpp"
#include "lua/utils.hpp"
#include <darmok/asset.hpp>
#include <darmok/asset_pack.hpp>
#include <darmok/stream.hpp>
#include <filesystem>

namespace darmok
{
    void LuaAssetPack::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).deriveClass<AssetPack, IAssetContext>("AssetPack", luaClassOptions);
        cls.addFunction("reload_asset", &LuaAssetPack::reloadAsset);
        cls.addFunction("remove_asset", &LuaAssetPack::removeAsset);
    }

    void LuaAssetPack::reloadAsset(AssetPack& assetPack, const std::string& path)
    {
        auto result = assetPack.reloadAsset(std::filesystem::path{path});
        if(!result)
        {
            throw LuaError{"reloading asset pack asset: " + result.error()};
        }
    }

    void LuaAssetPack::removeAsset(AssetPack& assetPack, const std::string& path)
    {
        auto result = assetPack.removeAsset(std::filesystem::path{path});
        if(!result)
        {
            throw LuaError{"removing asset pack asset: " + result.error()};
        }
    }
} // namespace darmok