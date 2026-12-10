#include <darmok/viewport.hpp>
#include <darmok/math.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/component_wise.hpp>
#include <bx/math.h>
#include <stdexcept>
#include <bgfx/bgfx.h>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/ext/vector_int4.hpp>
#include <glm/ext/vector_uint4.hpp>
#include <glm/fwd.hpp>

namespace darmok
{
    Viewport::Viewport() noexcept
        : size{ 1 }
        , origin{ 0 }
    {
    }

    Viewport::Viewport(const glm::uvec2& size, const glm::uvec2& origin) noexcept
        : size{ size }
        , origin{ origin }
    {
    }

    Viewport::Viewport(const glm::uvec4& values) noexcept
        : size{ values[2], values[3] }
        , origin{values[0], values[1] }
    {
    }

    Viewport::Viewport(glm::uint x, glm::uint y, glm::uint w, glm::uint h) noexcept
        : size{ w, h }
        , origin{ x, y }
    {
    }

    Viewport Viewport::operator*(const glm::vec4& factor) const noexcept
    {
        Viewport vp(*this);
        vp *= factor;
        return vp;
    }

    Viewport& Viewport::operator*=(const glm::vec4& factor) noexcept
    {
        glm::vec2 const forigin{factor.x, factor.y};
        glm::vec2 const fsize{factor.z, factor.w};
        origin += forigin * glm::vec2{size};
        size *= fsize;
        return *this;
    }

    float Viewport::getAspectRatio() const noexcept
    {
        return static_cast<float>(size.x) / size.y;
    }

    glm::ivec4 Viewport::getValues() const noexcept
    {
        return glm::ivec4{ origin.x, origin.y, size.x, size.y };
    }

    Viewport& Viewport::setValues(const glm::ivec4& values) noexcept
    {
        origin.x = values[0];
        origin.y = values[1];
        size.x = values[2];
        size.y = values[3];
        return *this;
    }

    glm::vec2 Viewport::screenToViewportPoint(const glm::vec2& point) const noexcept
    {
        return (point - glm::vec2{ origin }) / glm::vec2{ size };
    }

    glm::vec2 Viewport::viewportToScreenPoint(const glm::vec2& point) const noexcept
    {
        return glm::vec2{ origin } + (point * glm::vec2{ size });
    }

    glm::vec2 Viewport::viewportToScreenDelta(const glm::vec2& delta) const noexcept
    {
        return delta * glm::vec2{ size };
    }

    glm::vec2 Viewport::screenToViewportDelta(const glm::vec2& delta) const noexcept
    {
        return delta / glm::vec2{ size };
    }

    glm::vec2 Viewport::project(const glm::vec2& point) const noexcept
    {
        auto const p = (point * 0.5F) + 0.5F;
        return viewportToScreenPoint(p);
    }

    glm::vec2 Viewport::unproject(const glm::vec2& point) const noexcept
    {
        auto const p = screenToViewportPoint(point);
        return (p * 2.F) - 1.F;
    }

    void Viewport::configureView(bgfx::ViewId viewId) const noexcept
    {
        bgfx::setViewRect(viewId, origin.x, origin.y, size.x, size.y);
    }

    glm::mat4 Viewport::ortho(const glm::vec2& center, float near, float far) const noexcept
    {
        glm::vec2 const a{origin};
        glm::vec2 const s{size};
        auto const botLeft = a - (center * s);
        auto const topRight = a + ((glm::vec2{1} - center) * s);
        return Math::ortho(botLeft, topRight, near, far);
    }
}