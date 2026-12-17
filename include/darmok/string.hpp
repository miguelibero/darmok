#pragma once

#include <darmok/expected.hpp>
#include <darmok/export.h>

#include <format>
#include <optional>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include <magic_enum/magic_enum.hpp>
#include <nlohmann/json.hpp>

namespace darmok
{
    namespace StringUtils
    {
        // StringUtils::format that does not throw, returns the unformatted format string if formatting fails
        template <typename... Args>
        [[nodiscard]] std::string format(std::format_string<Args...> fmt, Args&&... args) noexcept
        {
            try
            {
                return std::format(fmt, std::forward<Args>(args)...);
            }
            catch(const std::format_error& err)
            {
                return std::string{fmt.get()} + ": " + err.what();
            }
        }

        [[nodiscard]] std::string toLower(std::string_view sv) noexcept;
        [[nodiscard]] std::string toUpper(std::string_view sv) noexcept;
        [[nodiscard]] bool contains(std::string_view sv, std::string_view part) noexcept;
        [[nodiscard]] bool contains(std::string_view sv, std::string_view::value_type part) noexcept;
        size_t replace(std::string& str, std::string_view src, std::string_view dst) noexcept;
        size_t replace(std::string& str, char src, char dst) noexcept;

        [[nodiscard]] std::vector<std::string> splitWords(std::string_view sv) noexcept;
        [[nodiscard]] std::vector<std::string> split(char sep, std::string_view sv) noexcept;
        [[nodiscard]] std::vector<std::string> split(std::string_view sep, std::string_view sv) noexcept;
        void camelCaseToHumanReadable(std::string& str) noexcept;

        template <typename Iter, typename Callback>
        [[nodiscard]] std::string join(std::string_view sep, Iter begin, Iter end, Callback&& callback) noexcept
        {
            std::ostringstream out;
            auto itr = begin;
            while(itr != end)
            {
                if(itr != begin)
                {
                    out << sep;
                }
                out << callback(*itr);
                ++itr;
            }
            return out.str();
        }

        template <typename Iter>
        [[nodiscard]] std::string join(std::string_view sep, Iter begin, Iter end) noexcept
        {
            return join(sep, begin, end, [](auto& elm)
            {
                return elm;
            });
        }

        template <typename Container>
        [[nodiscard]] std::string join(std::string_view sep, const Container& elements) noexcept
        {
            return join(sep, elements.begin(), elements.end());
        }

        template <typename Container>
        [[nodiscard]] std::string joinErrors(const Container& errors) noexcept
        {
            return join("\n", errors);
        }

        template <typename Container>
        [[nodiscard]] expected<void, std::string> joinExpectedErrors(const Container& errors) noexcept
        {
            if(!errors.empty())
            {
                return unexpected{joinErrors(errors)};
            }
            return {};
        }

        [[nodiscard]] bool containsGlobPattern(std::string_view sv) noexcept;
        [[nodiscard]] std::string globToRegex(std::string_view glob) noexcept;

        [[nodiscard]] std::string_view trimLeft(std::string_view str) noexcept;
        [[nodiscard]] std::string_view trimRight(std::string_view str) noexcept;
        [[nodiscard]] std::string_view trim(std::string_view str) noexcept;

        [[nodiscard]] expected<std::u32string, std::string> toUtf32(std::string_view str) noexcept;
        [[nodiscard]] expected<char32_t, std::string> toUtf32Char(std::string_view str) noexcept;
        [[nodiscard]] expected<std::string, std::string> toUtf8(std::u32string_view str) noexcept;
        [[nodiscard]] expected<std::string, std::string> toUtf8(char32_t chr) noexcept;

        template <typename Callback>
        bool regexReplace(std::string& str, const std::regex& pattern, Callback&& callback)
        {
            // the search continues after every match, replaced or not
            size_t offset = 0;
            auto changed = false;
            std::smatch match;
            while(offset <= str.size() && std::regex_search(str.cbegin() + offset, str.cend(), match, pattern))
            {
                const size_t pos = offset + static_cast<size_t>(match.position(0));
                const auto len = static_cast<size_t>(match.length(0));
                std::string repl;
                if(callback(match, repl))
                {
                    str.replace(pos, len, repl);
                    offset = pos + repl.length();
                    changed = true;
                }
                else
                {
                    offset = pos + len;
                }
                if(len == 0)
                {
                    // an empty match must not stop the search from advancing
                    ++offset;
                }
            }
            return changed;
        }

        template <typename T>
        [[nodiscard]] std::string_view getEnumName(T val) noexcept
        {
            return magic_enum::enum_name(val);
        }

        template <typename T>
        [[nodiscard]] std::optional<T> readEnum(std::string_view name, std::string_view removePrefix = {}, std::string_view addPrefix = {}) noexcept
        {
            std::string_view view{name};
            if(!removePrefix.empty() && view.starts_with(removePrefix))
            {
                view.remove_prefix(removePrefix.size());
            }
            std::string fname;
            if(!addPrefix.empty() && !view.starts_with(addPrefix))
            {
                fname = std::string{addPrefix};
            }
            fname.append(view);
            return magic_enum::enum_cast<T>(fname, magic_enum::case_insensitive);
        }

        template <typename T>
        [[nodiscard]] std::unordered_map<T, std::string> getEnumValues()
        {
            std::unordered_map<T, std::string> values;
            auto const prefix = std::string{magic_enum::enum_type_name<T>()} + "_";
            for(auto const value : magic_enum::enum_values<T>())
            {
                std::string name{magic_enum::enum_name(value)};
                if(name.starts_with(prefix))
                {
                    name = name.substr(prefix.size());
                }
                values[value] = std::move(name);
            }
            return values;
        }

        expected<nlohmann::json, std::string> parseJson(std::string_view input) noexcept;
        expected<nlohmann::ordered_json, std::string> parseOrderedJson(std::string_view input) noexcept;
    }; // namespace StringUtils
} // namespace darmok
