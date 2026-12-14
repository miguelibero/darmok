#pragma once

#include "lua/lua.hpp"
#include <darmok/optional_ref.hpp>

namespace darmok
{
    class Camera;
    class OcclusionCuller;

    class LuaOcclusionCuller final
    {
      public:
        static void bind(lua_State* L);

      private:
        static OcclusionCuller* addCameraComponent(Camera& cam);
        static OptionalRef<OcclusionCuller>::std_t getCameraComponent(Camera& cam);
    };

    class FrustumCuller;

    class LuaFrustumCuller final
    {
      public:
        static void bind(lua_State* L);

      private:
        static FrustumCuller* addCameraComponent(Camera& cam);
        static OptionalRef<FrustumCuller>::std_t getCameraComponent(Camera& cam);
    };

    class CullingDebugRenderer;

    class LuaCullingDebugRenderer final
    {
      public:
        static void bind(lua_State* L);

      private:
        static CullingDebugRenderer* addCameraComponent1(Camera& cam);
        static CullingDebugRenderer* addCameraComponent2(Camera& cam, Camera& mainCam);
        static OptionalRef<CullingDebugRenderer>::std_t getCameraComponent(Camera& cam);
    };
} // namespace darmok