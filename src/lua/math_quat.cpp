#include "lua/glm.hpp"
#include "lua/math.hpp"
#include <darmok/math.hpp>
#include <darmok/stream.hpp>
#include <glm/detail/type_quat.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/fwd.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/rotate_normalized_axis.hpp>
#include <glm/trigonometric.hpp>
#include <string>

namespace darmok
{
    void LuaMath::bindGlmQuat(lua_State* L)
    {
        tryLog([&]
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<glm::quat>("Quat", luaClassOptions);
            cls.addConstructor(luaFactory<glm::quat>([]
            {
                return glm::identity<glm::quat>();
            }),
                               luaConstructor<glm::quat, float, float, float, float>(), luaConstructor<glm::quat, const glm::vec3&>());
            cls.addFunction("__eq", luaResolve<bool(const glm::quat&, const glm::quat&)>(glm::operator==));
            cls.addFunction("__add", luaResolve<glm::quat(const glm::quat&, const glm::quat&)>(glm::operator+));
            cls.addFunction("__sub", luaResolve<glm::quat(const glm::quat&, const glm::quat&)>(glm::operator-));
            cls.addFunction("__unm", luaResolve<glm::quat(const glm::quat&)>(glm::operator-));
            cls.addFunction("__mul", luaResolve<glm::quat(const glm::quat&, const glm::quat&)>(glm::operator*), luaResolve<glm::quat(const glm::quat&, const float&)>(glm::operator*), luaResolve<glm::vec3(const glm::quat&, const glm::vec3&)>(glm::operator*), luaResolve<glm::vec4(const glm::quat&, const glm::vec4&)>(glm::operator*), [](const glm::quat& quat, const glm::mat4& mat)
            {
                return glm::mat4_cast(quat) * mat;
            });
            cls.addFunction("__div", luaResolve<glm::quat(const glm::quat&, const float&)>(glm::operator/));
            cls.addFunction("__tostring", luaResolve<std::string(const glm::quat&)>(glm::to_string));
            cls.addProperty("x", &glm::quat::x, &glm::quat::x);
            cls.addProperty("y", &glm::quat::y, &glm::quat::y);
            cls.addProperty("z", &glm::quat::z, &glm::quat::z);
            cls.addProperty("w", &glm::quat::w, &glm::quat::w);
            cls.addProperty("yaw", [](const glm::quat& v)
            {
                return glm::yaw(v);
            });
            cls.addProperty("pitch", [](const glm::quat& v)
            {
                return glm::pitch(v);
            });
            cls.addProperty("roll", [](const glm::quat& v)
            {
                return glm::roll(v);
            });
            cls.addStaticProperty("zero", []()
            {
                return glm::quat();
            });
            cls.addStaticFunction("euler", [](float x, float y, float z)
            {
                return glm::quat(glm::vec3(x, y, z));
            });
            cls.addStaticFunction("euler_deg", [](float x, float y, float z)
            {
                return glm::quat(glm::radians(glm::vec3(x, y, z)));
            });
            cls.addFunction("norm", luaResolve<glm::quat(const glm::quat&)>(glm::normalize));
            cls.addFunction("slerp", luaResolve<glm::quat(const glm::quat&, const glm::quat&, float)>(&glm::slerp));
            cls.addFunction("euler_angles", luaResolve<glm::vec3(const glm::quat&)>(&glm::eulerAngles));
            cls.addStaticFunction("angle_axis", [](float angle, const glm::vec3& axis)
            {
                return glm::angleAxis(angle, axis);
            });
            cls.addFunction("rotate", luaResolve<glm::quat(const glm::quat&, const float&, const glm::vec3&)>(&glm::rotateNormalizedAxis));
            cls.addFunction("rotate_x", [](const glm::quat& quat, float f)
            {
                return glm::rotateNormalizedAxis(quat, f, glm::vec3(1, 0, 0));
            });
            cls.addFunction("rotate_y", [](const glm::quat& quat, float f)
            {
                return glm::rotateNormalizedAxis(quat, f, glm::vec3(0, 1, 0));
            });
            cls.addFunction("rotate_z", [](const glm::quat& quat, float f)
            {
                return glm::rotateNormalizedAxis(quat, f, glm::vec3(0, 0, 1));
            });
            cls.addFunction("dot", luaResolve<float(const glm::quat&, const glm::quat&)>(&glm::dot));
            cls.addFunction("distance", &Math::distance);
            cls.addFunction("rotate_towards", luaResolve<glm::quat(const glm::quat&, const glm::quat&, float)>(&Math::rotateTowards));
            cls.addStaticFunction("look_rotation", [](const glm::vec3& forward, const glm::vec3& upwards)
            {
                return glm::quatLookAt(
                    glm::normalize(forward),
                    glm::normalize(upwards));
            });
            cls.addStaticFunction("look_rotation", [](const glm::vec3& dir)
            {
                return glm::quatLookAt(
                    glm::normalize(dir),
                    glm::vec3(0.0f, 1.0f, 0.0f));
            });
        });
    }
} // namespace darmok
