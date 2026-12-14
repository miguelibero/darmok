#pragma once

#include "lua/lua.hpp"

#include <string>

namespace darmok
{
    class AssetPack;

    class LuaAssetPack final
    {
      public:
        static void bind(lua_State* L);

      private:
        static void reloadAsset(AssetPack& assetPack, const std::string& path);
        static void removeAsset(AssetPack& assetPack, const std::string& path);
    };
} // namespace darmok