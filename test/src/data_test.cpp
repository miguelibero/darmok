#include <catch2/catch_test_macros.hpp>
#include <darmok/data.hpp>
#include <darmok/data_stream.hpp>

#include <nlohmann/json.hpp>

#include <cstring>
#include <sstream>
#include <string_view>

namespace darmok::tests
{
    TEST_CASE( "data can be serialized", "[data]" )
    {
        Data data;
        DataOutputStream out{ data };
        out << "{\"key\":42}";
        auto dataView = data.view(0, out.tellp());
        auto json = nlohmann::json::parse(DataInputStream{ dataView });
        REQUIRE(json["key"] == 42);
    }

    TEST_CASE("data view is read-only", "[data]")
    {
        Data data{ std::string_view{ "abcdef" } };
        const Data& constData = data;
        REQUIRE(DataView{ constData }.size() == 7);
        REQUIRE(constData.view(1, 2).stringView() == "bc");
        // out of range offsets and sizes are clamped
        REQUIRE(constData.view(100, 2).empty());
        REQUIRE(constData.stringView(4, 100) == std::string_view{ "ef\0", 3 });
    }

    TEST_CASE("data can be written", "[data]")
    {
        Data data{ std::string_view{ "abcdef" } };
        std::memcpy(data.span().data() + 2, "XY", 2);
        REQUIRE(data.stringView(0, 6) == "abXYef");

        std::istringstream in{ "12345" };
        REQUIRE(data.read(in, 1, 3) == 3);
        REQUIRE(data.stringView(0, 6) == "a123ef");
        // a short stream reports how much was read
        std::istringstream shortIn{ "Z" };
        REQUIRE(data.read(shortIn, 0, 3) == 1);

        data.fill(DataView{ std::string_view{ "ab" } });
        REQUIRE(data.stringView(0, 6) == "ababab");
    }

    TEST_CASE("data copy keeps the contents", "[data]")
    {
        Data data{ std::string_view{ "abc" } };
        Data copy{ data };
        REQUIRE(copy == data);
        copy.span()[0] = 'x';
        REQUIRE(copy != data);
        Data moved{ std::move(copy) };
        REQUIRE(moved.stringView(0, 3) == "xbc");
        REQUIRE(Data::fromHex("0aff").view().toHex() == "0aff");
    }
} // namespace darmok::tests
