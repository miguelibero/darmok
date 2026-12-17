#include <darmok/expected.hpp>

#include <bx/debug.h>
#include <bx/string.h>

namespace darmok
{
    unexpected<std::string> prefixError(std::string_view prefix, const std::string& error) noexcept
    {
        return unexpected<std::string>{std::string(prefix) + ": " + error};
    }

    void logError(std::string_view msg) noexcept
    {
        std::string fmsg{msg};
        fmsg += "\n";
        bx::debugOutput(bx::StringView{fmsg.data(), static_cast<int32_t>(fmsg.size())});
    }

    void logError(std::string_view msg, std::string_view prefix) noexcept
    {
        if(prefix.empty())
        {
            logError(msg);
        }
        else
        {
            logError(std::string(prefix) + ": " + std::string{msg});
        }
    }
} // namespace darmok
