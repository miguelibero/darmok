#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"
#include "lua/utils.hpp"
#include "lua/viewport.hpp"

#include <darmok/optional_ref.hpp>
#include <darmok/shape.hpp>

#include <optional>
#include <vector>

namespace darmok
{
    class Camera;
    class Program;
    class Texture;
    class LuaEntity;
    class Scene;
    class Transform;
    class RenderChain;
    struct EntityFilter;

    class LuaCamera final
    {
      public:
        static void bind(sol::state_view& lua);

      private:
        static Camera& addEntityComponent(LuaEntity& entity);
        static OptionalRef<Camera>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const Camera& cam, const std::shared_ptr<Scene>& scene);

        static Camera& setPerspective1(Camera& cam, float fovy);
        static Camera& setPerspective2(Camera& cam, float fovy, float near, float far);
        static Camera& setOrtho1(Camera& cam, const LuaTableArg<glm::vec2>& center);
        static Camera& setOrtho2(Camera& cam, const LuaTableArg<glm::vec2>& center, float near, float far);

        static void setBaseViewport(Camera& cam, std::optional<LuaTableArg<Viewport>> viewport);
        std::optional<Viewport> getBaseViewport(const Camera& cam);
        static void setViewport(Camera& cam, const LuaTableArg<glm::vec4>& viewport);
        glm::vec4 getViewport(const Camera& cam);

        static OptionalRef<Transform>::std_t getTransform(const Camera& cam);

        static Ray screenPointToRay1(const Camera& cam, const glm::vec2& point);
        static Ray screenPointToRay2(const Camera& cam, const LuaTableArg<glm::vec3>& point);
        static Ray viewportPointToRay(const Camera& cam, const LuaTableArg<glm::vec3>& point);
        static glm::vec3 worldToScreenPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point);
        static glm::vec3 worldToViewportPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point);
        static glm::vec3 screenToWorldPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point);
        static glm::vec3 viewportToWorldPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point);
        static glm::vec3 viewportToScreenPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point);
        static glm::vec3 screenToViewportPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point);
        static bool isWorldPointVisible(const Camera& cam, const LuaTableArg<glm::vec3>& point);

        static void setCullingFilter(Camera& cam, const sol::object& filter);
    };
} // namespace darmok