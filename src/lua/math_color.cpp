#include "lua/glm.hpp"
#include "lua/math.hpp"
#include <cstdint>
#include <darmok/color.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/stream.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>

namespace darmok
{
    void LuaMath::bindColor(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto color = luabridge::getGlobalNamespace(L).beginClass<Color>("Color", luaClassOptions);
            color.addConstructor(luaFactory<Color>([](uint8_t r, uint8_t g, uint8_t b, uint8_t a) -> Color
            {
                return {r, g, b, a};
            }),
                                 luaFactory<Color>([](uint8_t r, uint8_t g, uint8_t b) -> Color
            {
                return {r, g, b, Colors::getMaxValue()};
            }));
            luaAdd(color, "r", &Color::r);
            luaAdd(color, "g", &Color::g);
            luaAdd(color, "b", &Color::b);
            luaAdd(color, "a", &Color::a);
            luaAddStaticValue(color, "black", Colors::black());
            luaAddStaticValue(color, "white", Colors::white());
            luaAddStaticValue(color, "red", Colors::red());
            luaAddStaticValue(color, "green", Colors::green());
            luaAddStaticValue(color, "blue", Colors::blue());
            luaAddStaticValue(color, "yellow", Colors::yellow());
            luaAddStaticValue(color, "cyan", Colors::cyan());
            luaAddStaticValue(color, "magenta", Colors::magenta());
            luaAdd(color, "norm", luaResolve<glm::vec4(const Color&)>(Colors::normalize));
            luaAdd(color, "to_num", luaResolve<uint32_t(const Color&)>(&Colors::toNumber));
            LuaGlm::configUsertype<Color>(color);

            auto color3 = luabridge::getGlobalNamespace(L).beginClass<Color3>("Color3", luaClassOptions);
            color3.addConstructor<void(uint8_t, uint8_t, uint8_t)>();
            luaAdd(color3, "r", &Color3::r);
            luaAdd(color3, "g", &Color3::g);
            luaAdd(color3, "b", &Color3::b);
            luaAddStaticValue(color3, "black", Colors::black3());
            luaAddStaticValue(color3, "white", Colors::white3());
            luaAddStaticValue(color3, "red", Colors::red3());
            luaAddStaticValue(color3, "green", Colors::green3());
            luaAddStaticValue(color3, "blue", Colors::blue3());
            luaAddStaticValue(color3, "yellow", Colors::yellow3());
            luaAddStaticValue(color3, "cyan", Colors::cyan3());
            luaAddStaticValue(color3, "magenta", Colors::magenta3());
            luaAdd(color3, "norm", luaResolve<glm::vec3(const Color3&)>(Colors::normalize));
            luaAdd(color3, "to_num", luaResolve<uint32_t(const Color3&)>(&Colors::toNumber));
            LuaGlm::configUsertype<Color3>(color3);
        });
    }
} // namespace darmok
