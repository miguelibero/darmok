#pragma once

#include <darmok/app.hpp>
#include <darmok/export.h>
#include <memory>
#include <sol/sol.hpp>

namespace darmok
{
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