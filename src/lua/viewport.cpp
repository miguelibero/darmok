#include "lua/viewport.hpp"
#include "lua/glm.hpp"
#include <darmok/viewport.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <glm/ext/vector_uint4.hpp>
#include <glm/fwd.hpp>
#include <optional>
#include <variant>

namespace darmok
{
    void LuaTableInit<Viewport>::run(Viewport& val, const sol::table& table)
    {
        if(table.size() == 4)
        {
            glm::uvec4 vec;
            LuaGlm::tableInit(vec, table);
            val = vec;
        }
        else if(table.size() == 2)
        {
            glm::uvec2 vec;
            LuaGlm::tableInit(vec, table);
            val = vec;
        }
        else
        {
            val = Viewport();
        }
    }

    void LuaViewport::bind(sol::state_view& lua)
    {
        lua.new_usertype<Viewport>("Viewport",
                                   sol::factories(
                                       []
                                       {
                                           return Viewport();
                                       },
                                       [](const LuaTableArg<glm::uvec2>& size, const LuaTableArg<glm::uvec2>& origin)
                                       {
                                           return Viewport(size, origin);
                                       },
                                       [](const LuaTableArg<glm::uvec2>& size)
                                       {
                                           return Viewport(size);
                                       },
                                       [](const LuaTableArg<glm::uvec4>& values)
                                       {
                                           return Viewport(values);
                                       },
                                       [](glm::uint x, glm::uint y, glm::uint w, glm::uint h)
                                       {
                                           return Viewport(x, y, w, h);
                                       }),
                                   "size", &Viewport::size,
                                   "origin", &Viewport::origin,
                                   "values", sol::property(&Viewport::getValues, &Viewport::setValues),
                                   "viewport_to_screen_point", &Viewport::viewportToScreenPoint,
                                   "screen_to_viewport_point", &Viewport::screenToViewportPoint,
                                   "project", &Viewport::project,
                                   "unproject", &Viewport::unproject,
                                   "ortho", sol::overload([](const Viewport& vp, const LuaTableArg<glm::vec2>& center)
                                                          { return vp.ortho(center); }, [](const Viewport& vp, const LuaTableArg<glm::vec2>& center, float near, float far)
                                                          { return vp.ortho(center, near, far); }));
    }
} // namespace darmok