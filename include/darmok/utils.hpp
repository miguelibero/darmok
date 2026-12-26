#pragma once

#include <darmok/export.h>

#include <filesystem>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <bx/error.h>
#include <entt/entt.hpp>

namespace darmok
{
    template <typename E>
    [[nodiscard]] constexpr auto toUnderlying(E e) noexcept
    {
        return static_cast<std::underlying_type_t<E>>(e);
    }

    template <typename F>
    class Finally final
    {
      public:
        explicit Finally(F&& func) noexcept
            : _func{std::move(func)}
        {
        }

        ~Finally() noexcept
        {
            _func();
        }

        Finally(const Finally&) = delete;
        Finally& operator=(const Finally&) = delete;

      private:
        F _func;
    };

    [[nodiscard]] std::optional<std::string> checkError(bx::Error const& err) noexcept;

    class DARMOK_EXPORT RandomGenerator final
    {
      public:
        RandomGenerator(uint32_t seed) noexcept;

        template <typename T>
        T operator()() noexcept
        {
            _seed = hash(_seed);
            return (T)_seed / (T)UINT32_MAX;
        }

      private:
        uint32_t _seed;

        static uint32_t hash(uint32_t input) noexcept;
    };

    namespace DARMOK_EXPORT Exec
    {
        struct Result final
        {
            std::string out;
            std::string err;
            int returnCode;
        };

        using Arg = std::variant<const char*, std::string, std::filesystem::path>;
        Result run(const std::vector<Arg>& args, const std::filesystem::path& path = "");
        std::string argsToString(const std::vector<Arg>& args);
    }; // namespace DARMOK_EXPORT Exec

    std::filesystem::path getTempPath(std::string_view prefix = "") noexcept;

    inline void hashCombine(std::size_t const& seed)
    {
    }

    template <typename T, typename... Rest>
    inline void hashCombine(std::size_t& seed, const T& v, Rest... rest)
    {
        seed ^= std::hash<T>{}(v) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        hashCombine(seed, rest...);
    }

    inline entt::id_type idTypeCombine(entt::id_type seed, entt::id_type other)
    {
        seed ^= other + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        return seed;
    }

    entt::id_type getPtrId(const void* ptr) noexcept;

} // namespace darmok

namespace std
{
    template <typename F, typename S>
    struct hash<pair<F, S>>
    {
        std::size_t operator()(const pair<F, S>& key) const noexcept
        {
            size_t hash = 0;
            darmok::hashCombine(hash, key.first);
            darmok::hashCombine(hash, key.second);
            return hash;
        }
    };

    template <typename... Ts>
    struct hash<tuple<Ts...>>
    {
        std::size_t operator()(const tuple<Ts...>& key) const noexcept
        {
            std::size_t hash = 0;
            std::apply([&hash](const auto&... values)
            {
                (darmok::hashCombine(hash, values), ...);
            }, key);
            return hash;
        }
    };
}


