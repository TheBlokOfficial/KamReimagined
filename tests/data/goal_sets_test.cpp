#include <kr/data/goal_sets.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>

using namespace kr::data;

namespace {

    HouseTypeTable shippedHouses() {
        const auto read = readHouseTypes(KR_HOUSES_ASSETS_DIR "/houses.json");
        REQUIRE(read.ok());
        return read.table;
    }

    UnitTypeTable shippedUnits() {
        const auto read = readUnitTypes(KR_UNITS_ASSETS_DIR "/units.json");
        REQUIRE(read.ok());
        return read.table;
    }

    GoalSetsResult parse(const std::string& sets) {
        return parseGoalSets("{\"version\":1,\"sets\":[" + sets + "]}", shippedHouses(), shippedUnits());
    }

    std::uint8_t houseId(const HouseTypeTable& houses, const std::string& key) {
        return std::ranges::find(houses.types, key, &HouseTypeDefinition::key)->id;
    }

}

// ADR-0025 and mission-goals.md: the five conditions as sets; condition 6 leaves the Tannery out.
TEST_CASE("the shipped goal sets read and match the Remake conditions", "[data][goals]") {
    const HouseTypeTable houses = shippedHouses();
    const UnitTypeTable units = shippedUnits();
    const auto read = readGoalSets(KR_MISSIONS_ASSETS_DIR "/goal_sets.json", houses, units);
    INFO(read.error.toString());
    REQUIRE(read.ok());
    REQUIRE(read.table.sets.size() == 5);

    const GoalSet* buildings = read.table.find(3);
    REQUIRE(buildings != nullptr);
    CHECK(buildings->houses.size() == 4);
    CHECK(buildings->unitTypes.empty());

    const GoalSet* army = read.table.find(4);
    REQUIRE(army != nullptr);
    CHECK(army->houses.empty());
    CHECK(std::ranges::all_of(army->unitTypes,
                              [&](std::uint8_t id) { return units.types[id].kind == UnitKind::Warrior; }));
    CHECK(std::ranges::count_if(units.types, [](const UnitTypeDefinition& t) {
              return t.kind == UnitKind::Warrior;
          }) == static_cast<std::ptrdiff_t>(army->unitTypes.size()));

    const GoalSet* military = read.table.find(6);
    REQUIRE(military != nullptr);
    CHECK(military->houses.size() == 11);
    CHECK(std::ranges::find(military->houses, houseId(houses, "tannery")) == military->houses.end());
    CHECK(military->unitTypes == army->unitTypes);

    const GoalSet* serfs = read.table.find(7);
    REQUIRE(serfs != nullptr);
    CHECK(serfs->houses == std::vector<std::uint8_t>{houseId(houses, "school")});
    CHECK(serfs->unitTypes == std::vector<std::uint8_t>{static_cast<std::uint8_t>(*units.idOfKey("serf"))});

    CHECK(read.table.find(8)->houses.size() == 3);
    CHECK(read.table.find(5) == nullptr);
}

TEST_CASE("a goal set file with a bad key fails with the path of the key", "[data][goals]") {
    CHECK(parse("{\"condition\":3,\"houses\":[\"store\"]}").ok());

    const auto house = parse("{\"condition\":3,\"houses\":[\"store\",\"no_such_house\"]}");
    REQUIRE_FALSE(house.ok());
    CHECK(house.error.toString().find("no_such_house") != std::string::npos);
    CHECK(house.error.line == 1);
    CHECK(house.error.column > 0);

    const auto unit = parse("{\"condition\":4,\"units\":[\"any_knight\"]}");
    REQUIRE_FALSE(unit.ok());
    CHECK(unit.error.toString().find("any_knight") != std::string::npos);

    CHECK_FALSE(parse("{\"condition\":5,\"houses\":[\"store\"]}").ok());
    CHECK_FALSE(
        parse("{\"condition\":3,\"houses\":[\"store\"]},{\"condition\":3,\"houses\":[\"inn\"]}").ok());
    CHECK_FALSE(parse("{\"condition\":3,\"houses\":[\"store\"],\"extra\":1}").ok());
    CHECK_FALSE(parse("{\"condition\":3}").ok());
    CHECK_FALSE(parseGoalSets("{\"version\":2,\"sets\":[]}", shippedHouses(), shippedUnits()).ok());
    CHECK_FALSE(readGoalSets("no/such/goal_sets.json", shippedHouses(), shippedUnits()).ok());
}
