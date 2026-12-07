// game_session.hpp has no public header. GameSession itself needs a GL terrain renderer, so the test pins
// decidedOutcome(), from which its setLocalHand() takes a loaded match's outcome.
#include "game_session.hpp"

#include <kr/core/binary_stream.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/goal.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>
#include <utility>

namespace {

    using kr::sim::CompareOp;
    using kr::sim::ConditionKind;
    using kr::sim::GoalKind;
    using kr::sim::HandOutcome;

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
        return {kr::sim::Terrain(16, 16), 2, houses, kr::sim::makeUnitDefinitions(types.table, dat, {}),
                kr::sim::PassabilityRules(kinds.table, objects)};
    }

}

TEST_CASE("A match saved after its local hand was decided loads with that outcome", "[game][save]") {
    // No hand has a wall. Won: hand 0 wins once hand 1 has none (a won campaign mission saved after Continue
    // must still quit as won, owner's decision 2026-12-07). Lost: hand 0 must keep a wall it never had.
    const kr::sim::Goal win{.kind = GoalKind::Victory,
                            .nodes = {{.kind = ConditionKind::Count, .hand = 1, .value = 0, .houses = 1}}};
    const kr::sim::Goal lose{
        .kind = GoalKind::Survive,
        .nodes = {
            {.kind = ConditionKind::Count, .op = CompareOp::AtLeast, .hand = 0, .value = 1, .houses = 1}}};
    for (const auto& [goal, expected] :
         {std::pair{win, HandOutcome::Won}, std::pair{lose, HandOutcome::Lost}}) {
        kr::sim::World world = makeWorld();
        REQUIRE(world.setGoals(0, {goal}));
        CHECK_FALSE(kr::game::decidedOutcome(world, 0)); // a new match has no outcome yet
        world.tick();
        REQUIRE(world.handOutcome(0) == expected);

        kr::sim::World loaded = makeWorld();
        REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == kr::core::ReadError::None);
        CHECK(kr::game::decidedOutcome(loaded, 0) == expected);
        CHECK_FALSE(kr::game::decidedOutcome(loaded, 1)); // a hand without goals plays on
    }
}
