#pragma once

#include <cstdint>

struct lua_State;

namespace darmok
{
    // Debug Adapter Protocol server for lua, luajit and luau that runs in the vm thread
    bool luaDebuggerStart(lua_State* L, uint16_t port, bool waitForClient);

    void luaDebuggerPoll();

    void luaDebuggerDetach();

    void luaDebuggerStop();
} // namespace darmok
