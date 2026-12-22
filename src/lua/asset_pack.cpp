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
        cls.addFunction("reload_texture", &LuaAssetPack::reloadAsset<Texture>);
        cls.addFunction("remove_texture", &LuaAssetPack::removeAsset<Texture>);
        cls.addFunction("reload_mesh", &LuaAssetPack::reloadAsset<Mesh>);
        cls.addFunction("remove_mesh", &LuaAssetPack::removeAsset<Mesh>);
        cls.addFunction("reload_program", &LuaAssetPack::reloadAsset<Program>);
        cls.addFunction("remove_program", &LuaAssetPack::removeAsset<Program>);
        cls.addFunction("reload_material", &LuaAssetPack::reloadAsset<Material>);
        cls.addFunction("remove_material", &LuaAssetPack::removeAsset<Material>);
        cls.addFunction("reload_armature", &LuaAssetPack::reloadAsset<Armature>);
        cls.addFunction("remove_armature", &LuaAssetPack::removeAsset<Armature>);
    }

    template <typename T>
    void LuaAssetPack::reloadAsset(AssetPack& assetPack, const std::string& path)
    {
        auto result = assetPack.reloadAsset<T>(std::filesystem::path{path});
        if(!result)
        {
            throw LuaError{"reloading asset pack asset: " + result.error()};
        }
    }

    template <typename T>
    void LuaAssetPack::removeAsset(AssetPack& assetPack, const std::string& path)
    {
        if(!assetPack.removeAsset<T>(std::filesystem::path{path}))
        {
            throw LuaError{"removing asset pack asset: \"" + path + "\" not cached"};
        }
    }
} // namespace darmok
