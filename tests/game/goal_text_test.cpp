// describeGoals: the goals page's text of a hand's goals and the "N left" count (deviations #57).

#include <kr/data/house_types.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/goal_text.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>

namespace {

    kr::sim::World makeWorld() {
        const auto types = kr::data::readUnitTypes(std::filesystem::path(KR_UNITS_ASSETS_DIR) / "units.json");
        REQUIRE(types.ok());
        const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
        REQUIRE(kinds.ok());
        kr::data::UnitDatFile dat;
        dat.records.resize(kr::data::kUnitDatRecordCount);
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        kr::data::HouseTypeTable houses;
        houses.types.push_back({.id = 0, .key = "wall", .scriptId = 0});
        return kr::sim::World(kr::sim::Terrain(16, 16), 2, houses,
                              kr::sim::makeUnitDefinitions(types.table, dat, {}),
                              kr::sim::PassabilityRules(kinds.table, objects));
    }

}

TEST_CASE("describeGoals words a destroy goal and counts what is left", "[game][goals]") {
    kr::sim::World world = makeWorld();
    kr::sim::Goal destroy;
    destroy.kind = kr::sim::GoalKind::Victory;
    destroy.nodes.push_back({.kind = kr::sim::ConditionKind::Count,
                             .op = kr::sim::CompareOp::Equal,
                             .hand = 1,
                             .value = 0,
                             .houses = 1});
    kr::sim::Goal time;
    time.kind = kr::sim::GoalKind::Survive;
    time.nodes.push_back(
        {.kind = kr::sim::ConditionKind::Time, .op = kr::sim::CompareOp::AtLeast, .value = 600});
    REQUIRE(world.setGoals(0, {destroy, time}));

    const kr::data::LocalizedTexts texts(
        {kr::data::parseLibx("0:Wall\n272:You\n1217:AI %s\n439:Time\n1519:For %0:s to %1:s %2:s's %3:s "
                             "%4:s\n1520:win\n1521:survive\n"
                             "1522:destroyed\n1523:saved\n1524:buildings (%s)\n")});
    const auto lines = kr::game::describeGoals(world, 0, texts);

    REQUIRE(lines.size() == 2);
    CHECK(lines[0].starts_with("For You to win "));
    CHECK(lines[0].find("buildings (Wall) destroyed") != std::string::npos);
    CHECK(lines[0].ends_with("(0 left)"));
    CHECK(lines[1].starts_with("survive: Time "));
}
