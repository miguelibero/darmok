#include "lua/render_forward.hpp"
#include "lua/utils.hpp"
#include <darmok/camera.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/render_forward.hpp>
#include <entt/core/type_info.hpp>
#include <functional>

namespace darmok
{
    ForwardRenderer* LuaForwardRenderer::addCameraComponent(Camera& cam)
    {
        return &LuaUtils::unwrapExpected(cam.addComponent<ForwardRenderer>()).get();
    }

    OptionalRef<ForwardRenderer>::std_t LuaForwardRenderer::getCameraComponent(Camera& cam)
    {
        return cam.getComponent<ForwardRenderer>();
    }

    void LuaForwardRenderer::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<ForwardRenderer>("ForwardRenderer", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<ForwardRenderer>::value();
        });
        cls.addProperty("type_id", [](const ForwardRenderer& /*self*/)
        {
            return entt::type_hash<ForwardRenderer>::value();
        });
        cls.addStaticFunction("add_camera_component", &LuaForwardRenderer::addCameraComponent);
        cls.addStaticFunction("get_camera_component", &LuaForwardRenderer::getCameraComponent);
    }
} // namespace darmok