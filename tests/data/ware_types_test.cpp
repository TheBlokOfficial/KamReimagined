#include <kr/data/ware_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <optional>
#include <string>

using kr::data::parseWares;
using kr::data::WareGroup;

namespace {

    std::string waresJson(const std::string& entries) {
        return R"({"wares": [)" + entries + "]}";
    }

}

TEST_CASE("wares.json lists the 28 KaM wares in id order", "[data][wares]") {
    const auto read = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& table = read.table;
    REQUIRE(table.types.size() == 28);

    std::size_t food = 0;
    std::size_t arms = 0;
    for (std::size_t i = 0; i < table.types.size(); ++i) {
        INFO(table.types[i].key);
        CHECK(table.types[i].id == i);
        food += table.types[i].group == WareGroup::Food ? 1 : 0;
        arms += table.types[i].group == WareGroup::Arms ? 1 : 0;
    }
    // economy-wares.md section 1: wtTrunk..wtFish; food is wine, bread, sausage and fish; the arms are the
    // wooden shield up to the horse (ids 16-26).
    CHECK(table.types.front().key == "trunk");
    CHECK(table.types.back().key == "fish");
    CHECK(table.idOfKey("bread") == std::optional<std::size_t>{10});
    CHECK(food == 4);
    CHECK(arms == 11);
    CHECK(table.types[16].group == WareGroup::Arms);
    CHECK(table.types[26].group == WareGroup::Arms);
    CHECK(table.types[27].group == WareGroup::Food);
    CHECK_FALSE(table.idOfKey("plank"));
}

TEST_CASE("parseWares reads the chart colour", "[data][wares]") {
    const auto read =
        parseWares(waresJson(R"({"id": 0, "key": "a", "nameText": 1, "icon": 2, "color": "#80bF00"})"));
    REQUIRE(read.ok());
    CHECK(read.table.types[0].color == kr::data::Rgb8{0x80, 0xBF, 0x00});
    CHECK_FALSE(
        parseWares(waresJson(R"({"id": 0, "key": "a", "nameText": 1, "icon": 2, "color": "80BF00"})")).ok());
    CHECK_FALSE(
        parseWares(waresJson(R"({"id": 0, "key": "a", "nameText": 1, "icon": 2, "color": "#80BG00"})")).ok());

    // The shipped file carries a colour for every ware (Remake's GUIColor, KM_ResWares.pas).
    const auto shipped = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    REQUIRE(shipped.ok());
    CHECK(shipped.table.types[0].color == kr::data::Rgb8{0x80, 0x40, 0x00});  // trunk
    CHECK(shipped.table.types[27].color == kr::data::Rgb8{0x00, 0xBF, 0xFF}); // fish
}

TEST_CASE("parseWares reads a ware", "[data][wares]") {
    const auto read = parseWares(
        waresJson(R"({"id": 0, "key": "iron_ore", "nameText": 33, "icon": 354, "group": "arms"})"));
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& ware = read.table.types[0];
    CHECK(ware.key == "iron_ore");
    CHECK(ware.nameText == 33);
    CHECK(ware.icon == 354);
    CHECK(ware.group == WareGroup::Arms);

    const auto plain = parseWares(waresJson(R"({"id": 0, "key": "a", "nameText": 1, "icon": 2})"));
    REQUIRE(plain.ok());
    CHECK(plain.table.types[0].group == WareGroup::None);
}

TEST_CASE("foodRestore belongs to food wares only and is required there", "[data][wares]") {
    const std::string base = R"({"id": 0, "key": "a", "nameText": 1, "icon": 2)";
    CHECK(parseWares(waresJson(base + R"(, "group": "food", "foodRestore": 810})")).ok());
    CHECK_FALSE(parseWares(waresJson(base + R"(, "foodRestore": 810})")).ok());                  // no group
    CHECK_FALSE(parseWares(waresJson(base + R"(, "group": "arms", "foodRestore": 810})")).ok()); // not food
    CHECK_FALSE(parseWares(waresJson(base + R"(, "group": "food"})")).ok());                     // missing
    CHECK_FALSE(parseWares(waresJson(base + R"(, "group": "food", "foodRestore": 0})")).ok());
}

TEST_CASE("parseWares rejects a malformed file", "[data][wares]") {
    const auto one = [](const std::string& fields) { return parseWares(waresJson("{" + fields + "}")); };
    const auto two = [](const std::string& a, const std::string& b) {
        return parseWares(waresJson("{" + a + "}, {" + b + "}"));
    };
    CHECK(one(R"("id": 0, "key": "a", "nameText": 1, "icon": 2)").ok());
    CHECK_FALSE(one(R"("key": "a", "nameText": 1, "icon": 2)").ok());           // no id
    CHECK_FALSE(one(R"("id": 0, "key": "A", "nameText": 1, "icon": 2)").ok());  // key shape
    CHECK_FALSE(one(R"("id": 0, "key": "a", "icon": 2)").ok());                 // no nameText
    CHECK_FALSE(one(R"("id": 0, "key": "a", "nameText": 1, "icon": -2)").ok()); // negative icon
    CHECK_FALSE(one(R"("id": 0, "key": "a", "nameText": 1, "icon": 2, "group": "all")").ok());
    CHECK_FALSE(one(R"("id": 0, "key": "a", "nameText": 1, "icon": 2, "colour": 1)").ok());

    const auto sameKey = two(R"("id": 0, "key": "a", "nameText": 1, "icon": 2)",
                             R"("id": 1, "key": "a", "nameText": 1, "icon": 2)");
    CHECK_FALSE(sameKey.ok());
    CHECK(sameKey.error.message.find("already used") != std::string::npos);
    const auto sameId = two(R"("id": 0, "key": "a", "nameText": 1, "icon": 2)",
                            R"("id": 0, "key": "b", "nameText": 1, "icon": 2)");
    CHECK_FALSE(sameId.ok());
    const auto gap = two(R"("id": 0, "key": "a", "nameText": 1, "icon": 2)",
                         R"("id": 2, "key": "b", "nameText": 1, "icon": 2)");
    CHECK_FALSE(gap.ok());
    CHECK(gap.error.message.find("dense") != std::string::npos);
    // Ids are saved in game state; file order does not matter.
    const auto reversed = two(R"("id": 1, "key": "a", "nameText": 1, "icon": 2)",
                              R"("id": 0, "key": "b", "nameText": 1, "icon": 2)");
    REQUIRE(reversed.ok());
    CHECK(reversed.table.types[0].key == "b");

    CHECK_FALSE(parseWares(R"({"wares": {}})").ok());
    CHECK_FALSE(parseWares(R"({"goods": []})").ok());
    CHECK_FALSE(parseWares("not json").ok());
    CHECK_FALSE(kr::data::readWares("does/not/exist/wares.json").ok());
}
