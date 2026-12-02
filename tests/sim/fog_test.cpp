#include "archive_helpers.hpp"

#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/fog.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using kr::core::ReadError;
using kr::sim::Alliance;
using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::FogMode;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitDefinitions;
using kr::sim::UnitType;
using kr::sim::World;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    constexpr UnitType kSerf{0};
    constexpr std::int32_t kWidth = 20;
    constexpr std::int32_t kHeight = 6;

    UnitDefinitions unitDefinitions() {
        UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.id = 0;
        type.key = "serf";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stats[0].sight = 2;
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.interaction.push = 1000;
        return definitions;
    }

    const kr::sim::PassabilityRules& passabilityRules() {
        static const kr::sim::PassabilityRules rules = [] {
            const auto kinds =
                kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
            REQUIRE(kinds.ok());
            const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
            return kr::sim::PassabilityRules(kinds.table, objects);
        }();
        return rules;
    }

    World makeWorld() {
        constexpr std::uint64_t kSeed = 1; // a fixed match seed
        return World(Terrain(kWidth, kHeight), kSeed, {}, unitDefinitions(), passabilityRules());
    }

    void ally(World& world, std::uint8_t a, std::uint8_t b) {
        world.setAlliance(a, b, Alliance::Ally);
        world.setAlliance(b, a, Alliance::Ally);
    }

    // A serf of hand 0 that walked `steps` tiles east from (2, 2) under dynamic fog.
    World walkedWorld(std::size_t steps) {
        World world = makeWorld();
        const EntityId<Unit> serf =
            world.insertUnit(kSerf, 0, {2, 2}, Direction::E, 1000); // fed past the walk
        REQUIRE_FALSE(serf.empty());
        world.startFog(FogMode::Dynamic);
        if (steps > 0) {
            const std::vector<Direction> route(steps, Direction::E);
            REQUIRE(world.walkUnit(serf, route));
            for (int i = 0; i < 200; ++i) {
                world.tick();
            }
        }
        return world;
    }

}

// ADR-0029 fog groups: a clique of mutual alliances shares one group; a one-way Ally or a connected set
// that is not a clique gives each hand its own group; a fogShare pair breaks a clique.
TEST_CASE("Fog groups are cliques of mutual alliances", "[sim][fog]") {
    World world = makeWorld();
    ally(world, 0, 1);
    ally(world, 1, 2);
    ally(world, 0, 2);
    ally(world, 4, 5); // 4-5-6 is a chain, 4 and 6 enemies
    ally(world, 5, 6);
    world.setAlliance(7, 8, Alliance::Ally); // one way only
    world.startFog(FogMode::Dynamic);
    const kr::sim::FogState& fog = world.fog();
    CHECK(fog.groupOf(0) == fog.groupOf(1));
    CHECK(fog.groupOf(0) == fog.groupOf(2));
    CHECK(fog.groupOf(0) != fog.groupOf(3));
    CHECK(fog.groupOf(4) != fog.groupOf(5));
    CHECK(fog.groupOf(5) != fog.groupOf(6));
    CHECK(fog.groupOf(4) != fog.groupOf(6));
    CHECK(fog.groupOf(7) != fog.groupOf(8));

    const std::array<std::pair<std::uint8_t, std::uint8_t>, 1> share{{{0, 1}}};
    world.startFog(FogMode::Dynamic, share);
    CHECK(world.fog().groupOf(0) != world.fog().groupOf(1));
    CHECK(world.fog().groupOf(0) != world.fog().groupOf(2));
    CHECK(world.fog().groupOf(1) != world.fog().groupOf(2));
}

TEST_CASE("Dynamic fog: a unit explores and shows its disc, leaving keeps it explored only", "[sim][fog]") {
    const World start = walkedWorld(0);
    const kr::sim::FogState& before = start.fog();
    CHECK(before.isExplored(0, {2, 2}));
    CHECK(before.isVisible(0, {2, 2}));
    CHECK_FALSE(before.isExplored(0, {12, 2}));
    CHECK_FALSE(before.isVisible(1, {2, 2})); // another hand, an enemy

    const World moved = walkedWorld(10);
    std::vector<TilePos> tiles;
    moved.units().forEachAlive(
        [&tiles](EntityId<Unit>, const Unit& unit) { tiles.push_back(unit.logicalTile()); });
    REQUIRE(tiles == std::vector<TilePos>{TilePos{12, 2}});
    const kr::sim::FogState& after = moved.fog();
    CHECK(after.isExplored(0, {2, 2}));
    CHECK_FALSE(after.isVisible(0, {2, 2}));
    CHECK(after.isExplored(0, {12, 2}));
    CHECK(after.isVisible(0, {12, 2}));
}

TEST_CASE("Fog survives a save and load: same hash, viewers rebuilt from the source table", "[sim][fog]") {
    const World world = walkedWorld(5);
    const auto bytes = saveState(world);
    World loaded = makeWorld();
    REQUIRE(loadState(bytes, loaded) == ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(world));
    CHECK(loaded.fog().mode() == FogMode::Dynamic);
    CHECK(loaded.fog().viewersMatchSources(loaded.houseTypes()));
    for (std::int32_t y = 0; y < kHeight; ++y) {
        for (std::int32_t x = 0; x < kWidth; ++x) {
            INFO(x << ", " << y);
            CHECK(loaded.fog().isVisible(0, {x, y}) == world.fog().isVisible(0, {x, y}));
            CHECK(loaded.fog().isExplored(0, {x, y}) == world.fog().isExplored(0, {x, y}));
        }
    }
}
