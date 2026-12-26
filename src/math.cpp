#include <algorithm>
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <darmok/math.hpp>
#include <glm/common.hpp>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/fwd.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtx/vector_angle.hpp>

namespace darmok
{
    bool Math::almostEqual(float a, float b, float threshold) noexcept
    {
        return std::abs(a - b) < threshold;
    }

    bool Math::almostZero(float a, float threshold) noexcept
    {
        return almostEqual(a, 0, threshold);
    }

    glm::mat4 Math::flipHandedness(const glm::mat4& mat) noexcept
    {
        static const glm::mat4 zNegate = glm::scale(glm::mat4(1.0F), glm::vec3(1.0F, 1.0F, -1.0F));
        return zNegate * mat * zNegate;
    }

    glm::quat Math::flipHandedness(const glm::quat& quat) noexcept
    {
        return glm::conjugate(quat);
    }

    float Math::getNormalizedNearDepth() noexcept
    {
        auto const hd = bgfx::getCaps()->homogeneousDepth;
        return hd ? -1.F : 0.F;
    }

    glm::mat4 Math::perspective(float fovy, float aspect, float near, float far) noexcept
    {
        glm::mat4 v;
        bx::mtxProj(glm::value_ptr(v), bx::toDeg(fovy), aspect, near, far, bgfx::getCaps()->homogeneousDepth);
        return v;
    }

    glm::mat4 Math::perspective(float fovy, float aspect, float near) noexcept
    {
        glm::mat4 v;
        bx::mtxProjInf(glm::value_ptr(v), bx::toDeg(fovy), aspect, near, bgfx::getCaps()->homogeneousDepth);
        return v;
    }

    glm::mat4 Math::ortho(float left, float right, float bottom, float top, float near, float far) noexcept
    {
        glm::mat4 v;
        bx::mtxOrtho(glm::value_ptr(v), left, right, bottom, top, near, far, 0.F, bgfx::getCaps()->homogeneousDepth);
        return v;
    }

    glm::mat4 Math::ortho(const glm::vec2& bottomLeft, const glm::vec2& topRight, float near, float far) noexcept
    {
        return ortho(bottomLeft.x, topRight.x, bottomLeft.y, topRight.y, near, far);
    }

    glm::vec2 Math::projDepthRange(const glm::mat4& proj) noexcept
    {
        auto const c = proj[2][2];
        auto const d = proj[3][2];
        if(!bgfx::getCaps()->homogeneousDepth)
        {
            return glm::vec2(-d / c, -d / (c - 1.F));
        }
        return glm::vec2(-d / (c + 1.F), -d / (c - 1.F));
    }

    glm::vec2 Math::orthoDepthRange(float z, float depth) noexcept
    {
        if(z == 0.F || depth == 0.F)
        {
            return glm::vec2(0.F, 1.F);
        }
        if(!bgfx::getCaps()->homogeneousDepth)
        {
            return glm::vec2(0.F, z / depth);
        }
        return glm::vec2(0.F, 2.F * z / (depth + 1.F));
    }

    glm::mat4 Math::frustum(float left, float right, float bottom, float top, float near, float far) noexcept
    {
        // glm is configured with GLM_FORCE_DEPTH_ZERO_TO_ONE, remap z to [-1, 1] when the backend needs it
        auto proj = glm::frustum(left, right, bottom, top, near, far);
        if(bgfx::getCaps()->homogeneousDepth)
        {
            proj = glm::translate(glm::vec3(0, 0, -1)) * glm::scale(glm::vec3(1, 1, 2)) * proj;
        }
        return proj;
    }

    glm::mat4 Math::frustum(const glm::vec2& bottomLeft, const glm::vec2& topRight, float near, float far) noexcept
    {
        return frustum(bottomLeft.x, topRight.x, bottomLeft.y, topRight.y, near, far);
    }

    glm::mat4 Math::changeProjDepth(const glm::mat4& proj, float near, float far) noexcept
    {
        float const fov = 2.0F * atan(1.0F / proj[1][1]);
        float const aspectRatio = proj[1][1] / proj[0][0];
        return perspective(fov, aspectRatio, near, far);
    }

    bool Math::almostEqualAngle(float a, float b, float threshold) noexcept
    {
        // the distance between the angles on the circle, a - b = 2pi is the same angle
        auto const p = glm::two_pi<float>();
        auto const d = std::fmod(std::abs(a - b), p);
        return std::min(d, p - d) <= threshold;
    }

    glm::quat Math::quatLookAt(const glm::vec3& direction, const glm::vec3& up, float threshold) noexcept
    {
        auto const normDir = glm::normalize(direction);
        auto const normUp = glm::normalize(up);
        glm::vec3 fixedUp = normUp;
        float angle = glm::angle(normDir, fixedUp);
        auto const p = glm::pi<float>();
        if(angle < threshold || angle > p - threshold)
        {
            fixedUp = glm::vec3(0.0F, 0.0F, 1.0F);
            angle = glm::angle(normDir, fixedUp);
            if(angle < threshold || angle > p - threshold)
            {
                fixedUp = glm::vec3(1.0F, 0.0F, 0.0F);
            }
        }
        return glm::quatLookAt(normDir, fixedUp);
    }

    glm::vec3 Math::getAlongNormal(const glm::vec3& normal) noexcept
    {
        static const glm::vec3 yaxis(0, 1, 0);
        static const glm::vec3 zaxis(0, 0, 1);
        auto const n = glm::normalize(normal);
        // any axis that is not (almost) parallel to the normal, so the cross product is not zero
        auto const candidate = std::abs(glm::dot(n, yaxis)) < 0.999F ? yaxis : zaxis;
        return glm::cross(n, candidate);
    }

    glm::mat4 Math::transform(const glm::vec3& pos, const glm::quat& rot, const glm::vec3& scale) noexcept
    {
        return glm::translate(pos) * glm::mat4_cast(rot) * glm::scale(scale);
    }

    bool Math::decompose(const glm::mat4& trans, glm::vec3& pos, glm::quat& rot, glm::vec3& scale) noexcept
    {
        glm::vec3 skew{};
        glm::vec4 perspective{};
        glm::decompose(trans, scale, rot, pos, skew, perspective);
        // TODO: check skew == [0, 0, 0] && persp == [0, 0, 0, 1]
        return true;
    }

    float Math::distance(const glm::quat& rot1, const glm::quat& rot2) noexcept
    {
        float v = glm::dot(rot1, rot2);
        v = clamp(v, -1.0F, 1.0F);
        return 2.F * std::acos(std::abs(v));
    }

    glm::vec3 Math::moveTowards(const glm::vec3& current, const glm::vec3& target, float maxDistanceDelta) noexcept
    {
        auto const delta = target - current;
        auto const dist = glm::length(delta);

        if(std::abs(dist) <= maxDistanceDelta)
        {
            return target;
        }
        float const t = std::min(1.0F, maxDistanceDelta / dist);
        return current + lerp(glm::vec3(0), delta, t);
    }

    glm::vec3 Math::rotateTowards(const glm::vec3& current, const glm::vec3& target, float maxRadiansDelta, float /*maxDistanceDelta*/) noexcept
    {
        // TODO: check this works OK, has not been tested
        auto const normCurrent = glm::normalize(current);
        auto const normTarget = glm::normalize(target);

        float dot = glm::dot(normCurrent, normTarget);
        dot = clamp(dot, -1.0F, 1.0F);
        float const angle = std::acos(dot);
        if(std::abs(angle) < maxRadiansDelta)
        {
            return normTarget;
        }
        float const t = std::min(1.0F, maxRadiansDelta / angle);

        glm::quat currentQuat(normCurrent);
        glm::quat const targetQuat(normTarget);
        currentQuat = glm::slerp(currentQuat, targetQuat, t);

        return currentQuat * glm::vec3(0.0F, 0.0F, 1.0F);
    }

    glm::quat Math::rotateTowards(const glm::quat& current, const glm::quat& target, float maxRadiansDelta) noexcept
    {
        auto const dist = distance(current, target);
        if(std::abs(dist) < maxRadiansDelta)
        {
            return target;
        }

        float const t = std::min(1.0F, maxRadiansDelta / dist);
        return glm::slerp(current, target, t);

        return target;
    }

    glm::vec3 Math::cubeDirection(
        uint32_t face,
        uint32_t x,
        uint32_t y,
        uint32_t size) noexcept
    {
        float const a = (2.0F * (static_cast<float>(x) + 0.5F) / static_cast<float>(size)) - 1.0F;
        float const b = (2.0F * (static_cast<float>(y) + 0.5F) / static_cast<float>(size)) - 1.0F;

        return cubeDirection(face, glm::vec2(a, b));
    }

    glm::vec3 Math::cubeDirection(
        uint32_t face,
        const glm::vec2& uv) noexcept
    {
        switch(face)
        {
        case 0:
            return glm::normalize(glm::vec3(1.0F, -uv.y, -uv.x)); // +X
        case 1:
            return glm::normalize(glm::vec3(-1.0F, -uv.y, uv.x)); // -X
        case 2:
            return glm::normalize(glm::vec3(uv.x, 1.0F, uv.y)); // +Y
        case 3:
            return glm::normalize(glm::vec3(uv.x, -1.0F, -uv.y)); // -Y
        case 4:
            return glm::normalize(glm::vec3(uv.x, -uv.y, 1.0F)); // +Z
        case 5:
            return glm::normalize(glm::vec3(-uv.x, -uv.y, -1.0F)); // -Z
        default:
            return {};
        }
    }

    glm::vec2 Math::equirectangularUV(const glm::vec3& dir) noexcept
    {
        constexpr auto pi = glm::pi<float>();

        return {
            (std::atan2(dir.z, dir.x) / (2.0F * pi)) + 0.5F,
            0.5F - (std::asin(glm::clamp(dir.y, -1.0F, 1.0F)) / pi)};
    }

    glm::vec3 directionFromPitchYaw(const glm::vec2& pitchYaw) noexcept
    {
        const float cosPitch = std::cos(pitchYaw.x);

        return {
            cosPitch * std::sin(pitchYaw.y),
            std::sin(pitchYaw.x),
            -cosPitch * std::cos(pitchYaw.y)};
    }
} // namespace darmok
