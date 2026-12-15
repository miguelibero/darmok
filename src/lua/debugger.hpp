#pragma once

#include <cstdint>

struct lua_State;

namespace darmok
{
    // Debug Adapter Protocol server for luau that runs in the vm thread
    bool luauDebuggerStart(lua_State* L, uint16_t port, bool waitForClient);

    void luauDebuggerPoll();

    void luauDebuggerDetach();

    void luauDebuggerStop();
} // namespace darmok
