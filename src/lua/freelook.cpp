#include "lua/freelook.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"
#include <darmok/camera.hpp>
#include <darmok/freelook.hpp>
#include <entt/core/type_info.hpp>
#include <functional>

namespace darmok
{
    FreelookController* LuaFreelookController::LuaFreelookController::addSceneComponent1(Scene& scene, Camera& cam)
    {
        return &LuaUtils::unwrapExpected(scene.addSceneComponent<FreelookController>(cam)).get();
    }

    FreelookController* LuaFreelookController::addSceneComponent2(Scene& scene, Camera& cam, const Definition& def)
    {
        return &LuaUtils::unwrapExpected(scene.addSceneComponent<FreelookController>(cam, def)).get();
    }

    void LuaFreelookController::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<FreelookController>("FreelookController", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<FreelookController>::value();
        });
        cls.addProperty("type_id", [](const FreelookController& /*self*/)
        {
            return entt::type_hash<FreelookController>::value();
        });
        cls.addStaticFunction("add_scene_component", &LuaFreelookController::addSceneComponent1, &LuaFreelookController::addSceneComponent2);
        cls.addProperty("enabled", &FreelookController::isEnabled, [](FreelookController& self, bool enabled)
        {
            LuaUtils::unwrapExpected(self.setEnabled(enabled));
        });
    }

} // namespace darmok