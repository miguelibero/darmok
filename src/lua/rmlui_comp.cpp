#include "lua/rmlui.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"

#include <darmok/camera.hpp>
#include <darmok/rmlui.hpp>
#include <darmok/scene.hpp>

#include <RmlUi/Core.h>
#include <RmlUi/Core/Core.h>
#include <darmok/optional_ref.hpp>
#include <entt/core/type_info.hpp>
#include <functional>
#include <string>

namespace darmok
{
    RmluiSceneComponent* LuaRmluiSceneComponent::addSceneComponent(Scene& scene)
    {
        return &LuaUtils::unwrapExpected(scene.addSceneComponent<RmluiSceneComponent>()).get();
    }

    RmluiSceneComponent* LuaRmluiSceneComponent::getSceneComponent(Scene& scene)
    {
        return scene.getSceneComponent<RmluiSceneComponent>().ptr();
    }

    void LuaRmluiSceneComponent::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<RmluiSceneComponent>("RmluiSceneComponent", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<RmluiSceneComponent>::value();
        });
        cls.addProperty("type_id", [](const RmluiSceneComponent& /*comp*/)
        {
            return entt::type_hash<RmluiSceneComponent>::value();
        });
        cls.addStaticFunction("add_scene_component", &LuaRmluiSceneComponent::addSceneComponent);
        cls.addStaticFunction("get_scene_component", &LuaRmluiSceneComponent::getSceneComponent);
    }

    RmluiRenderer* LuaRmluiRenderer::addCameraComponent(Camera& cam)
    {
        return &LuaUtils::unwrapExpected(cam.addComponent<RmluiRenderer>()).get();
    }

    RmluiRenderer* LuaRmluiRenderer::getCameraComponent(Camera& cam)
    {
        return cam.getComponent<RmluiRenderer>().ptr();
    }

    void LuaRmluiRenderer::loadFont1(const std::string& path)
    {
        Rml::LoadFontFace(path);
    }

    void LuaRmluiRenderer::loadFont2(const std::string& path, bool fallback)
    {
        Rml::LoadFontFace(path, fallback);
    }

    void LuaRmluiRenderer::bind(lua_State* L)
    {
        LuaRmluiCanvas::bind(L);
        LuaRmluiEvent::bind(L);
        LuaRmluiElement::bind(L);
        LuaRmluiElementDocument::bind(L);
        LuaRmluiSceneComponent::bind(L);

        auto cls = luabridge::getGlobalNamespace(L).beginClass<RmluiRenderer>("RmluiRenderer", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<RmluiRenderer>::value();
        });
        cls.addProperty("type_id", [](const RmluiRenderer& /*renderer*/)
        {
            return entt::type_hash<RmluiRenderer>::value();
        });
        cls.addStaticFunction("add_camera_component", &LuaRmluiRenderer::addCameraComponent);
        cls.addStaticFunction("get_camera_component", &LuaRmluiRenderer::getCameraComponent);
        cls.addStaticFunction("load_font", &LuaRmluiRenderer::loadFont1, &LuaRmluiRenderer::loadFont2);
    }
} // namespace darmok
