#include "lua/glm.hpp"
#include "lua/math.hpp"
#include <darmok/math.hpp>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

namespace darmok
{
    void LuaMath::bind(lua_State* L)
    {
        auto degrees = luaResolve<float(float)>(&glm::degrees);
        auto radians = luaResolve<float(float)>(&glm::radians);
        // the integer overloads go first, since luabridge picks the first overload that matches the arguments
        luabridge::getGlobalNamespace(L)
            .beginNamespace("Math")
            .addFunction("almost_equal", [](float a, float b)
        {
            return Math::almostEqual(a, b);
        }, [](float a, float b, int factor)
        {
            return Math::almostEqual(a, b, factor);
        })
            .addFunction("almost_zero", [](float v)
        {
            return Math::almostZero(v);
        }, [](float v, int factor)
        {
            return Math::almostZero(v, factor);
        })
            .addFunction("clamp", luaResolve<int(int, int, int)>(&glm::clamp<int>), luaResolve<float(float, float, float)>(&glm::clamp<float>))
            .addFunction("lerp", &Math::lerp<int>, &Math::lerp<float>)
            .addFunction("abs", luaResolve<int(int)>(&glm::abs), luaResolve<float(float)>(&glm::abs))
            .addVariable("pi", glm::pi<float>())
            .addVariable("half_pi", glm::half_pi<float>())
            .addVariable("quarter_pi", glm::quarter_pi<float>())
            .addVariable("two_pi", glm::two_pi<float>())
            .addVariable("two_over_pi", glm::two_over_pi<float>())
            .addVariable("two_over_root_pi", glm::two_over_root_pi<float>())
            .addFunction("degrees", degrees)
            .addFunction("radians", radians)
            .addFunction("rad2deg", degrees)
            .addFunction("deg2rad", radians)
            .addFunction("ortho", luaResolve<glm::mat4(float, float, float, float, float, float)>(&Math::ortho), [](const LuaTableArg<glm::vec2>& bottomLeft, const LuaTableArg<glm::vec2>& rightTop, float near, float far)
        {
            return Math::ortho(bottomLeft, rightTop, near, far);
        })
            .endNamespace();

        bindGlmMat(L);
        bindGlmVec(L);
        bindGlmUvec(L);
        bindGlmIvec(L);
        bindGlmQuat(L);
        bindColor(L);
    }
} // namespace darmok
