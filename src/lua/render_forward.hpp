#pragma once

#include "lua/lua.hpp"
#include <darmok/optional_ref.hpp>

namespace darmok
{
    class ForwardRenderer;
    class Camera;

    class LuaForwardRenderer final
    {
      public:
        static void bind(lua_State* L);

      private:
        static ForwardRenderer* addCameraComponent(Camera& cam);
        static OptionalRef<ForwardRenderer>::std_t getCameraComponent(Camera& cam);
    };
} // namespace darmok