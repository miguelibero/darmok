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
        tryLog([&]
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
            color.addProperty("r", &Color::r, &Color::r);
            color.addProperty("g", &Color::g, &Color::g);
            color.addProperty("b", &Color::b, &Color::b);
            color.addProperty("a", &Color::a, &Color::a);
            color.addStaticProperty("black", []()
            {
                return Colors::black();
            });
            color.addStaticProperty("white", []()
            {
                return Colors::white();
            });
            color.addStaticProperty("red", []()
            {
                return Colors::red();
            });
            color.addStaticProperty("green", []()
            {
                return Colors::green();
            });
            color.addStaticProperty("blue", []()
            {
                return Colors::blue();
            });
            color.addStaticProperty("yellow", []()
            {
                return Colors::yellow();
            });
            color.addStaticProperty("cyan", []()
            {
                return Colors::cyan();
            });
            color.addStaticProperty("magenta", []()
            {
                return Colors::magenta();
            });
            color.addFunction("norm", luaResolve<glm::vec4(const Color&)>(Colors::normalize));
            color.addFunction("to_num", luaResolve<uint32_t(const Color&)>(&Colors::toNumber));
            LuaGlm::configUsertype<Color>(color);

            auto color3 = luabridge::getGlobalNamespace(L).beginClass<Color3>("Color3", luaClassOptions);
            color3.addConstructor<void(uint8_t, uint8_t, uint8_t)>();
            color3.addProperty("r", &Color3::r, &Color3::r);
            color3.addProperty("g", &Color3::g, &Color3::g);
            color3.addProperty("b", &Color3::b, &Color3::b);
            color3.addStaticProperty("black", []()
            {
                return Colors::black3();
            });
            color3.addStaticProperty("white", []()
            {
                return Colors::white3();
            });
            color3.addStaticProperty("red", []()
            {
                return Colors::red3();
            });
            color3.addStaticProperty("green", []()
            {
                return Colors::green3();
            });
            color3.addStaticProperty("blue", []()
            {
                return Colors::blue3();
            });
            color3.addStaticProperty("yellow", []()
            {
                return Colors::yellow3();
            });
            color3.addStaticProperty("cyan", []()
            {
                return Colors::cyan3();
            });
            color3.addStaticProperty("magenta", []()
            {
                return Colors::magenta3();
            });
            color3.addFunction("norm", luaResolve<glm::vec3(const Color3&)>(Colors::normalize));
            color3.addFunction("to_num", luaResolve<uint32_t(const Color3&)>(&Colors::toNumber));
            LuaGlm::configUsertype<Color3>(color3);
        });
    }
} // namespace darmok
