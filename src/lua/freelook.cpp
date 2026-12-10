#include "lua/freelook.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"
#include <darmok/camera.hpp>
#include <darmok/freelook.hpp>
#include <entt/core/type_info.hpp>
#include <functional>

namespace darmok
{
    std::reference_wrapper<FreelookController> LuaFreelookController::LuaFreelookController::addSceneComponent1(Scene& scene, Camera& cam)
    {
        return LuaUtils::unwrapExpected(scene.addSceneComponent<FreelookController>(cam));
    }

    std::reference_wrapper<FreelookController> LuaFreelookController::addSceneComponent2(Scene& scene, Camera& cam, const Definition& def)
    {
        return LuaUtils::unwrapExpected(scene.addSceneComponent<FreelookController>(cam, def));
    }

    void LuaFreelookController::bind(sol::state_view& lua) noexcept
    {
        lua.new_usertype<FreelookController>("FreelookController", sol::no_constructor,
                                             "type_id", sol::property(&entt::type_hash<FreelookController>::value),
                                             "add_scene_component", sol::overload(&LuaFreelookController::addSceneComponent1, &LuaFreelookController::addSceneComponent2),
                                             "enabled", sol::property(&FreelookController::isEnabled, [](FreelookController& self, bool enabled)
                                                                      { LuaUtils::unwrapExpected(self.setEnabled(enabled)); }));
    }

} // namespace darmok