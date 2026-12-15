#include "lua/utils.hpp"
#include <darmok/input.hpp>
#include <darmok/optional_ref.hpp>
#include <entt/core/type_info.hpp>
#include <functional>

#ifdef _DEBUG

#include "lua/physics3d.hpp"
#include "lua/physics3d_debug.hpp"
#include "lua/protobuf.hpp"
#include <darmok/camera.hpp>
#include <darmok/physics3d_debug.hpp>
#include <darmok/program.hpp>

namespace darmok::physics3d
{
    expected<std::reference_wrapper<PhysicsDebugRenderer>, std::string> LuaPhysicsDebugRenderer::addCameraComponent1(Camera& cam)
    {
        return cam.addComponent<PhysicsDebugRenderer>();
    }

    expected<std::reference_wrapper<PhysicsDebugRenderer>, std::string> LuaPhysicsDebugRenderer::addCameraComponent2(Camera& cam, const Definition& def)
    {
        return cam.addComponent<PhysicsDebugRenderer>(def);
    }

    PhysicsDebugRenderer* LuaPhysicsDebugRenderer::getCameraComponent(Camera& cam)
    {
        return cam.getComponent<PhysicsDebugRenderer>().ptr();
    }

    void LuaPhysicsDebugRenderer::bind(lua_State* L)
    {
        {
            auto def = LuaProtobufUtils::beginClass<PhysicsDebugRenderer::Definition>(L, "PhysicsDebugRendererDefinition");
            LuaProtobufUtils::messageProperty<PhysicsDebugRenderer::Definition, InputEvent>(def, "enable_events");
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<PhysicsDebugRenderer>("PhysicsDebugRenderer", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<PhysicsDebugRenderer>::value();
        });
        cls.addProperty("type_id", [](const PhysicsDebugRenderer& /*renderer*/)
        {
            return entt::type_hash<PhysicsDebugRenderer>::value();
        });
        cls.addProperty("enabled", &PhysicsDebugRenderer::isEnabled, luaSetter(&PhysicsDebugRenderer::setEnabled));
        cls.addStaticFunction("get_camera_component", &LuaPhysicsDebugRenderer::getCameraComponent);
        cls.addStaticFunction("add_camera_component", &LuaPhysicsDebugRenderer::addCameraComponent1, &LuaPhysicsDebugRenderer::addCameraComponent2);
    }
} // namespace darmok::physics3d

#endif
