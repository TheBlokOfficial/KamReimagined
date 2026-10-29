// What the selection does with the frame's world events (docs/design/combat.md E16).

#include "game_input.hpp"

#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>
#include <vector>

using kr::game::GameInput;
using kr::game::GroupSelection;
using kr::sim::Direction;

namespace {

    constexpr kr::sim::UnitType kMilitia{14};

    kr::sim::World makeWorld() {
        const auto types = kr::data::readUnitTypes(std::filesystem::path(KR_UNITS_ASSETS_DIR) / "units.json");
        REQUIRE(types.ok());
        const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
        REQUIRE(kinds.ok());
        kr::data::UnitDatFile dat;
        dat.records.resize(kr::data::kUnitDatRecordCount);
        for (kr::data::UnitDatRecord& record : dat.records) {
            record.stats.hitPoints = 5;
        }
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        // Type 0: a wall of three tiles, x-2..x on row y of its position (x, y).
        kr::data::HouseTypeTable houses;
        kr::data::HousePlan plan{};
        for (std::size_t column = 0; column < 3; ++column) {
            plan[3][column] = kr::data::HousePlanTile::House;
        }
        houses.types.push_back({.id = 0, .key = "wall", .scriptId = 0, .plan = plan});
        return kr::sim::World(kr::sim::Terrain(16, 16), 2, houses,
                              kr::sim::makeUnitDefinitions(types.table, dat, {}),
                              kr::sim::PassabilityRules(kinds.table, objects));
    }

}

TEST_CASE("onEvents: the selected warrior's death selects the nearest living member", "[game][army]") {
    kr::sim::World world = makeWorld();
    // The leader stands far off, the second warrior is the one selected, the third is next to it.
    const std::vector<kr::sim::World::MemberPlacement> members{{.type = kMilitia, .tile = {12, 2}},
                                                               {.type = kMilitia, .tile = {3, 2}},
                                                               {.type = kMilitia, .tile = {4, 2}}};
    const auto group = world.insertGroup(0, Direction::N, 3, members);
    REQUIRE_FALSE(group.empty());
    const auto far = world.groups().get(group)->members[0];
    const auto selected = world.groups().get(group)->members[1];
    const auto near = world.groups().get(group)->members[2];

    GameInput input(world.terrainView(), kr::game::MapRect{0, {800, 600}}, {});
    input.select({group, selected});

    // Another warrior's death does not move the selection.
    world.kill(far, 1);
    input.onEvents(world, world.lastEvents());
    REQUIRE(input.selection());
    CHECK(input.selection()->member == selected);

    world.kill(selected, 1);
    input.onEvents(world, world.lastEvents());
    REQUIRE(input.selection());
    CHECK(input.selection()->group == group);
    CHECK(input.selection()->member == near);
}

TEST_CASE("onEvents: the destruction of the selected house clears the selection", "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(0, 0, 8, 8);
    const auto other = world.insertBuiltHouse(0, 0, 4, 4);
    REQUIRE_FALSE(house.empty());
    REQUIRE_FALSE(other.empty());

    GameInput input(world.terrainView(), kr::game::MapRect{0, {800, 600}}, {});
    input.selectHouse(house);

    world.destroyHouse(other, 1);
    input.onEvents(world, world.lastEvents());
    CHECK(input.houseSelection() == house);

    world.destroyHouse(house, 1);
    input.onEvents(world, world.lastEvents());
    CHECK(input.houseSelection().empty());
}

TEST_CASE("a house and a group are never selected together", "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(0, 0, 8, 8);
    const std::vector<kr::sim::World::MemberPlacement> members{{.type = kMilitia, .tile = {3, 2}}};
    const auto group = world.insertGroup(0, Direction::N, 1, members);
    REQUIRE_FALSE(group.empty());

    GameInput input(world.terrainView(), kr::game::MapRect{0, {800, 600}}, {});
    input.select({group, world.groups().get(group)->members[0]});
    input.selectHouse(house);
    CHECK_FALSE(input.selection());
    CHECK(input.houseSelection() == house);
    input.select({group, world.groups().get(group)->members[0]});
    CHECK(input.selection());
    CHECK(input.houseSelection().empty());
}