#include <catch2/catch_test_macros.hpp>
#include <darmok/string.hpp>
#include <regex>

namespace darmok::tests
{
    TEST_CASE("string split keeps the last part", "[string]")
    {
        auto parts = StringUtils::split(',', "a,b");
        REQUIRE(parts == std::vector<std::string>{ "a", "b" });
        parts = StringUtils::split(',', "ab,c");
        REQUIRE(parts == std::vector<std::string>{ "ab", "c" });
        parts = StringUtils::split(',', "");
        REQUIRE(parts.empty());
        parts = StringUtils::split(";", ".png;.x");
        REQUIRE(parts == std::vector<std::string>{ ".png", ".x" });
        parts = StringUtils::split("", "abc");
        REQUIRE(parts == std::vector<std::string>{ "abc" });
    }

    TEST_CASE("glob to regex", "[string]")
    {
        std::regex re{ StringUtils::globToRegex("a*.p(n)g") };
        REQUIRE(std::regex_search("abc.p(n)g", re));
        REQUIRE(!std::regex_search("xabc.p(n)g", re));
        REQUIRE(!std::regex_search("abc.pnng", re));
    }

    TEST_CASE("regex replace", "[string]")
    {
        std::regex re{ "[0-9]+" };
        std::string str = "a1b22c333";
        auto changed = StringUtils::regexReplace(str, re, [](const std::smatch& m, std::string& repl)
        {
            repl = "<" + m.str(0) + ">";
            return true;
        });
        REQUIRE(changed);
        REQUIRE(str == "a<1>b<22>c<333>");

        // a callback that declines must not stop the search or loop forever
        str = "1a22";
        changed = StringUtils::regexReplace(str, re, [](const std::smatch& m, std::string& repl)
        {
            if (m.str(0) == "1")
            {
                return false;
            }
            repl = "X";
            return true;
        });
        REQUIRE(changed);
        REQUIRE(str == "1aX");

        str = "abc";
        REQUIRE(!StringUtils::regexReplace(str, re, [](const std::smatch&, std::string&) { return true; }));
    }
} // namespace darmok::tests
