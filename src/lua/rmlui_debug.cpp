#include "lua/utils.hpp"
#include <darmok/optional_ref.hpp>
#include <functional>
#ifdef _DEBUG

#include "lua/protobuf.hpp"
#include "lua/rmlui.hpp"
#include "lua/rmlui_debug.hpp"

#include <darmok/app.hpp>
#include <darmok/rmlui.hpp>
#include <darmok/rmlui_debug.hpp>

namespace darmok
{
    RmluiDebuggerComponent* LuaRmluiDebuggerComponent::addAppComponent1(App& app)
    {
        return &LuaUtils::unwrapExpected(app.addComponent<RmluiDebuggerComponent>()).get();
    }

    RmluiDebuggerComponent* LuaRmluiDebuggerComponent::addAppComponent2(App& app, const Definition& def)
    {
        return &LuaUtils::unwrapExpected(app.addComponent<RmluiDebuggerComponent>(def)).get();
    }

    RmluiDebuggerComponent* LuaRmluiDebuggerComponent::getAppComponent(App& app)
    {
        return app.getComponent<RmluiDebuggerComponent>().ptr();
    }

    void LuaRmluiDebuggerComponent::bind(lua_State* L)
    {
        LuaProtobufUtils::beginClass<RmluiDebuggerComponent::Definition>(L, "RmluiDebuggerComponentDefinition");

        auto cls = luabridge::getGlobalNamespace(L).beginClass<RmluiDebuggerComponent>("RmluiDebuggerComponent", luaClassOptions);
        cls.addFunction("toggle", &RmluiDebuggerComponent::toggle);
        cls.addProperty("enabled", &RmluiDebuggerComponent::isEnabled);
        cls.addStaticFunction("get_app_component", &LuaRmluiDebuggerComponent::getAppComponent);
        cls.addStaticFunction("add_app_component", &LuaRmluiDebuggerComponent::addAppComponent1, &LuaRmluiDebuggerComponent::addAppComponent2);
    }
} // namespace darmok

#endif
