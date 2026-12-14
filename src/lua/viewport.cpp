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
    luabridge::Result LuaViewportStack::push(lua_State* L, const Viewport& value)
    {
        return luabridge::detail::UserdataValue<Viewport>::push(L, value);
    }

    LuaViewportStack::ReturnType LuaViewportStack::get(lua_State* L, int index)
    {
        if(lua_istable(L, index))
        {
            auto const table = LuaRef::fromStack(L, index);
            auto const size = table.length();
            if(size == 4)
            {
                return Viewport{LuaGlm::tableGet<glm::uvec4>(table)};
            }
            if(size == 2)
            {
                return Viewport{LuaGlm::tableGet<glm::uvec2>(table)};
            }
            return Viewport{};
        }
        auto result = luabridge::detail::Userdata::get<Viewport>(L, index, true);
        if(!result)
        {
            return result.error();
        }
        if(*result == nullptr)
        {
            return luabridge::makeErrorCode(luabridge::ErrorCode::InvalidTypeCast);
        }
        return **result;
    }

    bool LuaViewportStack::isInstance(lua_State* L, int index)
    {
        return lua_istable(L, index) || luabridge::detail::Userdata::isInstance<Viewport>(L, index);
    }

    void LuaViewport::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<Viewport>("Viewport", luaClassOptions);
        cls.addConstructor(luaConstructor<Viewport>(),
                           luaConstructor<Viewport, const glm::uvec2&, const glm::uvec2&>(),
                           luaConstructor<Viewport, const glm::uvec2&>(),
                           luaConstructor<Viewport, const glm::uvec4&>(),
                           luaConstructor<Viewport, glm::uint, glm::uint, glm::uint, glm::uint>());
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
        cls.addFunction("ortho", [](const Viewport& vp, const glm::vec2& center)
        {
            return vp.ortho(center);
        }, [](const Viewport& vp, const glm::vec2& center, float near, float far)
        {
            return vp.ortho(center, near, far);
        });
    }
} // namespace darmok
