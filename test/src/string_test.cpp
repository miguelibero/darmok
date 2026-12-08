#include <catch2/catch_test_macros.hpp>
#include <darmok/string.hpp>
#include <regex>

using namespace darmok;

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
