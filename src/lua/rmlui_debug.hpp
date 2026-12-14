#pragma once

#ifdef _DEBUG

#include "lua/lua.hpp"
#include <darmok/optional_ref.hpp>

namespace darmok
{
    class App;
    class RmluiDebuggerComponent;

    namespace protobuf
    {
        class RmluiDebuggerComponent;
    }

    class LuaRmluiDebuggerComponent final
    {
      public:
        static void bind(lua_State* L);

      private:
        using Definition = protobuf::RmluiDebuggerComponent;

        static RmluiDebuggerComponent* addAppComponent1(App& app);
        static RmluiDebuggerComponent* addAppComponent2(App& app, const Definition& def);
        static RmluiDebuggerComponent* getAppComponent(App& app);
    };
} // namespace darmok

#endif