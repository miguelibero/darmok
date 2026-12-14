#include "lua/camera.hpp"
#include "lua/culling.hpp"
#include "lua/glm.hpp"
#include "lua/light.hpp"
#include "lua/render_forward.hpp"
#include "lua/scene.hpp"
#include "lua/scene_filter.hpp"
#include "lua/viewport.hpp"
#include <darmok/camera.hpp>
#include <darmok/light.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/program.hpp>
#include <darmok/render_chain.hpp>
#include <darmok/render_forward.hpp>
#include <darmok/scene_filter.hpp>
#include <darmok/texture.hpp>
#include <darmok/transform.hpp>
#include <darmok/viewport.hpp>
#include <entt/core/type_info.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <optional>

#ifdef DARMOK_JOLT
#ifdef _DEBUG
#define PHYSICS_DEBUG_RENDER
#include "physics3d_debug.hpp"
#endif
#endif

#ifdef DARMOK_OZZ
#include "skeleton.hpp"
#include <darmok/skeleton.hpp>
#endif

namespace darmok
{
    Camera& LuaCamera::setPerspective1(Camera& cam, float fovy)
    {
        return cam.setPerspective(fovy);
    }

    Camera& LuaCamera::setPerspective2(Camera& cam, float fovy, float near, float far)
    {
        return cam.setPerspective(fovy, near, far);
    }

    Camera& LuaCamera::setOrtho1(Camera& cam, const LuaTableArg<glm::vec2>& center)
    {
        return cam.setOrtho(center);
    }

    Camera& LuaCamera::setOrtho2(Camera& cam, const LuaTableArg<glm::vec2>& center, float near, float far)
    {
        return cam.setOrtho(center, near, far);
    }

    void LuaCamera::setBaseViewport(Camera& cam, std::optional<LuaTableArg<Viewport>> viewport)
    {
        if(viewport)
        {
            cam.setBaseViewport(viewport);
        }
        else
        {
            cam.setBaseViewport(std::nullopt);
        }
    }

    std::optional<Viewport> LuaCamera::getBaseViewport(const Camera& cam)
    {
        return cam.getBaseViewport();
    }

    void LuaCamera::setViewport(Camera& cam, const LuaTableArg<glm::vec4>& viewport)
    {
        cam.setViewport(viewport);
    }

    glm::vec4 LuaCamera::getViewport(const Camera& cam)
    {
        return cam.getViewport();
    }

    OptionalRef<Transform>::std_t LuaCamera::getTransform(const Camera& cam)
    {
        return cam.getTransform();
    }

    Ray LuaCamera::screenPointToRay1(const Camera& cam, const glm::vec2& point)
    {
        return cam.screenPointToRay(glm::vec3(point, 0));
    }

    Ray LuaCamera::screenPointToRay2(const Camera& cam, const LuaTableArg<glm::vec3>& point)
    {
        return cam.screenPointToRay(point);
    }

    Ray LuaCamera::viewportPointToRay(const Camera& cam, const LuaTableArg<glm::vec3>& point)
    {
        return cam.viewportPointToRay(point);
    }

    glm::vec3 LuaCamera::worldToScreenPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point)
    {
        return cam.worldToScreenPoint(point);
    }

    glm::vec3 LuaCamera::worldToViewportPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point)
    {
        return cam.worldToViewportPoint(point);
    }

    glm::vec3 LuaCamera::screenToWorldPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point)
    {
        return cam.screenToWorldPoint(point);
    }

    glm::vec3 LuaCamera::viewportToWorldPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point)
    {
        return cam.viewportToWorldPoint(point);
    }

    glm::vec3 LuaCamera::viewportToScreenPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point)
    {
        return cam.viewportToScreenPoint(point);
    }

    glm::vec3 LuaCamera::screenToViewportPoint(const Camera& cam, const LuaTableArg<glm::vec3>& point)
    {
        return cam.screenToViewportPoint(point);
    }

    bool LuaCamera::isWorldPointVisible(const Camera& cam, const LuaTableArg<glm::vec3>& point)
    {
        return cam.isWorldPointVisible(point);
    }

    Camera& LuaCamera::addEntityComponent(LuaEntity& entity)
    {
        return entity.addComponent<Camera>();
    }

    OptionalRef<Camera>::std_t LuaCamera::getEntityComponent(LuaEntity& entity)
    {
        return entity.getComponent<Camera>();
    }

    std::optional<LuaEntity> LuaCamera::getEntity(const Camera& cam, const std::shared_ptr<Scene>& scene)
    {
        return LuaScene::getEntity(scene, cam);
    }

    void LuaCamera::setCullingFilter(Camera& cam, const LuaRef& filter)
    {
        cam.setCullingFilter(LuaEntityFilter::create(filter));
    }

    void LuaCamera::bind(lua_State* L)
    {
        LuaViewport::bind(L);
        LuaForwardRenderer::bind(L);
        LuaLightingRenderComponent::bind(L);
        LuaOcclusionCuller::bind(L);
        LuaFrustumCuller::bind(L);
        LuaCullingDebugRenderer::bind(L);

#ifdef PHYSICS_DEBUG_RENDER
        physics3d::LuaPhysicsDebugRenderer::bind(L);
#endif

#ifdef DARMOK_OZZ
        LuaSkeletalAnimationRenderComponent::bind(L);
#endif

        auto cls = luabridge::getGlobalNamespace(L).beginClass<Camera>("Camera", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<Camera>::value();
        });
        cls.addProperty("type_id", [](const Camera& /*self*/)
        {
            return entt::type_hash<Camera>::value();
        });
        luaAdd(cls, "add_entity_component", &LuaCamera::addEntityComponent);
        luaAdd(cls, "get_entity_component", &LuaCamera::getEntityComponent);
        luaAdd(cls, "get_entity", &LuaCamera::getEntity);
        luaAdd(cls, "set_perspective", &LuaCamera::setPerspective1, &LuaCamera::setPerspective2);
        luaAdd(cls, "set_ortho", &LuaCamera::setOrtho1, &LuaCamera::setOrtho2);
        cls.addProperty("name", &Camera::getName);
        cls.addProperty("enabled", &Camera::isEnabled, [](Camera& cam, bool enabled)
        {
            cam.setEnabled(enabled);
        });
        cls.addProperty("projection_matrix", &Camera::getProjectionMatrix);
        cls.addProperty("projection_inverse", &Camera::getProjectionInverse);
        // cls.addProperty("base_viewport", &LuaCamera::getBaseViewport, &LuaCamera::setBaseViewport);
        // cls.addProperty("viewport", &LuaCamera::getViewport, &LuaCamera::setViewport);
        cls.addProperty("combined_viewport", &Camera::getCombinedViewport);
        cls.addProperty("transform", &LuaCamera::getTransform);
        cls.addProperty("view_matrix", &Camera::getViewMatrix);
        cls.addProperty("view_inverse", &Camera::getViewInverse);
        cls.addProperty("view_projection_matrix", &Camera::getViewProjectionMatrix);
        cls.addProperty("view_projection_inverse", &Camera::getViewProjectionInverse);
        luaAdd(cls, "screen_point_to_ray", &LuaCamera::screenPointToRay1, &LuaCamera::screenPointToRay2);
        luaAdd(cls, "viewport_point_to_ray", &LuaCamera::viewportPointToRay);
        luaAdd(cls, "world_to_screen_point", &LuaCamera::worldToScreenPoint);
        luaAdd(cls, "world_to_viewport_point", &LuaCamera::worldToViewportPoint);
        luaAdd(cls, "screen_to_world_point", &LuaCamera::screenToWorldPoint);
        luaAdd(cls, "viewport_to_world_point", &LuaCamera::viewportToWorldPoint);
        luaAdd(cls, "viewport_to_screen_point", &LuaCamera::viewportToScreenPoint);
        luaAdd(cls, "screen_to_viewport_point", &LuaCamera::screenToViewportPoint);
        luaAdd(cls, "is_world_point_visible", &LuaCamera::isWorldPointVisible);
        cls.addProperty("render_chain", [](Camera& cam)
        {
            return &cam.getRenderChain();
        });
        cls.addProperty("culling_filter", &Camera::getCullingFilter, &LuaCamera::setCullingFilter);
    }
} // namespace darmok