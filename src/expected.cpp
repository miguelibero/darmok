#include <darmok/expected.hpp>

#include <print>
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
        try
        {
            std::println(stderr, "{}", msg);
        }
        catch (...)
        {
            // ignore errors when logging
        }
        bx::debugOutput(bx::StringView{msg.data(), static_cast<int32_t>(msg.size())});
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
}
