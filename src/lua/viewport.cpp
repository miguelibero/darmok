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
    void LuaTableInit<Viewport>::run(Viewport& val, const LuaRef& table)
    {
        auto const size = table.length();
        if(size == 4)
        {
            glm::uvec4 vec;
            LuaGlm::tableInit(vec, table);
            val = vec;
        }
        else if(size == 2)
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

    void LuaViewport::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<Viewport>("Viewport", luaClassOptions);
        cls.addConstructor(luaFactory<Viewport>([]
        {
            return Viewport();
        }),
                           luaFactory<Viewport>([](const LuaTableArg<glm::uvec2>& size, const LuaTableArg<glm::uvec2>& origin)
        {
            return Viewport(size, origin);
        }),
                           luaFactory<Viewport>([](const LuaTableArg<glm::uvec2>& size)
        {
            return Viewport(size);
        }),
                           luaFactory<Viewport>([](const LuaTableArg<glm::uvec4>& values)
        {
            return Viewport(values);
        }),
                           luaFactory<Viewport>([](glm::uint x, glm::uint y, glm::uint w, glm::uint h)
        {
            return Viewport(x, y, w, h);
        }));
        luaAdd(cls, "size", &Viewport::size);
        luaAdd(cls, "origin", &Viewport::origin);
        cls.addProperty("values", &Viewport::getValues, [](Viewport& vp, const glm::ivec4& values)
        {
            vp.setValues(values);
        });
        cls.addFunction("viewport_to_screen_point", &Viewport::viewportToScreenPoint);
        cls.addFunction("screen_to_viewport_point", &Viewport::screenToViewportPoint);
        cls.addFunction("project", &Viewport::project);
        cls.addFunction("unproject", &Viewport::unproject);
        cls.addFunction("ortho", [](const Viewport& vp, const LuaTableArg<glm::vec2>& center)
        {
            return vp.ortho(center);
        }, [](const Viewport& vp, const LuaTableArg<glm::vec2>& center, float near, float far)
        {
            return vp.ortho(center, near, far);
        });
    }
} // namespace darmok
