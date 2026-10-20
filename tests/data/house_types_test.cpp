#include <kr/data/house_types.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <optional>
#include <string>

using kr::data::HousePlanTile;
using kr::data::MineKind;
using kr::data::parseHouseTypes;

namespace {

    std::string houseJson(const std::string& entry) {
        return R"({"houses": [)" + entry + "]}";
    }

    std::string withPlan(const std::string& plan) {
        return houseJson(R"({"key": "a", "scriptId": 0, "plan": )" + plan + "}");
    }

}

TEST_CASE("houses.json lists the 29 KaM house types in script id order", "[data][houses]") {
    const auto read = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& table = read.table;
    REQUIRE(table.types.size() == 29);

    for (std::size_t i = 1; i < table.types.size(); ++i) {
        CHECK(table.types[i - 1].scriptId < table.types[i].scriptId);
    }
    CHECK(table.types.front().key == "sawmill");
    CHECK(table.types.back().key == "marketplace");
    CHECK(table.types.back().scriptId == 29);
    CHECK(table.typeOfScriptId(0) == std::optional<std::size_t>{0});
    CHECK(table.typeOfScriptId(27) == std::optional<std::size_t>{26});
    CHECK_FALSE(table.typeOfScriptId(26));
    CHECK_FALSE(table.typeOfScriptId(30));

    std::size_t mines = 0;
    for (const auto& type : table.types) {
        mines += type.mine == MineKind::None ? 0 : 1;
    }
    CHECK(mines == 2);
    CHECK(table.types[*table.typeOfScriptId(4)].mine == MineKind::Iron);
    CHECK(table.types[*table.typeOfScriptId(5)].mine == MineKind::Gold);
    CHECK(table.types[*table.typeOfScriptId(3)].mine == MineKind::None); // coal mine

    // KaM Remake hard-codes the marketplace's EntranceOffsetX = 1 (house-placement.md §2).
    CHECK(table.types.back().entranceOffsetX() == 1);
    // Store (house-placement.md §2 example): rows 2..4 cover columns 0..2, entrance at column 1.
    const auto& store = table.types[*table.typeOfScriptId(11)];
    CHECK(store.plan[0][0] == HousePlanTile::None);
    CHECK(store.plan[1][2] == HousePlanTile::House);
    CHECK(store.plan[1][3] == HousePlanTile::None);
    CHECK(store.entranceColumn() == 1);
    CHECK(store.entranceOffsetX() == -1);
}

TEST_CASE("parseHouseTypes reads a type", "[data][houses]") {
    const auto read = parseHouseTypes(
        houseJson(R"({"key": "gold_mine", "scriptId": 5, "plan": ["0000", "0000", "0010", "0120"],
                      "mine": "gold"})"));
    INFO(read.error.toString());
    REQUIRE(read.ok());
    REQUIRE(read.table.types.size() == 1);
    const auto& type = read.table.types[0];
    CHECK(type.key == "gold_mine");
    CHECK(type.scriptId == 5);
    CHECK(type.mine == MineKind::Gold);
    CHECK(type.plan[2][2] == HousePlanTile::House);
    CHECK(type.plan[3][1] == HousePlanTile::House);
    CHECK(type.plan[3][2] == HousePlanTile::Entrance);
    CHECK(type.entranceColumn() == 2);
    CHECK(type.entranceOffsetX() == 0);
    CHECK(read.table.typeOfScriptId(5) == std::optional<std::size_t>{0});
}

TEST_CASE("parseHouseTypes rejects bad plans", "[data][houses]") {
    CHECK(parseHouseTypes(withPlan(R"(["0000", "0000", "0000", "0002"])")).ok());
    CHECK_FALSE(parseHouseTypes(withPlan(R"(["0000", "0000", "0000", "0000"])")).ok()); // no entrance
    CHECK_FALSE(parseHouseTypes(withPlan(R"(["0000", "0000", "0000", "2002"])")).ok()); // two entrances
    CHECK_FALSE(parseHouseTypes(withPlan(R"(["0000", "0000", "0200", "0002"])")).ok()); // two, one above
    CHECK_FALSE(parseHouseTypes(withPlan(R"(["0000", "0000", "0200", "0001"])")).ok()); // not in bottom row
    CHECK_FALSE(parseHouseTypes(withPlan(R"(["0000", "0000", "0300", "0002"])")).ok()); // digit 3
    CHECK_FALSE(parseHouseTypes(withPlan(R"(["0000", "0000", "000", "0002"])")).ok());  // short row
    CHECK_FALSE(parseHouseTypes(withPlan(R"(["0000", "0000", "0002"])")).ok());         // 3 rows
    CHECK_FALSE(parseHouseTypes(withPlan(R"(["0000", "0000", "0000", 2])")).ok());      // not a string
    CHECK_FALSE(parseHouseTypes(withPlan(R"("0000000000000002")")).ok());               // not an array
}

TEST_CASE("parseHouseTypes rejects bad keys, ids and mines", "[data][houses]") {
    const std::string plan = R"("plan": ["0000", "0000", "0000", "0002"])";
    const auto type = [&](const std::string& fields) { return "{" + fields + ", " + plan + "}"; };

    CHECK(parseHouseTypes(houseJson(type(R"("key": "a", "scriptId": 29)"))).ok());
    CHECK_FALSE(parseHouseTypes(houseJson(type(R"("key": "a", "scriptId": 30)"))).ok());
    CHECK_FALSE(parseHouseTypes(houseJson(type(R"("key": "", "scriptId": 1)"))).ok());
    CHECK_FALSE(parseHouseTypes(houseJson(type(R"("scriptId": 1)"))).ok());
    CHECK_FALSE(parseHouseTypes(houseJson(type(R"("key": "a", "scriptId": 1, "size": 2)"))).ok());
    CHECK_FALSE(parseHouseTypes(houseJson(type(R"("key": "a", "scriptId": 1, "mine": "coal")"))).ok());
    CHECK(parseHouseTypes(houseJson(type(R"("key": "a", "scriptId": 1, "mine": "iron")"))).ok());

    const auto sameKey = parseHouseTypes(
        houseJson(type(R"("key": "a", "scriptId": 1)") + ", " + type(R"("key": "a", "scriptId": 2)")));
    CHECK_FALSE(sameKey.ok());
    CHECK(sameKey.error.message.find("'a'") != std::string::npos);
    const auto sameId = parseHouseTypes(
        houseJson(type(R"("key": "a", "scriptId": 1)") + ", " + type(R"("key": "b", "scriptId": 1)")));
    CHECK_FALSE(sameId.ok());
    CHECK(sameId.error.line == 1);
    CHECK(parseHouseTypes(
              houseJson(type(R"("key": "a", "scriptId": 1)") + ", " + type(R"("key": "b", "scriptId": 2)")))
              .ok());

    CHECK_FALSE(parseHouseTypes(R"({"houses": {}})").ok());
    CHECK_FALSE(parseHouseTypes(R"({"types": []})").ok());
    CHECK_FALSE(kr::data::readHouseTypes("does/not/exist/houses.json").ok());
}
