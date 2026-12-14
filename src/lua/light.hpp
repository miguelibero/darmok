#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"

#include <darmok/color_fwd.hpp>
#include <darmok/optional_ref.hpp>

#include <darmok/light.hpp>

namespace luabridge
{
    // shadow types are exposed as integers (see the ShadowType lua table)
    template <>
    struct Stack<darmok::ShadowType> : Enum<darmok::ShadowType>
    {
    };
} // namespace luabridge

namespace darmok
{
    class LuaEntity;
    class Scene;

    class PointLight;

    class LuaPointLight final
    {
      public:
        static void bind(lua_State* L);

      private:
        static void setColor(PointLight& light, const LuaTableArg<Color3>& color);

        static PointLight& addEntityComponent1(LuaEntity& entity);
        static PointLight& addEntityComponent2(LuaEntity& entity, float intensity);
        static OptionalRef<PointLight>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const PointLight& light, const std::shared_ptr<Scene>& scene);
    };

    class SpotLight;

    class LuaSpotLight final
    {
      public:
        static void bind(lua_State* L);

      private:
        static void setColor(SpotLight& light, const LuaTableArg<Color3>& color);

        static SpotLight& addEntityComponent1(LuaEntity& entity);
        static SpotLight& addEntityComponent2(LuaEntity& entity, float intensity);
        static OptionalRef<SpotLight>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const SpotLight& light, const std::shared_ptr<Scene>& scene);
    };

    class DirectionalLight;

    class LuaDirectionalLight final
    {
      public:
        static void bind(lua_State* L);

      private:
        static void setColor(DirectionalLight& light, const LuaTableArg<Color3>& color);

        static DirectionalLight& addEntityComponent1(LuaEntity& entity);
        static DirectionalLight& addEntityComponent2(LuaEntity& entity, float intensity);
        static OptionalRef<DirectionalLight>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const DirectionalLight& light, const std::shared_ptr<Scene>& scene);
    };

    class AmbientLight;

    class LuaAmbientLight final
    {
      public:
        static void bind(lua_State* L);

      private:
        static void setColor(AmbientLight& light, const LuaTableArg<Color3>& color);

        static AmbientLight& addEntityComponent1(LuaEntity& entity);
        static AmbientLight& addEntityComponent2(LuaEntity& entity, float intensity);
        static OptionalRef<AmbientLight>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const AmbientLight& light, const std::shared_ptr<Scene>& scene);
    };

    class LightingRenderComponent;
    class Camera;

    class LuaLightingRenderComponent final
    {
      public:
        static void bind(lua_State* L);

      private:
        static LightingRenderComponent* addCameraComponent(Camera& cam);
        static OptionalRef<LightingRenderComponent>::std_t getCameraComponent(Camera& cam);
    };
} // namespace darmok