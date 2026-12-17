#pragma once

#include <exception>
#include <expected>
#include <string>
#include <type_traits>
#include <functional>

namespace darmok
{
    template <class T, class E>
    using expected = std::expected<T, E>;

    template <class E>
    using unexpected = std::unexpected<E>;

    unexpected<std::string> prefixError(std::string_view prefix, const std::string& error) noexcept;
    void logError(std::string_view msg) noexcept;
    void logError(std::string_view msg, std::string_view prefix) noexcept;

    template <typename F>
    void tryLog(F&& func) noexcept
    {
        try
        {
            std::invoke(func);
        }
        catch(const std::exception& ex)
        {
            logError(ex.what());
        }
        catch(...)
        {
            logError("unknown exception");
        }
    }

    // runs a function returning an expected<T, std::string> and converts any thrown exception to an error
    template <typename F>
    [[nodiscard]] auto catchExceptions(F&& func) noexcept -> std::invoke_result_t<F>
    {
        try
        {
            return std::forward<F>(func)();
        }
        catch(const std::exception& ex)
        {
            return unexpected<std::string>{ex.what()};
        }
        catch(...)
        {
            return unexpected<std::string>{"unknown exception"};
        }
    }
} // namespace darmok

#define BASE_DARMOK_TRY_VALUE_PREFIX(value, failable, prefix, ret) \
    do                                                             \
    {                                                              \
        auto __res = (failable);                                   \
        if(!__res)                                                 \
            ret darmok::prefixError(prefix, __res.error());        \
        value = std::move(*__res);                                 \
    }                                                              \
    while(false)

#define BASE_DARMOK_TRY_VALUE(value, failable, ret)           \
    do                                                        \
    {                                                         \
        auto __res = (failable);                              \
        if(!__res)                                            \
            ret darmok::unexpected{std::move(__res).error()}; \
        value = std::move(*__res);                            \
    }                                                         \
    while(false)

#define BASE_DARMOK_TRY_PREFIX(failable, prefix, ret)       \
    do                                                      \
    {                                                       \
        auto __res = (failable);                            \
        if(!__res)                                          \
            ret darmok::prefixError(prefix, __res.error()); \
    }                                                       \
    while(false)

#define BASE_DARMOK_TRY(failable, ret)                        \
    do                                                        \
    {                                                         \
        auto __res = (failable);                              \
        if(!__res)                                            \
            ret darmok::unexpected{std::move(__res).error()}; \
    }                                                         \
    while(false)

// ---

#define DARMOK_TRY_VALUE_PREFIX(value, failable, prefix) BASE_DARMOK_TRY_VALUE_PREFIX(value, failable, prefix, return)
#define DARMOK_TRY_VALUE(value, failable) BASE_DARMOK_TRY_VALUE(value, failable, return)
#define DARMOK_TRY_PREFIX(failable, prefix) BASE_DARMOK_TRY_PREFIX(failable, prefix, return)
#define DARMOK_TRY(failable) BASE_DARMOK_TRY(failable, return)

#define DARMOK_CO_TRY_VALUE_PREFIX(value, failable, prefix) BASE_DARMOK_TRY_VALUE_PREFIX(value, failable, prefix, co_return)
#define DARMOK_CO_TRY_VALUE(value, failable) BASE_DARMOK_TRY_VALUE(value, failable, co_return)
#define DARMOK_CO_TRY_PREFIX(failable, prefix) BASE_DARMOK_TRY_PREFIX(failable, prefix, co_return)
#define DARMOK_CO_TRY(failable) BASE_DARMOK_TRY(failable, co_return)


#define DARMOK_LOG_TRY_PREFIX(failable, prefix)         \
    do                                                  \
    {                                                   \
        auto __res = (failable);                        \
        if(!__res)                                      \
            darmok::logError(__res.error(), prefix);    \
    }                                                   \
    while(false)

#define DARMOK_LOG_TRY(failable)                \
    do                                          \
    {                                           \
        auto __res = (failable);                \
        if(!__res)                              \
            darmok::logError(__res.error())     \
    }                                           \
    while(false)
