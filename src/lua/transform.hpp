#pragma once

#include "lua/glm.hpp"
#include "lua/lua.hpp"

#include <darmok/color.hpp>
#include <darmok/optional_ref.hpp>

#include <optional>

namespace darmok
{
    class Transform;
    class LuaEntity;
    class Scene;

    class LuaTransform final
    {
      public:
        static void bind(sol::state_view& lua);

      private:
        static Transform& addEntityComponent1(LuaEntity& entity);
        static Transform& addEntityComponent2(LuaEntity& entity, const LuaTableArg<glm::vec3>& pos);
        static OptionalRef<Transform>::std_t getEntityComponent(LuaEntity& entity);
        static std::optional<LuaEntity> getEntity(const Transform& trans, std::shared_ptr<Scene>& scene);

        static OptionalRef<Transform>::std_t getParent(Transform& trans);
        static void setParent(Transform& trans, OptionalRef<Transform>::std_t parent);

        static glm::vec3 worldToLocalPoint(const Transform& trans, const LuaTableArg<glm::vec3>& v);
        static glm::vec3 localToWorldPoint(const Transform& trans, const LuaTableArg<glm::vec3>& v);
        static void setPosition(Transform& trans, const LuaTableArg<glm::vec3>& v);
        static void setRotation(Transform& trans, const LuaTableArg<glm::quat>& v);
        static void setEulerAngles(Transform& trans, const LuaTableArg<glm::vec3>& v);
        static void setForward(Transform& trans, const LuaTableArg<glm::vec3>& v);
        static void setScale(Transform& trans, const LuaTableBroadcastArg<glm::vec3>& v);
        static void setLocalMatrix(Transform& trans, const LuaTableArg<glm::mat4>& v);
        static Transform& rotate1(Transform& trans, float x, float y, float z);
        static Transform& rotate2(Transform& trans, const LuaTableArg<glm::vec3>& v);
        static Transform& rotateAround(Transform& trans, const LuaTableArg<glm::vec3>& point, const LuaTableArg<glm::vec3>& axis, float angle);
        static Transform& lookDir1(Transform& trans, const LuaTableArg<glm::vec3>& v);
        static Transform& lookDir2(Transform& trans, const LuaTableArg<glm::vec3>& v, const LuaTableArg<glm::vec3>& up);
        static Transform& lookAt1(Transform& trans, const LuaTableArg<glm::vec3>& v);
        static Transform& lookAt2(Transform& trans, const LuaTableArg<glm::vec3>& v, const LuaTableArg<glm::vec3>& up);
    };
} // namespace darmok