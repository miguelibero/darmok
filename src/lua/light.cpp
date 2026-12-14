#include "lua/light.hpp"
#include "lua/glm.hpp"
#include "lua/render_scene.hpp"
#include "lua/scene.hpp"
#include "lua/utils.hpp"
#include <darmok/camera.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/light.hpp>
#include <darmok/optional_ref.hpp>
#include <entt/core/type_info.hpp>
#include <functional>
#include <memory>
#include <optional>

namespace darmok
{
    void LuaPointLight::setColor(PointLight& light, const LuaTableArg<Color3>& color)
    {
        light.setColor(color);
    }

    PointLight& LuaPointLight::addEntityComponent1(LuaEntity& entity)
    {
        return entity.addComponent<PointLight>();
    }

    PointLight& LuaPointLight::addEntityComponent2(LuaEntity& entity, float intensity)
    {
        return entity.addComponent<PointLight>(intensity);
    }

    OptionalRef<PointLight>::std_t LuaPointLight::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<PointLight>();
    }

    std::optional<LuaEntity> LuaPointLight::getEntity(const PointLight& light, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, light);
    }

    void LuaPointLight::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<PointLight>("PointLight", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<PointLight>::value();
        });
        cls.addProperty("type_id", [](const PointLight& /*self*/)
        {
            return entt::type_hash<PointLight>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaPointLight::addEntityComponent1, &LuaPointLight::addEntityComponent2);
        luaAdd(cls, "get_entity_component", &LuaPointLight::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaPointLight::getEntity);
        cls.addProperty("intensity", &PointLight::getIntensity, [](PointLight& self, float v)
        {
            self.setIntensity(v);
        });
        cls.addProperty("range", &PointLight::getRange, [](PointLight& self, float v)
        {
            self.setRange(v);
        });
        cls.addProperty("color", &PointLight::getColor, &LuaPointLight::setColor);
        cls.addProperty("shadow_type", &PointLight::getShadowType, [](PointLight& self, ShadowType v)
        {
            self.setShadowType(v);
        });
    }

    void LuaSpotLight::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<SpotLight>("SpotLight", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<SpotLight>::value();
        });
        cls.addProperty("type_id", [](const SpotLight& /*self*/)
        {
            return entt::type_hash<SpotLight>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaSpotLight::addEntityComponent1, &LuaSpotLight::addEntityComponent2);
        luaAdd(cls, "get_entity_component", &LuaSpotLight::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaSpotLight::getEntity);
        cls.addProperty("intensity", &SpotLight::getIntensity, [](SpotLight& self, float v)
        {
            self.setIntensity(v);
        });
        cls.addProperty("range", &SpotLight::getRange, [](SpotLight& self, float v)
        {
            self.setRange(v);
        });
        cls.addProperty("color", &SpotLight::getColor, &LuaSpotLight::setColor);
        cls.addProperty("cone_angle", &SpotLight::getConeAngle, [](SpotLight& self, float v)
        {
            self.setConeAngle(v);
        });
        cls.addProperty("inner_cone_angle", &SpotLight::getInnerConeAngle, [](SpotLight& self, float v)
        {
            self.setInnerConeAngle(v);
        });
        cls.addProperty("shadow_type", &SpotLight::getShadowType, [](SpotLight& self, ShadowType v)
        {
            self.setShadowType(v);
        });
    }

    void LuaSpotLight::setColor(SpotLight& light, const LuaTableArg<Color3>& color)
    {
        light.setColor(color);
    }

    SpotLight& LuaSpotLight::addEntityComponent1(LuaEntity& entity)
    {
        return entity.addComponent<SpotLight>();
    }

    SpotLight& LuaSpotLight::addEntityComponent2(LuaEntity& entity, float intensity)
    {
        return entity.addComponent<SpotLight>(intensity);
    }

    OptionalRef<SpotLight>::std_t LuaSpotLight::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<SpotLight>();
    }

    std::optional<LuaEntity> LuaSpotLight::getEntity(const SpotLight& light, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, light);
    }

    void LuaDirectionalLight::setColor(DirectionalLight& light, const LuaTableArg<Color3>& color)
    {
        light.setColor(color);
    }

    DirectionalLight& LuaDirectionalLight::addEntityComponent1(LuaEntity& entity)
    {
        return entity.addComponent<DirectionalLight>();
    }

    DirectionalLight& LuaDirectionalLight::addEntityComponent2(LuaEntity& entity, float intensity)
    {
        return entity.addComponent<DirectionalLight>(intensity);
    }

    OptionalRef<DirectionalLight>::std_t LuaDirectionalLight::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<DirectionalLight>();
    }

    std::optional<LuaEntity> LuaDirectionalLight::getEntity(const DirectionalLight& light, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, light);
    }

    void LuaDirectionalLight::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<DirectionalLight>("DirectionalLight", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<DirectionalLight>::value();
        });
        cls.addProperty("type_id", [](const DirectionalLight& /*self*/)
        {
            return entt::type_hash<DirectionalLight>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaDirectionalLight::addEntityComponent1, &LuaDirectionalLight::addEntityComponent2);
        luaAdd(cls, "get_entity_component", &LuaDirectionalLight::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaDirectionalLight::getEntity);
        cls.addProperty("intensity", &DirectionalLight::getIntensity, [](DirectionalLight& self, float v)
        {
            self.setIntensity(v);
        });
        cls.addProperty("color", &DirectionalLight::getColor, &LuaDirectionalLight::setColor);
        cls.addProperty("shadow_type", &DirectionalLight::getShadowType, [](DirectionalLight& self, ShadowType v)
        {
            self.setShadowType(v);
        });
    }

    void LuaAmbientLight::setColor(AmbientLight& light, const LuaTableArg<Color3>& color)
    {
        light.setColor(color);
    }

    AmbientLight& LuaAmbientLight::addEntityComponent1(LuaEntity& entity)
    {
        return entity.addComponent<AmbientLight>();
    }

    AmbientLight& LuaAmbientLight::addEntityComponent2(LuaEntity& entity, float intensity)
    {
        return entity.addComponent<AmbientLight>(intensity);
    }

    OptionalRef<AmbientLight>::std_t LuaAmbientLight::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<AmbientLight>();
    }

    std::optional<LuaEntity> LuaAmbientLight::getEntity(const AmbientLight& light, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, light);
    }

    void LuaAmbientLight::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<AmbientLight>("AmbientLight", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<AmbientLight>::value();
        });
        cls.addProperty("type_id", [](const AmbientLight& /*self*/)
        {
            return entt::type_hash<AmbientLight>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaAmbientLight::addEntityComponent1, &LuaAmbientLight::addEntityComponent2);
        luaAdd(cls, "get_entity_component", &LuaAmbientLight::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaAmbientLight::getEntity);
        cls.addProperty("intensity", &AmbientLight::getIntensity, [](AmbientLight& self, float v)
        {
            self.setIntensity(v);
        });
        cls.addProperty("color", &AmbientLight::getColor, &LuaAmbientLight::setColor);
    }

    LightingRenderComponent* LuaLightingRenderComponent::addCameraComponent(Camera& cam)
    {
        return &LuaUtils::unwrapExpected(cam.addComponent<LightingRenderComponent>()).get();
    }

    OptionalRef<LightingRenderComponent>::std_t LuaLightingRenderComponent::getCameraComponent(Camera& cam)
    {
        return cam.getComponent<LightingRenderComponent>();
    }

    void LuaLightingRenderComponent::bind(lua_State* L)
    {
        LuaAmbientLight::bind(L);
        LuaDirectionalLight::bind(L);
        LuaPointLight::bind(L);
        LuaSpotLight::bind(L);

        LuaUtils::newEnum<LightDefinition::ShadowType>(L, "ShadowType");

        auto cls = luabridge::getGlobalNamespace(L).beginClass<LightingRenderComponent>("LightingRenderComponent", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<LightingRenderComponent>::value();
        });
        cls.addProperty("type_id", [](const LightingRenderComponent& /*self*/)
        {
            return entt::type_hash<LightingRenderComponent>::value();
        });
        luaAdd(cls, "add_camera_component", &LuaLightingRenderComponent::addCameraComponent);
        luaAdd(cls, "get_camera_component", &LuaLightingRenderComponent::getCameraComponent);
    }
} // namespace darmok