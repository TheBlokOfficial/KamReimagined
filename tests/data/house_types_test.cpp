#include <kr/data/house_types.hpp>
#include <kr/data/stats_slot.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using kr::data::HouseAction;
using kr::data::HousePlanTile;
using kr::data::MineKind;
using kr::data::parseHouseTypes;

namespace {

    std::string houseJson(const std::string& entry) {
        return R"({"houses": [)" + entry + "]}";
    }

    std::string withPlan(const std::string& plan) {
        return houseJson(R"({"id": 0, "key": "a", "scriptId": 0, "maxBuilders": 1, "plan": )" + plan + "}");
    }

}

TEST_CASE("houses.json lists the 29 KaM house types in script id order", "[data][houses]") {
    const auto read = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& table = read.table;
    REQUIRE(table.types.size() == 29);

    for (std::size_t i = 0; i < table.types.size(); ++i) {
        CHECK(table.types[i].id == i);
        if (i > 0) {
            CHECK(table.types[i - 1].scriptId < table.types[i].scriptId);
        }
    }
    CHECK(table.types.front().key == "sawmill");
    CHECK(table.types.back().key == "marketplace");
    CHECK(table.types.back().scriptId == 29);
    // economy-house-panel-layout.md section 4: every house has its own logo, 301..329 (BuildIcon).
    for (const auto& type : table.types) {
        CHECK(type.guiIcon >= 301);
        CHECK(type.guiIcon <= 329);
    }
    CHECK(table.types.front().guiIcon == 301);
    CHECK(table.types.back().guiIcon == 327); // marketplace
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

    // KaM Remake zeroes the tannery's Flag3 count (sprites-houses.md §5.2); no other type hides anything.
    for (const auto& type : table.types) {
        INFO(type.key);
        CHECK(type.hiddenActions ==
              (type.key == "tannery" ? 1U << static_cast<unsigned>(HouseAction::Flag3) : 0U));
        // economy-g3-production.md O1: only the four smithies and workshops make wares to order.
        CHECK(type.orders == (type.key == "weapon_smithy" || type.key == "armor_smithy" ||
                              type.key == "weapon_workshop" || type.key == "armor_workshop"));
    }
}

TEST_CASE("parseHouseTypes reads hidden actions", "[data][houses]") {
    const auto hidden = [](const std::string& list) {
        return parseHouseTypes(houseJson(
            R"({"id": 0, "key": "a", "scriptId": 0, "maxBuilders": 1, "plan": ["0000", "0000", "0000", "0002"], "hiddenActions": )" +
            list + "}"));
    };
    const auto read = hidden(R"(["flag3", "work1", "fire8"])");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& type = read.table.types[0];
    CHECK(type.hides(HouseAction::Flag3));
    CHECK(type.hides(HouseAction::Work1));
    CHECK(type.hides(HouseAction::Fire8));
    CHECK_FALSE(type.hides(HouseAction::Flag2));
    CHECK_FALSE(type.hides(HouseAction::Flagpole));
    CHECK(hidden("[]").ok());
    CHECK_FALSE(hidden(R"(["Flag3"])").ok()); // names are lower case
    CHECK_FALSE(hidden(R"(["flag4"])").ok());
    CHECK_FALSE(hidden(R"(["flag3", "flag3"])").ok());
    CHECK_FALSE(hidden("[10]").ok());
    CHECK_FALSE(hidden(R"("flag3")").ok());
    const auto none = parseHouseTypes(withPlan(R"(["0000", "0000", "0000", "0002"])"));
    REQUIRE(none.ok());
    CHECK(none.table.types[0].hiddenActions == 0);
}

TEST_CASE("parseHouseTypes reads a type", "[data][houses]") {
    const auto read = parseHouseTypes(houseJson(
        R"({"id": 0, "key": "gold_mine", "scriptId": 5, "maxBuilders": 1, "plan": ["0000", "0000", "0010", "0120"],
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

TEST_CASE("parseHouseTypes reads the optional unoccupied text", "[data][houses]") {
    const auto withText = [](const std::string& value) {
        return parseHouseTypes(houseJson(
            R"({"id": 0, "key": "a", "scriptId": 0, "maxBuilders": 1, "plan": ["0000", "0000", "0000", "0002"], "unoccupiedText": )" +
            value + "}"));
    };
    const auto read = withText("988");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    CHECK(read.table.types[0].unoccupiedText == 988);
    const auto none = parseHouseTypes(withPlan(R"(["0000", "0000", "0000", "0002"])"));
    REQUIRE(none.ok());
    CHECK(none.table.types[0].unoccupiedText == 0);
    CHECK_FALSE(withText("0").ok());
    CHECK_FALSE(withText("65536").ok());
    CHECK_FALSE(withText(R"("966")").ok());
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
    const std::string plan = R"("maxBuilders": 1, "plan": ["0000", "0000", "0000", "0002"])";
    const auto type = [&](const std::string& fields) { return "{" + fields + ", " + plan + "}"; };

    CHECK(parseHouseTypes(houseJson(type(R"("id": 0, "key": "a", "scriptId": 29)"))).ok());
    CHECK_FALSE(parseHouseTypes(houseJson(type(R"("id": 0, "key": "a", "scriptId": 30)"))).ok());
    const auto unused = parseHouseTypes(houseJson(type(R"("id": 0, "key": "a", "scriptId": 26)")));
    CHECK_FALSE(unused.ok());
    CHECK(unused.error.message == "script id 26 is not a house");
    CHECK(unused.error.line == 1);
    CHECK_FALSE(parseHouseTypes(houseJson(type(R"("id": 0, "key": "", "scriptId": 1)"))).ok());
    const auto badKey = parseHouseTypes(houseJson(type(R"("id": 0, "key": "Iron-Mine", "scriptId": 1)")));
    CHECK_FALSE(badKey.ok());
    CHECK(badKey.error.message == "'key' must match [a-z][a-z0-9_]*");
    CHECK_FALSE(parseHouseTypes(houseJson(type(R"("id": 0, "scriptId": 1)"))).ok());
    CHECK_FALSE(parseHouseTypes(houseJson(type(R"("key": "a", "scriptId": 1)"))).ok()); // no id
    CHECK_FALSE(parseHouseTypes(houseJson(type(R"("id": 0, "key": "a", "scriptId": 1, "size": 2)"))).ok());
    CHECK_FALSE(
        parseHouseTypes(houseJson(type(R"("id": 0, "key": "a", "scriptId": 1, "mine": "coal")"))).ok());
    CHECK(parseHouseTypes(houseJson(type(R"("id": 0, "key": "a", "scriptId": 1, "mine": "iron")"))).ok());

    const auto two = [&](const std::string& first, const std::string& second) {
        return parseHouseTypes(houseJson(type(first) + ", " + type(second)));
    };
    const auto sameKey =
        two(R"("id": 0, "key": "a", "scriptId": 1)", R"("id": 1, "key": "a", "scriptId": 2)");
    CHECK_FALSE(sameKey.ok());
    CHECK(sameKey.error.message.find("'a'") != std::string::npos);
    const auto sameScriptId =
        two(R"("id": 0, "key": "a", "scriptId": 1)", R"("id": 1, "key": "b", "scriptId": 1)");
    CHECK_FALSE(sameScriptId.ok());
    CHECK(sameScriptId.error.line == 1);
    CHECK(two(R"("id": 0, "key": "a", "scriptId": 1)", R"("id": 1, "key": "b", "scriptId": 2)").ok());

    // Ids are unique and dense, in any file order; the table is indexed by id.
    const auto reversed =
        two(R"("id": 1, "key": "a", "scriptId": 1)", R"("id": 0, "key": "b", "scriptId": 2)");
    REQUIRE(reversed.ok());
    CHECK(reversed.table.types[0].key == "b");
    CHECK(reversed.table.types[1].key == "a");
    CHECK(reversed.table.typeOfScriptId(1) == std::optional<std::size_t>{1});
    const auto sameTypeId =
        two(R"("id": 0, "key": "a", "scriptId": 1)", R"("id": 0, "key": "b", "scriptId": 2)");
    CHECK_FALSE(sameTypeId.ok());
    CHECK(sameTypeId.error.message.find("already used by 'a'") != std::string::npos);
    const auto gap = two(R"("id": 0, "key": "a", "scriptId": 1)", R"("id": 2, "key": "b", "scriptId": 2)");
    CHECK_FALSE(gap.ok());
    CHECK(gap.error.message.find("dense") != std::string::npos);

    CHECK_FALSE(parseHouseTypes(R"({"houses": {}})").ok());
    CHECK_FALSE(parseHouseTypes(R"({"types": []})").ok());
    CHECK_FALSE(kr::data::readHouseTypes("does/not/exist/houses.json").ok());
}

// One sight radius for every house type at the top level (owner decision, ADR-0029 house sight); absent:
// houses.dat's per record.
TEST_CASE("parseHouseTypes reads the optional top-level sight", "[data][houses]") {
    const std::string entry = R"([{"id": 0, "key": "a", "scriptId": 0, "maxBuilders": 1,
                                   "plan": ["0000", "0000", "0000", "0120"]}])";
    const auto plain = parseHouseTypes(R"({"houses": )" + entry + "}");
    REQUIRE(plain.ok());
    CHECK_FALSE(plain.table.sight);
    const auto six = parseHouseTypes(R"({"sight": 6, "houses": )" + entry + "}");
    INFO(six.error.toString());
    REQUIRE(six.ok());
    CHECK(six.table.sight == std::optional<std::int16_t>{6});
    CHECK_FALSE(parseHouseTypes(R"({"sight": -1, "houses": )" + entry + "}").ok());
    CHECK_FALSE(parseHouseTypes(R"({"sight": 256, "houses": )" + entry + "}").ok());
    CHECK_FALSE(parseHouseTypes(R"({"sight": "6", "houses": )" + entry + "}").ok());
}

TEST_CASE("parseHouseTypes reads wares, worker, accepts and overrides", "[data][houses]") {
    const auto house = [](const std::string& fields) {
        return parseHouseTypes(houseJson(
            R"({"id": 0, "key": "a", "scriptId": 0, "maxBuilders": 1, "plan": ["0000", "0000", "0000", "0002"], )" +
            fields + "}"));
    };
    const auto read = house(
        R"("inputs": ["coal", "iron"], "outputs": ["sword"], "worker": "smith", "overrides": {"resProduction": 1, "workerRest": 5})");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    const auto& type = read.table.types[0];
    CHECK(type.inputs == std::vector<std::string>{"coal", "iron"});
    CHECK(type.outputs == std::vector<std::string>{"sword"});
    CHECK(type.worker == "smith");
    CHECK(type.accepts == kr::data::HouseAccepts::None);
    CHECK(type.overrides.resProduction == std::int8_t{1});
    CHECK(type.overrides.workerRest == std::int16_t{5});

    CHECK(house(R"("accepts": "any")").table.types[0].accepts == kr::data::HouseAccepts::Any);
    CHECK(house(R"("accepts": "arms")").table.types[0].accepts == kr::data::HouseAccepts::Arms);
    CHECK_FALSE(house(R"("worker": "recruit", "workerPost": false)").table.types[0].workerPost);
    const auto bare = parseHouseTypes(withPlan(R"(["0000", "0000", "0000", "0002"])"));
    REQUIRE(bare.ok());
    CHECK(bare.table.types[0].inputs.empty());
    CHECK(bare.table.types[0].worker.empty());
    CHECK(bare.table.types[0].workerPost);
    CHECK_FALSE(bare.table.types[0].orders);
    CHECK(house(R"("orders": true)").table.types[0].orders);
    CHECK(house(R"("scarceOffer": true)").table.types[0].scarceOffer);
    CHECK(house(R"("beastAnimSet": 1)").table.types[0].beastAnimSet == 1);
    CHECK_FALSE(house(R"("beastAnimSet": 2)").ok());
    CHECK_FALSE(house(R"("orders": 1)").ok());
    CHECK_FALSE(bare.table.types[0].overrides.workerRest);

    CHECK_FALSE(house(R"("accepts": "all")").ok());
    CHECK_FALSE(house(R"("market": true, "accepts": "any")").ok());
    CHECK_FALSE(house(R"("inputs": "coal")").ok());
    CHECK_FALSE(house(R"("inputs": [3])").ok());
    CHECK_FALSE(house(R"("inputs": ["coal", "coal"])").ok());
    CHECK_FALSE(house(R"("outputs": ["a", "b", "c", "d", "e"])").ok()); // houses.dat has 4 slots
    CHECK_FALSE(house(R"("worker": "")").ok());
    CHECK_FALSE(house(R"("overrides": {"workerRest": -1})").ok());
    CHECK_FALSE(house(R"("overrides": {"resProduction": 0})").ok());
    CHECK_FALSE(house(R"("overrides": {"speed": 1})").ok());
}

TEST_CASE("houses.json keys resolve against wares.json and units.json", "[data][houses]") {
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    INFO(types.error.toString());
    REQUIRE(types.ok());
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    INFO(wares.error.toString());
    REQUIRE(wares.ok());
    const auto units = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    INFO(units.error.toString());
    REQUIRE(units.ok());
    CHECK(kr::data::checkHouseReferences(types.table, wares.table, units.table).empty());

    const auto& table = types.table;
    const auto byKey = [&](const std::string& key) -> const kr::data::HouseTypeDefinition& {
        for (const auto& type : table.types) {
            if (type.key == key) {
                return type;
            }
        }
        FAIL("no house " << key);
        return table.types.front();
    };
    // Store and barracks take wares without a recipe; the marketplace has no record at all.
    CHECK(byKey("store").accepts == kr::data::HouseAccepts::Any);
    CHECK(byKey("barracks").accepts == kr::data::HouseAccepts::Arms);
    CHECK(byKey("marketplace").inputs.empty());
    // KaM Remake patches the fisherman (the other types keep their houses.dat numbers).
    CHECK(byKey("fisherman").overrides.resProduction == std::int8_t{1});
    CHECK(byKey("fisherman").overrides.workerRest == std::int16_t{5});
    CHECK_FALSE(byKey("sawmill").overrides.resProduction);

    auto broken = types.table;
    broken.types[0].outputs = {"plank"};
    CHECK(kr::data::checkHouseReferences(broken, wares.table, units.table).find("plank") !=
          std::string::npos);
    broken = types.table;
    broken.types[0].worker = "wolf"; // an animal
    CHECK(kr::data::checkHouseReferences(broken, wares.table, units.table).find("wolf") != std::string::npos);
    broken.types[0].worker = "nobody";
    CHECK_FALSE(kr::data::checkHouseReferences(broken, wares.table, units.table).empty());
}

TEST_CASE("houses.json school, barracks and inn data loads and its unit keys resolve", "[data][houses]") {
    const auto types = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    const auto wares = kr::data::readWares(KR_WARES_ASSETS_DIR "/wares.json");
    const auto units = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    INFO(types.error.toString() + wares.error.toString() + units.error.toString());
    REQUIRE((types.ok() && wares.ok() && units.ok()));
    CHECK(kr::data::checkUnitReferences(units.table, wares.table).empty());
    CHECK(kr::data::checkHouseReferences(types.table, wares.table, units.table).empty());

    const auto byKey = [&](const std::string& key) -> const kr::data::HouseTypeDefinition& {
        for (const auto& type : types.table.types) {
            if (type.key == key) {
                return type;
            }
        }
        FAIL("no house " + key);
        return types.table.types[0];
    };
    CHECK(byKey("school").trains.size() == 14);
    CHECK(byKey("barracks").equips.size() == 9);
    CHECK(byKey("inn").inn.has_value());

    auto broken = types.table;
    for (auto& type : broken.types) {
        if (type.key == "school") {
            type.trains[0] = "zzz";
        }
    }
    CHECK(kr::data::checkHouseReferences(broken, wares.table, units.table).find("zzz") != std::string::npos);
    for (auto& type : broken.types) {
        if (type.key == "school") {
            type.trains[0] = "militia"; // a warrior
        }
    }
    CHECK(kr::data::checkHouseReferences(broken, wares.table, units.table).find("militia") !=
          std::string::npos);
    broken = types.table;
    for (auto& type : broken.types) {
        if (type.key == "barracks") {
            type.equips[0] = "serf"; // a citizen
        }
    }
    CHECK_FALSE(kr::data::checkHouseReferences(broken, wares.table, units.table).empty());
}

TEST_CASE("parseHouseTypes reads the inn's eater facing and rejects a wrong length", "[data][houses]") {
    const auto inn = [](const std::string& facing) {
        return houseJson(
            R"({"id": 0, "key": "a", "scriptId": 0, "maxBuilders": 1, "plan": ["0000", "0111", "1111", "1211"],)"
            R"( "inputs": ["bread", "wine"], "eaterSlots": 6, "mealTicks": 116, "mealsPerVisit": 2,)"
            R"( "eaterFacing": )" +
            facing + "}");
    };
    const auto good = parseHouseTypes(inn(R"(["E", "N"])"));
    REQUIRE(good.ok());
    REQUIRE(good.table.types[0].inn.has_value());
    CHECK(good.table.types[0].inn->eaterFacing ==
          std::vector{kr::data::UnitDirection::E, kr::data::UnitDirection::N});
    CHECK_FALSE(parseHouseTypes(inn(R"(["E"])")).ok());
    CHECK_FALSE(parseHouseTypes(inn(R"(["E", "up"])")).ok());
}

TEST_CASE("parseHouseTypes reads maxBuilders and releasedBy", "[data][houses]") {
    const auto two = [](const std::string& firstExtra, const std::string& secondExtra) {
        const std::string plan = R"("plan": ["0000", "0000", "0000", "0002"])";
        return parseHouseTypes(houseJson(R"({"id": 0, "key": "a", "scriptId": 0, )" + plan + firstExtra +
                                         R"(}, {"id": 1, "key": "b", "scriptId": 1, )" + plan + secondExtra +
                                         "}"));
    };
    const auto read = two(R"(, "maxBuilders": 3)", R"(, "maxBuilders": 12, "releasedBy": "a")");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    CHECK(read.table.types[0].maxBuilders == 3);
    CHECK_FALSE(read.table.types[0].releasedBy);
    CHECK(read.table.types[1].maxBuilders == 12);
    CHECK(read.table.types[1].releasedBy == std::optional<std::uint8_t>{0});

    const std::string ok = R"(, "maxBuilders": 1)";
    CHECK_FALSE(two(R"(, "maxBuilders": 0)", ok + R"(, "releasedBy": "a")").ok());
    CHECK_FALSE(two("", ok + R"(, "releasedBy": "a")").ok()); // maxBuilders is required
    const auto unknown = two(ok, ok + R"(, "releasedBy": "zzz")");
    CHECK_FALSE(unknown.ok());
    CHECK(unknown.error.message.find("'zzz'") != std::string::npos);
    CHECK_FALSE(two(ok, ok + R"(, "releasedBy": "b")").ok());                            // itself
    CHECK_FALSE(two(ok + R"(, "releasedBy": "b")", ok + R"(, "releasedBy": "a")").ok()); // a cycle, no start
    CHECK_FALSE(two(ok, ok + R"(, "releasedBy": 0)").ok());

    // A cycle apart from a start type leaves its members unreachable.
    const std::string plan = R"("plan": ["0000", "0000", "0000", "0002"], "maxBuilders": 1)";
    const auto detached = parseHouseTypes(houseJson(
        R"({"id": 0, "key": "a", "scriptId": 0, )" + plan + R"(}, {"id": 1, "key": "b", "scriptId": 1, )" +
        plan + R"(, "releasedBy": "c"}, {"id": 2, "key": "c", "scriptId": 2, )" + plan +
        R"(, "releasedBy": "b"})"));
    CHECK_FALSE(detached.ok());
    CHECK(detached.error.message.find("cycle") != std::string::npos);
}

TEST_CASE("parseHouseTypes reads maxGold, only for a house with one input", "[data][houses]") {
    const auto house = [](const std::string& extra) {
        return parseHouseTypes(houseJson(R"({"id": 0, "key": "a", "scriptId": 0, "maxBuilders": 1, )"
                                         R"("plan": ["0000", "0000", "0000", "0002"], )" +
                                         extra + "}"));
    };
    const auto read = house(R"("inputs": ["gold"], "maxGold": 8)");
    INFO(read.error.toString());
    REQUIRE(read.ok());
    CHECK(read.table.types[0].maxGold == std::optional<std::uint16_t>{8});
    CHECK_FALSE(house(R"("inputs": ["gold"])").table.types[0].maxGold);
    CHECK(house(R"("inputs": ["gold"], "maxGold": 0)").ok());
    CHECK(house(R"("inputs": ["gold"], "maxGold": 65535)").ok());
    CHECK_FALSE(house(R"("inputs": ["gold"], "maxGold": 65536)").ok());
    CHECK_FALSE(house(R"("inputs": ["gold"], "maxGold": -1)").ok());
    CHECK_FALSE(house(R"("inputs": ["gold"], "maxGold": "8")").ok());
    CHECK_FALSE(house(R"("maxGold": 8)").ok());
    CHECK_FALSE(house(R"("inputs": ["coal", "iron"], "maxGold": 8)").ok());
}

TEST_CASE("houses.json build tree is acyclic and fully reachable from the store", "[data][houses]") {
    const auto read = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    INFO(read.error.toString()); // the parser rejects a cycle or an unreachable type
    REQUIRE(read.ok());
    std::size_t starts = 0;
    for (const auto& type : read.table.types) {
        INFO(type.key);
        CHECK(type.maxBuilders >= 1);
        starts += type.releasedBy ? 0 : 1;
    }
    CHECK(starts == 1);
    const auto& store = read.table.types[*read.table.typeOfScriptId(11)];
    CHECK_FALSE(store.releasedBy);
}

TEST_CASE("UnitTypeTable finds a type by key", "[data][units]") {
    const auto units = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    INFO(units.error.toString());
    REQUIRE(units.ok());
    const auto builder = units.table.idOfKey("builder");
    REQUIRE(builder);
    CHECK(units.table.types[*builder].key == "builder");
    CHECK_FALSE(units.table.idOfKey("no_such_unit"));
}

TEST_CASE("statsSlot on the real house and unit types gives the statistics page's 14 rows",
          "[data][houses]") {
    using Keys = std::vector<std::string>;
    struct Row {
        Keys houses;
        Keys units;
    };
    // The rows of the statistics page (economy-g5-stats.md Q1), as the former game_input.cpp plan listed
    // them, except that serfs and builders have a row of their own for their double-width tiles
    // (deviations.md).
    const std::vector<Row> expected{{{"quarry"}, {"stonemason"}},
                                    {{"woodcutter"}, {"woodcutter"}},
                                    {{"fisherman"}, {"fisher"}},
                                    {{"farm", "vineyard"}, {"farmer"}},
                                    {{"mill", "bakery"}, {"baker"}},
                                    {{"swine_farm", "stables"}, {"animal_breeder"}},
                                    {{"butchers", "tannery"}, {"butcher"}},
                                    {{"metallurgist", "iron_smithy"}, {"metallurgist"}},
                                    {{"armor_smithy", "weapon_smithy"}, {"smith"}},
                                    {{"coal_mine", "iron_mine", "gold_mine"}, {"miner"}},
                                    {{"sawmill", "weapon_workshop", "armor_workshop"}, {"carpenter"}},
                                    {{"barracks", "town_hall", "watch_tower"}, {"recruit"}},
                                    {{"store", "school", "inn", "marketplace"}, {}},
                                    {{}, {"serf", "builder"}}};
    const auto houses = kr::data::readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
    INFO(houses.error.toString());
    REQUIRE(houses.ok());
    const auto units = kr::data::readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
    INFO(units.error.toString());
    REQUIRE(units.ok());
    const auto keysOf = [](const auto& types, const std::vector<std::size_t>& row) {
        Keys keys;
        for (const std::size_t type : row) {
            keys.push_back(types[type].key);
        }
        return keys;
    };
    const auto houseRows = kr::data::groupByStatsRow(houses.table.types);
    const auto unitRows = kr::data::groupByStatsRow(units.table.types);
    REQUIRE(houseRows.size() == expected.size() - 1); // no house in the last row
    REQUIRE(unitRows.size() == expected.size());
    for (std::size_t r = 0; r < expected.size(); ++r) {
        INFO("row " << r);
        CHECK(keysOf(houses.table.types, r < houseRows.size() ? houseRows[r] : std::vector<std::size_t>{}) ==
              expected[r].houses);
        CHECK(keysOf(units.table.types, unitRows[r]) == expected[r].units);
    }
}