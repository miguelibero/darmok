#include "lua/image.hpp"
#include <darmok/image.hpp>

namespace darmok
{
    void LuaImage::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<Image>("Image", luaClassOptions);
        cls.addProperty("size", &Image::getSize);
        cls.addProperty("depth", &Image::getDepth);
        cls.addProperty("is_cubemap", &Image::isCubeMap);
        cls.addProperty("mip_count", &Image::getMipCount);
        cls.addProperty("layer_count", &Image::getLayerCount);
    }
} // namespace darmok
