#include "lua/culling.hpp"
#include "lua/utils.hpp"
#include <darmok/camera.hpp>
#include <darmok/culling.hpp>
#include <darmok/optional_ref.hpp>
#include <entt/core/type_info.hpp>
#include <functional>

namespace darmok
{
    void LuaOcclusionCuller::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<OcclusionCuller>("OcclusionCuller", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<OcclusionCuller>::value();
        });
        cls.addProperty("type_id", [](const OcclusionCuller& /*self*/)
        {
            return entt::type_hash<OcclusionCuller>::value();
        });
        cls.addStaticFunction("add_camera_component", &LuaOcclusionCuller::addCameraComponent);
        cls.addStaticFunction("get_camera_component", &LuaOcclusionCuller::getCameraComponent);
    }

    OcclusionCuller* LuaOcclusionCuller::addCameraComponent(Camera& cam)
    {
        return &LuaUtils::unwrapExpected(cam.addComponent<OcclusionCuller>()).get();
    }

    OptionalRef<OcclusionCuller>::std_t LuaOcclusionCuller::getCameraComponent(Camera& cam)
    {
        return cam.getComponent<OcclusionCuller>();
    }

    void LuaFrustumCuller::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<FrustumCuller>("FrustumCuller", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<FrustumCuller>::value();
        });
        cls.addProperty("type_id", [](const FrustumCuller& /*self*/)
        {
            return entt::type_hash<FrustumCuller>::value();
        });
        cls.addStaticFunction("add_camera_component", &LuaFrustumCuller::addCameraComponent);
        cls.addStaticFunction("get_camera_component", &LuaFrustumCuller::getCameraComponent);
    }

    FrustumCuller* LuaFrustumCuller::addCameraComponent(Camera& cam)
    {
        return &LuaUtils::unwrapExpected(cam.addComponent<FrustumCuller>()).get();
    }

    OptionalRef<FrustumCuller>::std_t LuaFrustumCuller::getCameraComponent(Camera& cam)
    {
        return cam.getComponent<FrustumCuller>();
    }

    void LuaCullingDebugRenderer::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<CullingDebugRenderer>("CullingDebugRenderer", luaClassOptions);
        cls.addStaticProperty("type_id", []
        {
            return entt::type_hash<CullingDebugRenderer>::value();
        });
        cls.addProperty("type_id", [](const CullingDebugRenderer& /*self*/)
        {
            return entt::type_hash<CullingDebugRenderer>::value();
        });
        cls.addStaticFunction("add_camera_component", &LuaCullingDebugRenderer::addCameraComponent1, &LuaCullingDebugRenderer::addCameraComponent2);
        cls.addStaticFunction("get_camera_component", &LuaCullingDebugRenderer::getCameraComponent);
    }

    CullingDebugRenderer* LuaCullingDebugRenderer::addCameraComponent1(Camera& cam)
    {
        return &LuaUtils::unwrapExpected(cam.addComponent<CullingDebugRenderer>()).get();
    }

    CullingDebugRenderer* LuaCullingDebugRenderer::addCameraComponent2(Camera& cam, Camera& mainCam)
    {
        return &LuaUtils::unwrapExpected(cam.addComponent<CullingDebugRenderer>(mainCam)).get();
    }

    OptionalRef<CullingDebugRenderer>::std_t LuaCullingDebugRenderer::getCameraComponent(Camera& cam)
    {
        return cam.getComponent<CullingDebugRenderer>();
    }
} // namespace darmok