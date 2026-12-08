#include <catch2/catch_test_macros.hpp>
#include <darmok/data.hpp>
#include <darmok/data_stream.hpp>

#include <nlohmann/json.hpp>

#include <cstring>
#include <sstream>
#include <string_view>

using namespace darmok;

TEST_CASE( "data can be serialized", "[data]" )
{
    Data data;
    DataOutputStream out{ data };
    out << "{\"key\":42}";
    auto dataView = data.view(0, out.tellp());
    auto json = nlohmann::json::parse(DataInputStream{ dataView });
    REQUIRE(json["key"] == 42);
}

TEST_CASE("data view writable", "[data]")
{
    Data data{ std::string_view{ "abcdef" } };
    const Data& constData = data;
    REQUIRE(!DataView{ constData }.writable());
    REQUIRE(!DataView{ std::string_view{ "x" } }.writable());
    REQUIRE(constData.view(1, 2).writePtr() == nullptr);

    auto sub = data.view(2, 2);
    REQUIRE(sub.writable());
    std::memcpy(sub.writePtr(), "XY", 2);
    REQUIRE(data.stringView(0, 6) == "abXYef");
    REQUIRE(sub.view(1, 1).writable());

    std::istringstream in{ "12345" };
    auto read = data.view(1, 3).write(in);
    REQUIRE(read.value() == 3);
    REQUIRE(data.stringView(0, 6) == "a123ef");
    // a short stream reports how much was read
    std::istringstream shortIn{ "Z" };
    REQUIRE(data.view(0, 3).write(shortIn).value() == 1);
    REQUIRE(!constData.view().write(in));
}
