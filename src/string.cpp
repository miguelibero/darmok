#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <darmok/expected.hpp>
#include <darmok/string.hpp>
#include <exception>
#include <iterator>
#include <nlohmann/json_fwd.hpp>
#include <sstream>
#include <string>
#include <string_view>
#include <utf8cpp/utf8.h>
#include <utf8cpp/utf8/checked.h>
#include <utility>
#include <vector>

namespace darmok::StringUtils
{
    std::string toLower(std::string_view sv) noexcept
    {
        std::string s{sv};
        std::ranges::transform(s, s.begin(),
                               [](unsigned char c)
                               { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    std::string toUpper(std::string_view sv) noexcept
    {
        std::string s{sv};
        std::ranges::transform(s, s.begin(),
                               [](unsigned char c)
                               { return static_cast<char>(std::toupper(c)); });
        return s;
    }

    bool contains(std::string_view sv, std::string_view part) noexcept
    {
        return sv.contains(part);
    }

    bool contains(std::string_view sv, std::string_view::value_type part) noexcept
    {
        return sv.contains(part);
    }

    std::vector<std::string> splitWords(std::string_view sv) noexcept
    {
        std::vector<std::string> words;
        std::stringstream ss;
        ss << sv;
        std::string word;
        while(ss >> word)
        {
            words.push_back(word);
        }
        return words;
    }

    std::vector<std::string> split(char sep, std::string_view sv) noexcept
    {
        std::vector<std::string> parts;
        size_t start = 0;
        size_t end = 0;
        while((end = sv.find(sep, start)) != std::string::npos)
        {
            parts.emplace_back(sv.substr(start, end - start));
            start = end + 1;
        }
        if(start < sv.size())
        {
            parts.emplace_back(sv.substr(start));
        }
        return parts;
    }

    std::vector<std::string> split(std::string_view sep, std::string_view sv) noexcept
    {
        std::vector<std::string> parts;
        if(sep.empty())
        {
            if(!sv.empty())
            {
                parts.emplace_back(sv);
            }
            return parts;
        }
        size_t start = 0;
        size_t end = 0;
        while((end = sv.find(sep, start)) != std::string::npos)
        {
            parts.emplace_back(sv.substr(start, end - start));
            start = end + sep.length();
        }
        if(start < sv.size())
        {
            parts.emplace_back(sv.substr(start));
        }
        return parts;
    }

    std::string_view trimLeft(std::string_view str) noexcept
    {
        const auto itr = std::ranges::find_if(str, [](unsigned char ch)
                                              { return !std::isspace(ch); });
        return {itr, str.end()};
    }

    std::string_view trimRight(std::string_view str) noexcept
    {
        auto const itr = std::find_if(str.rbegin(), str.rend(), [](unsigned char ch)
                                      { return !std::isspace(ch); });
        return {str.begin(), itr.base()};
    }

    std::string_view trim(std::string_view str) noexcept
    {
        return trimRight(trimLeft(str));
    }

    bool containsGlobPattern(std::string_view sv) noexcept
    {
        return contains(sv, '*') || contains(sv, '?');
    }

    std::string globToRegex(std::string_view glob) noexcept
    {
        std::ostringstream regex;
        regex << '^';
        for(char const c : glob)
        {
            switch(c)
            {
            case '*':
                regex << ".*";
                break;
            case '?':
                regex << '.';
                break;
            case '.':
            case '+':
            case '(':
            case ')':
            case '[':
            case ']':
            case '{':
            case '}':
            case '^':
            case '$':
            case '|':
            case '\\':
                regex << '\\' << c;
                break;
            default:
                regex << c;
                break;
            }
        }
        regex << '$';
        return regex.str();
    }

    size_t replace(std::string& str, std::string_view src, std::string_view dst) noexcept
    {
        if(src.empty())
        {
            return 0;
        }
        size_t startPos = 0;
        size_t count = 0;
        while((startPos = str.find(src, startPos)) != std::string::npos)
        {
            str.replace(startPos, src.length(), dst);
            startPos += dst.length();
            ++count;
        }
        return count;
    }

    size_t replace(std::string& str, char src, char dst) noexcept
    {
        size_t count = 0;
        for(char& ch : str)
        {
            if(ch == src)
            {
                ch = dst;
                ++count;
            }
        }
        return count;
    }

    expected<std::u32string, std::string> toUtf32(std::string_view str) noexcept
    {
        try
        {
            std::u32string result;
            utf8::utf8to32(str.begin(), str.end(), std::back_inserter(result));
            return result;
        }
        catch(const std::exception& ex)
        {
            return unexpected<std::string>{ex.what()};
        }
    }

    expected<std::string, std::string> toUtf8(std::u32string_view str) noexcept
    {
        try
        {
            std::string result;
            utf8::utf32to8(str.begin(), str.end(), std::back_inserter(result));
            return result;
        }
        catch(const std::exception& ex)
        {
            return unexpected<std::string>{ex.what()};
        }
    }

    expected<std::string, std::string> toUtf8(char32_t chr) noexcept
    {
        try
        {
            std::string str;
            utf8::utf32to8(&chr, &chr + 1, std::back_inserter(str));
            return str;
        }
        catch(const std::exception& ex)
        {
            return unexpected<std::string>{ex.what()};
        }
    }

    expected<char32_t, std::string> toUtf32Char(std::string_view str) noexcept
    {
        if(str.empty())
        {
            return 0;
        }
        try
        {
            auto itr = str.cbegin();
            return utf8::next(itr, str.cend());
        }
        catch(const std::exception& ex)
        {
            return unexpected<std::string>{ex.what()};
        }
    }

    void camelCaseToHumanReadable(std::string& str) noexcept
    {
        std::string result;
        result.reserve(str.size() + 5);
        for(size_t i = 0; i < str.size(); ++i)
        {
            auto const chr = str[i];
            if(i > 0 && (std::isupper(chr) != 0) && (std::islower(str[i - 1]) != 0))
            {
                result += ' ';
            }
            result += std::tolower(chr);
        }
        str = std::move(result);
    }

    expected<nlohmann::json, std::string> parseJson(std::string_view input) noexcept
    {
        try
        {
            return nlohmann::json::parse(input);
        }
        catch(const std::exception& ex)
        {
            return unexpected<std::string>{ex.what()};
        }
    }

    expected<nlohmann::ordered_json, std::string> parseOrderedJson(std::string_view input) noexcept
    {
        try
        {
            return nlohmann::ordered_json::parse(input);
        }
        catch(const std::exception& ex)
        {
            return unexpected<std::string>{ex.what()};
        }
    }
} // namespace darmok::StringUtils
