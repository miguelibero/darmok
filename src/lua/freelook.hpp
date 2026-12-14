#pragma once

#include "lua/lua.hpp"

namespace darmok
{
    class FreelookController;
    class Camera;
    class Scene;

    namespace protobuf
    {
        class FreelookController;
    }

    class LuaFreelookController final
    {
      public:
        static void bind(lua_State* L);

      private:
        using Definition = protobuf::FreelookController;
        static FreelookController* addSceneComponent1(Scene& scene, Camera& cam);
        static FreelookController* addSceneComponent2(Scene& scene, Camera& cam, const Definition& def);
    };
} // namespace darmok