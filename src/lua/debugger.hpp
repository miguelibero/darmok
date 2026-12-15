#pragma once

#include <cstdint>
#include <string_view>

struct lua_State;

namespace darmok
{
    // Debug Adapter Protocol server for lua, luajit and luau that runs in the vm thread
    bool luaDebuggerStart(lua_State* L, std::string_view address, uint16_t port, bool waitForClient);

    void luaDebuggerPoll();

    void luaDebuggerDetach();

    void luaDebuggerStop();
} // namespace darmok
