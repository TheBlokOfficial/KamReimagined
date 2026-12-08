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

// Audit AU 1a finding 1: setAlliance changes the read masks at once, so a save taken before the next tick
// (the loader rebuilds them from the saved alliances) must read and run like the live world.
TEST_CASE("A save right after setAlliance reads and ticks like the live world", "[sim][fog][save]") {
    World world = chainWorld();
    world.tick();
    world.setAlliance(0, 1, Alliance::Enemy); // breaks the share 0 -> 1
    world.setAlliance(2, 0, Alliance::Ally);  // hand 0 now receives hand 2's reveals
    World loaded = makeWorld();
    REQUIRE(loadState(saveState(world), loaded) == ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(world));
    const auto sameReads = [&] {
        for (std::uint8_t hand = 0; hand < 4; ++hand) {
            for (std::int32_t y = 0; y < kHeight; ++y) {
                for (std::int32_t x = 0; x < kWidth; ++x) {
                    INFO(int{hand} << ": " << x << ", " << y << " at tick " << world.tickCount());
                    CHECK(loaded.fog().isVisible(hand, {x, y}) == world.fog().isVisible(hand, {x, y}));
                    CHECK(loaded.fog().isExplored(hand, {x, y}) == world.fog().isExplored(hand, {x, y}));
                }
            }
        }
    };
    sameReads();
    CHECK_FALSE(world.fog().isVisible(1, kWestSerf)); // the break shows at once
    for (int i = 0; i < 5; ++i) {
        world.tick();
        loaded.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(world));
    }
    sameReads();
    CHECK(loaded.fog().viewersMatchSources(loaded.houseTypes()));
}

namespace {

    // A dynamic fog with hand 0 exploring around (3, 3) and one remembered tile on an explored tile.
    kr::sim::FogState fogWithMemory() {
        kr::sim::FogState fog(kWidth, kHeight);
        fog.start(FogMode::Dynamic);
        fog.explore(0, {3, 3}, 2);
        std::uint32_t tile = 0;
        while (!fog.isExplored(
            0, {static_cast<std::int32_t>(tile % kWidth), static_cast<std::int32_t>(tile / kWidth)})) {
            ++tile;
        }
        kr::sim::SeenTile look;
        look.tile = tile;
        look.object = 5;
        fog.rememberTiles(std::span<const kr::sim::SeenTile>(&look, 1), [](std::uint32_t at) {
            kr::sim::SeenTile live;
            live.tile = at;
            return live;
        });
        REQUIRE(fog.seenTiles(0).size() == 1);
        return fog;
    }

    kr::sim::FogState freshFog() {
        return kr::sim::FogState(kWidth, kHeight);
    }

    std::size_t findOnce(const std::vector<std::byte>& bytes, const std::vector<std::byte>& pattern) {
        const auto at = std::ranges::search(bytes, pattern);
        REQUIRE(at.begin() != bytes.end());
        REQUIRE(std::ranges::search(at.end(), bytes.end(), pattern.begin(), pattern.end()).empty());
        return static_cast<std::size_t>(at.begin() - bytes.begin());
    }

    std::vector<std::byte> planeOf(const kr::sim::FogState& fog) {
        std::vector<std::byte> plane;
        for (const std::uint8_t bits : fog.exploredBits(0)) {
            plane.push_back(static_cast<std::byte>(bits));
        }
        return plane;
    }

    // The offset of the first byte in which two saves of the same layout differ.
    std::size_t firstDifference(const std::vector<std::byte>& a, const std::vector<std::byte>& b) {
        REQUIRE(a.size() == b.size());
        const auto [left, right] = std::ranges::mismatch(a, b);
        REQUIRE(left != a.end());
        return static_cast<std::size_t>(left - a.begin());
    }

}

// Audit AU 1a, missing test 4: a patched fog table loads only when the sim could have produced it.
TEST_CASE("The fog load rejects tables the sim cannot produce", "[sim][fog][save]") {
    const kr::sim::FogState fog = fogWithMemory();
    const auto good = saveState(fog);
    {
        kr::sim::FogState target = freshFog();
        REQUIRE(loadState(good, target) == ReadError::None);
        CHECK(hashOfState(target) == hashOfState(fog));
        CHECK(target.seenTiles(0).size() == 1);
    }
    const std::vector<std::byte> plane = planeOf(fog);
    REQUIRE_FALSE(plane.empty());
    const std::size_t planeAt = findOnce(good, plane);

    SECTION("a remembered tile on an unexplored tile") {
        auto bytes = good;
        std::fill_n(bytes.begin() + static_cast<std::ptrdiff_t>(planeAt), plane.size(), std::byte{0});
        kr::sim::FogState target = freshFog();
        CHECK(loadState(bytes, target) == ReadError::InvalidValue);
    }
    SECTION("an explored plane of the wrong size") {
        auto bytes = good;
        REQUIRE(planeAt >= 4);
        REQUIRE(bytes[planeAt - 4] == static_cast<std::byte>(plane.size())); // the u32 length, low byte
        bytes[planeAt - 4] = static_cast<std::byte>(plane.size() - 1);
        bytes.erase(bytes.begin() + static_cast<std::ptrdiff_t>(planeAt + plane.size() - 1));
        kr::sim::FogState target = freshFog();
        CHECK(loadState(bytes, target) == ReadError::InvalidValue);
    }
    SECTION("remembered tiles in classic mode") {
        kr::sim::FogState classic = freshFog();
        classic.start(FogMode::Classic);
        kr::sim::FogState dynamic = freshFog();
        dynamic.start(FogMode::Dynamic);
        const std::size_t modeAt = firstDifference(saveState(classic), saveState(dynamic));
        auto bytes = good;
        REQUIRE(bytes[modeAt] == saveState(dynamic)[modeAt]);
        bytes[modeAt] = saveState(classic)[modeAt];
        kr::sim::FogState target = freshFog();
        CHECK(loadState(bytes, target) == ReadError::InvalidValue);
    }
    SECTION("knowsAll bits past the hands") {
        kr::sim::FogState knows = fogWithMemory();
        knows.setKnowsAll(0, true);
        const std::size_t flagAt = firstDifference(good, saveState(knows)); // bit 0 of the u32 flags
        auto bytes = good;
        const std::uint8_t bit = kr::sim::kMaxPlayers;
        bytes[flagAt + bit / 8] |= static_cast<std::byte>(1U << (bit % 8));
        kr::sim::FogState target = freshFog();
        CHECK(loadState(bytes, target) == ReadError::InvalidValue);
    }
}

TEST_CASE("The fog load rejects source rows that are not in ascending slot order", "[sim][fog][save]") {
    World world = makeWorld();
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {2, 2}, Direction::E, 1000).empty());
    REQUIRE_FALSE(world.insertUnit(kSerf, 0, {6, 2}, Direction::E, 1000).empty());
    world.startFog(FogMode::Dynamic);
    const auto good = saveState(world.fog());
    {
        kr::sim::FogState target = freshFog();
        REQUIRE(loadState(good, target) == ReadError::None);
    }
    // A row is slot, generation, x, y (u32 each), hand, house type, radius: 19 bytes; x and y locate it.
    constexpr std::size_t kRow = 19;
    const auto xy = [](std::uint8_t x) {
        return std::vector<std::byte>{static_cast<std::byte>(x),
                                      std::byte{0},
                                      std::byte{0},
                                      std::byte{0},
                                      std::byte{2},
                                      std::byte{0},
                                      std::byte{0},
                                      std::byte{0}};
    };
    const std::size_t row0 = findOnce(good, xy(2)) - 8;
    const std::size_t row1 = findOnce(good, xy(6)) - 8;
    REQUIRE(row1 == row0 + kRow);
    REQUIRE(std::to_integer<int>(good[row1]) == std::to_integer<int>(good[row0]) + 1); // consecutive slots

    SECTION("a duplicate slot") {
        auto bytes = good;
        bytes[row1] = bytes[row0];
        kr::sim::FogState target = freshFog();
        CHECK(loadState(bytes, target) == ReadError::InvalidValue);
    }
    SECTION("a descending slot") {
        auto bytes = good;
        bytes[row0] = std::byte{9};
        kr::sim::FogState target = freshFog();
        CHECK(loadState(bytes, target) == ReadError::InvalidValue);
    }
}
