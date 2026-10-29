// What the selection does with the frame's world events (docs/design/combat.md E16).

#include "game_input.hpp"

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
        return kr::sim::World(kr::sim::Terrain(16, 16), 2, {},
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
