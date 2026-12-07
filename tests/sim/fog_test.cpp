#include "archive_helpers.hpp"

#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/fog.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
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

namespace {

    constexpr TilePos kWestSerf{2, 2};  // hand 0
    constexpr TilePos kEastSerf{16, 2}; // hand 1

    // Hand 0's serf in the west, hand 1's in the east, alliances 0 -> 1 and 1 -> 2 one way only.
    World chainWorld() {
        World world = makeWorld();
        REQUIRE_FALSE(world.insertUnit(kSerf, 0, kWestSerf, Direction::E, 1000).empty());
        REQUIRE_FALSE(world.insertUnit(kSerf, 1, kEastSerf, Direction::W, 1000).empty());
        world.setAlliance(0, 1, Alliance::Ally);
        world.setAlliance(1, 2, Alliance::Ally);
        world.startFog(FogMode::Dynamic);
        return world;
    }

}

// Remake RevealForTeam (alliance-map.md 1): hand Y receives hand X's reveals iff X sees Y as Ally, directed
// and not transitive.
TEST_CASE("Fog sharing follows directed alliances, not their chains", "[sim][fog]") {
    World world = chainWorld();
    const kr::sim::FogState& fog = world.fog();
    CHECK(fog.isVisible(1, kWestSerf)); // 0 -> 1
    CHECK(fog.isExplored(1, kWestSerf));
    CHECK_FALSE(fog.isVisible(0, kEastSerf)); // 1 -> 0 is Enemy
    CHECK_FALSE(fog.isExplored(0, kEastSerf));
    CHECK(fog.isVisible(2, kEastSerf));       // 1 -> 2
    CHECK_FALSE(fog.isVisible(2, kWestSerf)); // 0 -> 1 -> 2 does not chain
    CHECK_FALSE(fog.isExplored(2, kWestSerf));
    CHECK_FALSE(fog.isExplored(3, kWestSerf));
    CHECK_FALSE(fog.isExplored(3, kEastSerf));

    SECTION("a break keeps the shared tiles explored but stops showing them") {
        world.setAlliance(0, 1, Alliance::Enemy);
        world.tick();
        CHECK(world.fog().isExplored(1, kWestSerf));
        CHECK_FALSE(world.fog().isVisible(1, kWestSerf));
        CHECK(world.fog().isVisible(0, kWestSerf));
    }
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

// Audit AU 1a: a source whose stamp covers tiles its hand never explored is no state the sim produces.
TEST_CASE("A load rejects a fog source over tiles its hand has not explored", "[sim][fog]") {
    const World world = walkedWorld(0);
    auto bytes = saveState(world);
    const auto fog = saveState(world.fog());
    const auto fogAt = std::ranges::search(bytes, fog);
    REQUIRE(fogAt.begin() != bytes.end());
    const std::span<const std::uint8_t> plane = world.fog().exploredBits(0);
    REQUIRE_FALSE(plane.empty());
    std::vector<std::byte> pattern;
    for (const std::uint8_t bits : plane) {
        pattern.push_back(static_cast<std::byte>(bits));
    }
    const auto planeAt = std::ranges::search(fogAt, pattern);
    REQUIRE(planeAt.begin() != fogAt.end());
    REQUIRE(std::ranges::search(planeAt.end(), fogAt.end(), pattern.begin(), pattern.end()).empty());
    std::ranges::fill(planeAt, std::byte{0});
    World target = makeWorld();
    CHECK(loadState(bytes, target) == ReadError::InvalidValue);
}

TEST_CASE("Shared fog survives a save and load for every hand", "[sim][fog]") {
    const World world = chainWorld();
    const auto bytes = saveState(world);
    World loaded = makeWorld();
    REQUIRE(loadState(bytes, loaded) == ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(world));
    CHECK(loaded.fog().viewersMatchSources(loaded.houseTypes()));
    CHECK(loaded.fog().isVisible(1, kWestSerf));
    for (std::uint8_t hand = 0; hand < 4; ++hand) {
        for (std::int32_t y = 0; y < kHeight; ++y) {
            for (std::int32_t x = 0; x < kWidth; ++x) {
                INFO(int{hand} << ": " << x << ", " << y);
                CHECK(loaded.fog().isVisible(hand, {x, y}) == world.fog().isVisible(hand, {x, y}));
                CHECK(loaded.fog().isExplored(hand, {x, y}) == world.fog().isExplored(hand, {x, y}));
            }
        }
    }
}
