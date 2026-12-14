#pragma once

#include <darmok/app.hpp>
#include <darmok/export.h>
extern "C"
{
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}
#include <memory>

#include <LuaBridge/LuaBridge.h>

namespace darmok
{
    struct LuaStateDeleter final
    {
        void operator()(lua_State* L) const noexcept
        {
            if(L != nullptr)
            {
                lua_close(L);
            }
        }
    };

    // owns a lua state
    using LuaStatePtr = std::unique_ptr<lua_State, LuaStateDeleter>;

    class LuaAppDelegateImpl;

    class DARMOK_EXPORT LuaAppDelegate final : public IAppDelegate
    {
      public:
        LuaAppDelegate(App& app) noexcept;
        ~LuaAppDelegate() noexcept override;
        expected<int32_t, std::string> setup(const CmdArgs& args) noexcept override;
        expected<void, std::string> init() noexcept override;
        expected<void, std::string> earlyShutdown() noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        [[nodiscard]] expected<void, std::string> render() const noexcept override;

      protected:
      private:
        std::unique_ptr<LuaAppDelegateImpl> _impl;
    };
} // namespace darmok
