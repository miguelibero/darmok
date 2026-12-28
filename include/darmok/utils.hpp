#pragma once

#include <darmok/export.h>

#include <filesystem>
#include <functional>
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

    template <typename F = std::function<void()>>
    class [[nodiscard("Finally must be stored to remain active")]] Finally final
    {
      public:
        Finally() noexcept(std::is_nothrow_default_constructible_v<F>)
            requires std::is_default_constructible_v<F>
        = default;

        template <typename Fn>
            requires std::is_constructible_v<F, Fn&&>
        explicit Finally(Fn&& func) noexcept(std::is_nothrow_constructible_v<F, Fn&&>)
            : _func{std::forward<Fn>(func)}, _active{true}
        {
        }

        ~Finally() noexcept
        {
            if(_active)
            {
                std::invoke(_func);
            }
        }

        Finally(const Finally&) = delete;
        Finally& operator=(const Finally&) = delete;

        Finally(Finally&& other) noexcept(std::is_nothrow_move_constructible_v<F>)
            : _func{std::move(other._func)}, _active{std::exchange(other._active, false)}
        {
        }

        template <typename OtherF>
            requires std::is_constructible_v<F, OtherF&&>
        Finally(Finally<OtherF>&& other) noexcept(std::is_nothrow_constructible_v<F, OtherF&&>)
            : _func{std::move(other._func)}, _active{std::exchange(other._active, false)}
        {
        }

        Finally& operator=(Finally&& other) noexcept(std::is_nothrow_move_assignable_v<F>)
            requires std::is_move_assignable_v<F>
        {
            if(this != &other)
            {
                _func = std::move(other._func);
                _active = std::exchange(other._active, false);
            }
            return *this;
        }

        template <typename OtherF>
            requires std::is_assignable_v<F&, OtherF&&>
        Finally& operator=(Finally<OtherF>&& other) noexcept(std::is_nothrow_assignable_v<F&, OtherF&&>)
        {
            _func = std::move(other._func);
            _active = std::exchange(other._active, false);
            return *this;
        }

        void release() noexcept
        {
            _active = false;
        }

      private:
        template <typename>
        friend class Finally;

        F _func;
        bool _active{false};
    };

    template <typename F>
    Finally(F&&) -> Finally<std::decay_t<F>>;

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
} // namespace std
