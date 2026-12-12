#include <kr/data/house_types.hpp>
#include <kr/data/ware_distribution.hpp>
#include <kr/data/ware_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>

using kr::data::parseWareDistribution;

namespace {
    // One row of `ware` holding `slots` (the JSON of the slot array's contents).
    std::string rowJson(const std::string& ware, const std::string& slots) {
        return R"({"ware": ")" + ware + R"(", "slots": [)" + slots + "]}";
    }
    std::string tableJson(const std::string& rows) {
        return R"({"rows": [)" + rows + "]}";
    }
    const std::string kSlot = R"({"house": "mill", "default": 4})";
}

// The rationed ware pairs and their defaults, as Remake's distribution sets them (economy-g5-market-panel.md
// R1).
TEST_CASE("ware_distribution.json holds Remake's rationed pairs and defaults", "[data][distribution]") {
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    const auto houses = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    REQUIRE((wares.ok() && houses.ok()));
    auto read = kr::data::readWareDistribution(KR_HOUSES_ASSETS_DIR "/ware_distribution.json");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    REQUIRE(kr::data::resolveWareDistribution(read.table, wares.table, houses.table).empty());
    const auto& rows = read.table.rows;
    REQUIRE(rows.size() == 4);
    const auto defaults = [&](std::size_t row) {
        std::string out;
        for (const auto& slot : rows[row].slots) {
            out += slot.house + "=" + std::to_string(slot.initial) + " ";
        }
        return out;
    };
    CHECK(rows[0].ware == "iron");
    CHECK(defaults(0) == "weapon_smithy=5 armor_smithy=5 ");
    CHECK(rows[1].ware == "coal");
    CHECK(defaults(1) == "iron_smithy=3 metallurgist=5 weapon_smithy=3 armor_smithy=3 ");
    CHECK(rows[2].ware == "timber");
    CHECK(defaults(2) == "armor_workshop=2 weapon_workshop=5 ");
    CHECK(rows[3].ware == "corn");
    CHECK(defaults(3) == "mill=4 swine_farm=5 stables=3 ");
    CHECK(rows[0].id == *wares.table.idOfKey("iron"));
}

TEST_CASE("the ware distribution loader rejects malformed tables", "[data][distribution]") {
    CHECK(parseWareDistribution(tableJson(rowJson("corn", kSlot))).ok());
    CHECK(parseWareDistribution(R"({"comment": "x", "rows": []})").ok());
    // Shape and counts.
    CHECK_FALSE(parseWareDistribution("[]").ok());
    CHECK_FALSE(parseWareDistribution(R"({"rows": [], "extra": 1})").ok());
    CHECK_FALSE(parseWareDistribution(tableJson(rowJson("corn", ""))).ok());
    CHECK_FALSE(
        parseWareDistribution(tableJson(rowJson("corn", kSlot + "," + R"({"house": "a", "default": 1},)" +
                                                            R"({"house": "b", "default": 1},)" +
                                                            R"({"house": "c", "default": 1},)" +
                                                            R"({"house": "d", "default": 1})")))
            .ok());
    CHECK_FALSE(parseWareDistribution(tableJson(rowJson("a", kSlot) + "," + rowJson("b", kSlot) + "," +
                                                rowJson("c", kSlot) + "," + rowJson("d", kSlot) + "," +
                                                rowJson("e", kSlot)))
                    .ok());
    // Repeats and values.
    CHECK_FALSE(parseWareDistribution(tableJson(rowJson("corn", kSlot) + "," + rowJson("corn", kSlot))).ok());
    CHECK_FALSE(parseWareDistribution(tableJson(rowJson("corn", kSlot + "," + kSlot))).ok());
    CHECK_FALSE(parseWareDistribution(tableJson(rowJson("corn", R"({"house": "mill", "default": 6})"))).ok());
    CHECK_FALSE(
        parseWareDistribution(tableJson(rowJson("corn", R"({"house": "mill", "default": -1})"))).ok());
    CHECK_FALSE(parseWareDistribution(tableJson(rowJson("corn", R"({"house": "mill"})"))).ok());
    CHECK_FALSE(
        parseWareDistribution(tableJson(rowJson("corn", R"({"house": "mill", "default": 4, "x": 1})"))).ok());
}

TEST_CASE("the ware distribution resolver rejects keys the other tables lack", "[data][distribution]") {
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    const auto houses = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    REQUIRE((wares.ok() && houses.ok()));
    const auto resolve = [&](const std::string& json) {
        auto parsed = parseWareDistribution(json);
        REQUIRE(parsed.ok());
        return kr::data::resolveWareDistribution(parsed.table, wares.table, houses.table);
    };
    CHECK(resolve(tableJson(rowJson("corn", kSlot))).empty());
    CHECK_FALSE(resolve(tableJson(rowJson("no_such_ware", kSlot))).empty());
    CHECK_FALSE(resolve(tableJson(rowJson("corn", R"({"house": "no_such_house", "default": 4})"))).empty());
    // The mill does not take coal.
    CHECK_FALSE(resolve(tableJson(rowJson("coal", kSlot))).empty());
}
