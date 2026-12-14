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
        StreamUtils::tryLog([&]
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<glm::quat>("Quat", luaClassOptions);
            cls.addConstructor(luaFactory<glm::quat>([]
            {
                return glm::identity<glm::quat>();
            }),
                               luaFactory<glm::quat>([](float w, float x, float y, float z)
            {
                return glm::quat(w, x, y, z);
            }),
                               luaFactory<glm::quat>([](const LuaTableArg<glm::vec3>& vec)
            {
                return glm::quat(vec);
            }));
            luaAdd(cls, "__eq", luaResolve<bool(const glm::quat&, const glm::quat&)>(glm::operator==));
            luaAdd(cls, "__add", luaResolve<glm::quat(const glm::quat&, const glm::quat&)>(glm::operator+));
            luaAdd(cls, "__sub", luaResolve<glm::quat(const glm::quat&, const glm::quat&)>(glm::operator-));
            luaAdd(cls, "__unm", luaResolve<glm::quat(const glm::quat&)>(glm::operator-));
            luaAdd(cls, "__mul", luaResolve<glm::quat(const glm::quat&, const glm::quat&)>(glm::operator*), luaResolve<glm::quat(const glm::quat&, const float&)>(glm::operator*), luaResolve<glm::vec3(const glm::quat&, const glm::vec3&)>(glm::operator*), luaResolve<glm::vec4(const glm::quat&, const glm::vec4&)>(glm::operator*), [](const glm::quat& quat, const glm::mat4& mat)
            {
                return glm::mat4_cast(quat) * mat;
            });
            luaAdd(cls, "__div", luaResolve<glm::quat(const glm::quat&, const float&)>(glm::operator/));
            luaAdd(cls, "__tostring", luaResolve<std::string(const glm::quat&)>(glm::to_string));
            luaAdd(cls, "x", &glm::quat::x);
            luaAdd(cls, "y", &glm::quat::y);
            luaAdd(cls, "z", &glm::quat::z);
            luaAdd(cls, "w", &glm::quat::w);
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
            luaAddStaticValue(cls, "zero", glm::quat());
            luaAdd(cls, "euler", [](float x, float y, float z)
            {
                return glm::quat(glm::vec3(x, y, z));
            });
            luaAdd(cls, "euler_deg", [](float x, float y, float z)
            {
                return glm::quat(glm::radians(glm::vec3(x, y, z)));
            });
            luaAdd(cls, "norm", luaResolve<glm::quat(const glm::quat&)>(glm::normalize));
            luaAdd(cls, "slerp", luaResolve<glm::quat(const glm::quat&, const glm::quat&, float)>(&glm::slerp));
            luaAdd(cls, "euler_angles", luaResolve<glm::vec3(const glm::quat&)>(&glm::eulerAngles));
            luaAdd(cls, "angle_axis", [](float angle, const LuaTableArg<glm::vec3>& axis)
            {
                return glm::angleAxis(angle, axis.value);
            });
            luaAdd(cls, "rotate", luaResolve<glm::quat(const glm::quat&, const float&, const glm::vec3&)>(&glm::rotateNormalizedAxis));
            luaAdd(cls, "rotate_x", [](const glm::quat& quat, float f)
            {
                return glm::rotateNormalizedAxis(quat, f, glm::vec3(1, 0, 0));
            });
            luaAdd(cls, "rotate_y", [](const glm::quat& quat, float f)
            {
                return glm::rotateNormalizedAxis(quat, f, glm::vec3(0, 1, 0));
            });
            luaAdd(cls, "rotate_z", [](const glm::quat& quat, float f)
            {
                return glm::rotateNormalizedAxis(quat, f, glm::vec3(0, 0, 1));
            });
            luaAdd(cls, "dot", luaResolve<float(const glm::quat&, const glm::quat&)>(&glm::dot));
            luaAdd(cls, "distance", &Math::distance);
            luaAdd(cls, "rotate_towards", luaResolve<glm::quat(const glm::quat&, const glm::quat&, float)>(&Math::rotateTowards));
        });
    }
} // namespace darmok