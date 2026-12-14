#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"

namespace darmok
{
    namespace protobuf
    {
        class TextureConfig;
    }

    class LuaTexture final
    {
      public:
        static void bind(lua_State* L);

      private:
        static protobuf::TextureConfig createSizeConfig(const LuaTableArg<glm::uvec2>& size);
    };

    class LuaTextureAtlas final
    {
      public:
        static void bind(lua_State* L);
    };
} // namespace darmok