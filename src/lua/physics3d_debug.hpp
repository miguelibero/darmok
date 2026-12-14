#pragma once

#ifdef _DEBUG

#include "lua/lua.hpp"
#include <darmok/optional_ref.hpp>
#include <memory>

namespace darmok
{
    class Camera;
    class Program;
} // namespace darmok

namespace darmok::physics3d
{
    class PhysicsDebugRenderer;

    namespace protobuf
    {
        class PhysicsDebugRenderer;
    }

    class LuaPhysicsDebugRenderer final
    {
      public:
        static void bind(lua_State* L);

      private:
        using Definition = protobuf::PhysicsDebugRenderer;

        static expected<std::reference_wrapper<PhysicsDebugRenderer>, std::string> addCameraComponent1(Camera& cam);
        static expected<std::reference_wrapper<PhysicsDebugRenderer>, std::string> addCameraComponent2(Camera& cam, const Definition& def);
        static PhysicsDebugRenderer* getCameraComponent(Camera& cam);
    };
} // namespace darmok::physics3d

#endif