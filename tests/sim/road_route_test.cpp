#include "unit_condition.hpp"

#include <kr/core/binary_stream.hpp>
#include <kr/core/state_hasher.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/walk_connect.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::core::ReadError;
using kr::sim::EntityId;
using kr::sim::Passability;
using kr::sim::RouteGoal;
using kr::sim::RouteMode;
using kr::sim::Terrain;
using kr::sim::TerrainKind;
using kr::sim::TileOverlay;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::WalkAction;
using kr::sim::World;

namespace {

    constexpr kr::sim::UnitType kWalker{0};
    constexpr std::uint64_t kSeed = 5; // a fixed match seed

    kr::sim::UnitDefinitions unitDefinitions() {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.id = 0;
        type.key = "walker";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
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

    // A road along y = 5 from x = 2 to 12 and down x = 12 to y = 9 (an L, so the free route cuts across it),
    // and a second, separate road along y = 12.
    Terrain roadTerrain() {
        Terrain terrain(16, 16);
        for (std::int32_t x = 2; x <= 12; ++x) {
            terrain.setTileOverlay(x, 5, TileOverlay::Road);
        }
        for (std::int32_t y = 5; y <= 9; ++y) {
            terrain.setTileOverlay(12, y, TileOverlay::Road);
        }
        for (std::int32_t x = 2; x <= 6; ++x) {
            terrain.setTileOverlay(x, 12, TileOverlay::Road);
        }
        return terrain;
    }

    World makeWorld() {
        return World(roadTerrain(), kSeed, {}, unitDefinitions(), passabilityRules());
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    const Unit& unitOf(const World& world, EntityId<Unit> id) {
        const Unit* unit = world.units().get(id);
        REQUIRE(unit != nullptr);
        return *unit;
    }

    const WalkAction* walkOf(const World& world, EntityId<Unit> id) {
        return std::get_if<WalkAction>(&unitOf(world, id).action);
    }

    // Precondition: an even, non-zero number of samples.
    double median(std::vector<double> samples) {
        std::sort(samples.begin(), samples.end());
        return (samples[samples.size() / 2 - 1] + samples[samples.size() / 2]) / 2.0;
    }
}

TEST_CASE("A walk in each route mode survives a round trip and continues the same", "[sim][save][road]") {
    struct Case {
        RouteMode mode;
        TilePos start;
    };
    // The lead-in mode starts off the road, the road mode on it.
    for (const Case& c : {Case{RouteMode::Free, {2, 2}}, Case{RouteMode::Road, {2, 5}},
                          Case{RouteMode::RoadLeadIn, {2, 2}}}) {
        CAPTURE(static_cast<int>(c.mode));
        World world = makeWorld();
        const EntityId<Unit> id = world.insertUnit(kWalker, 0, c.start, kr::sim::Direction::S, kFedCondition);
        REQUIRE_FALSE(id.empty());
        REQUIRE(world.walkUnitTo(id, RouteGoal{.target = {12, 9}}, c.mode));
        for (int i = 0; i < 25; ++i) {
            world.tick();
        }
        REQUIRE(walkOf(world, id) != nullptr);
        REQUIRE(walkOf(world, id)->mode == c.mode);

        const auto bytes = kr::sim::saveWorld(world);
        World loaded = makeWorld();
        REQUIRE(kr::sim::loadWorld(bytes, loaded) == ReadError::None);
        CHECK(stateHash(loaded) == stateHash(world));
        CHECK(kr::sim::saveWorld(loaded) == bytes);
        REQUIRE(walkOf(loaded, id) != nullptr);
        CHECK(walkOf(loaded, id)->mode == c.mode);

        for (int i = 0; i < 250; ++i) {
            world.tick();
            loaded.tick();
            REQUIRE(stateHash(loaded) == stateHash(world));
        }
        CHECK(unitOf(loaded, id).logicalTile() == TilePos{12, 9});
    }
}

TEST_CASE("roadConnected follows the road network through terrain changes", "[sim][road]") {
    World world = makeWorld();
    CHECK(world.roadConnected({2, 5}, {12, 9}));
    CHECK(world.roadConnected({12, 9}, {2, 5}));
    CHECK_FALSE(world.roadConnected({2, 5}, {2, 12})); // another road
    CHECK_FALSE(world.roadConnected({8, 8}, {8, 8}));  // no road
    CHECK_FALSE(world.roadConnected({8, 8}, {9, 8}));
    CHECK_FALSE(world.roadConnected({2, 5}, {8, 8}));
    CHECK_FALSE(world.roadConnected({2, 5}, {-1, 5})); // off the map

    // Water on the corners of tile (7, 5) cuts the road there.
    for (const TilePos vertex : {TilePos{7, 5}, TilePos{8, 5}, TilePos{7, 6}, TilePos{8, 6}}) {
        world.enqueue(kr::sim::SetVertexKind{.x = vertex.x, .y = vertex.y, .kind = TerrainKind::Water});
    }
    world.tick();
    REQUIRE_FALSE(world.lastTerrainDirty().empty());
    REQUIRE_FALSE(world.passability().passable(7, 5, Passability::WalkRoad));
    CHECK_FALSE(world.roadConnected({2, 5}, {12, 9}));
    CHECK(world.roadConnected({2, 5}, {5, 5}));
    CHECK(world.roadConnected({9, 5}, {12, 9}));
    CHECK_FALSE(world.roadConnected({8, 8}, {9, 8}));
}

// The Remake's wcRoad is 4-connected (pathfinding.md Q4 "WalkConnect", unit-placement.md O2).
TEST_CASE("roadConnected joins roads through edges, not corners", "[sim][road]") {
    Terrain terrain(16, 16);
    for (const TilePos tile : {TilePos{2, 2}, TilePos{3, 2}, TilePos{4, 3}, TilePos{5, 3}, TilePos{4, 4}}) {
        terrain.setTileOverlay(tile.x, tile.y, TileOverlay::Road);
    }
    const World world(std::move(terrain), kSeed, {}, unitDefinitions(), passabilityRules());
    CHECK(world.roadConnected({2, 2}, {3, 2}));
    CHECK(world.roadConnected({5, 3}, {4, 4}));       // through (4, 3)
    CHECK_FALSE(world.roadConnected({3, 2}, {4, 3})); // touch only at a corner
    CHECK_FALSE(world.roadConnected({2, 2}, {5, 3}));
}

TEST_CASE("A unit on a road route never leaves the road", "[sim][road]") {
    const auto walk = [](RouteMode mode) {
        World world = makeWorld();
        const EntityId<Unit> id = world.insertUnit(kWalker, 0, {2, 5}, kr::sim::Direction::S, kFedCondition);
        REQUIRE_FALSE(id.empty());
        REQUIRE(world.walkUnitTo(id, RouteGoal{.target = {12, 9}}, mode));
        bool offRoad = false;
        int ticks = 0;
        while (walkOf(world, id) != nullptr && ticks++ < 400) {
            world.tick();
            const Unit& unit = unitOf(world, id);
            offRoad = offRoad ||
                      !world.passability().passable(unit.tile.x, unit.tile.y, Passability::WalkRoad) ||
                      !world.passability().passable(unit.next.x, unit.next.y, Passability::WalkRoad);
        }
        REQUIRE(ticks < 400);
        CHECK(unitOf(world, id).logicalTile() == TilePos{12, 9});
        return offRoad;
    };
    CHECK_FALSE(walk(RouteMode::Road));
    CHECK(walk(RouteMode::Free)); // the control: the shortest way cuts the corner
}

// Run as `kr_sim_tests "[.benchmark]"`; prints the time of a whole-map relabel (PassabilityCache::update
// with a changed tile) on 1024 x 1024 and of the WalkRoad pass alone.
TEST_CASE("Whole-map relabel time with the WalkRoad passability", "[.benchmark]") {
    using Clock = std::chrono::steady_clock;
    constexpr std::int32_t kSize = 1024;
    for (const bool roads : {false, true}) {
        Terrain terrain(kSize, kSize);
        if (roads) {
            for (std::int32_t line = 32; line < kSize; line += 64) {
                for (std::int32_t i = 0; i < kSize; ++i) {
                    terrain.setTileOverlay(i, line, TileOverlay::Road);
                    terrain.setTileOverlay(line, i, TileOverlay::Road);
                }
            }
        }
        kr::sim::PassabilityCache cache;
        cache.rebuild(terrain, passabilityRules());

        constexpr int kRepeats = 20;
        const auto start = Clock::now();
        for (int i = 0; i < kRepeats; ++i) {
            terrain.setTileOverlay(1, 1, (i % 2 == 0) ? TileOverlay::Road : TileOverlay::None);
            REQUIRE(cache.update(terrain, passabilityRules(), {0, 0, 3, 3}));
        }
        const double updateMs =
            std::chrono::duration<double, std::milli>(Clock::now() - start).count() / kRepeats;

        std::vector<kr::sim::PassabilityMask> flags(static_cast<std::size_t>(kSize) * kSize);
        for (std::int32_t y = 0; y < kSize; ++y) {
            for (std::int32_t x = 0; x < kSize; ++x) {
                flags[static_cast<std::size_t>(y) * kSize + static_cast<std::size_t>(x)] =
                    cache.flagsAt(x, y);
            }
        }
        const std::vector<std::uint8_t> diagonal(flags.size(), 0);
        std::vector<kr::sim::AreaId> areas(flags.size());
        const auto roadStart = Clock::now();
        for (int i = 0; i < kRepeats; ++i) {
            (void)kr::sim::labelWalkConnect(kSize, kSize, flags, Passability::WalkRoad, diagonal, areas);
        }
        const double roadMs =
            std::chrono::duration<double, std::milli>(Clock::now() - roadStart).count() / kRepeats;
        std::cout << "roads=" << roads << " relabel(5 passabilities)=" << updateMs
                  << " ms, WalkRoad pass alone=" << roadMs << " ms\n";
    }
}

// Prints median times and has no threshold, since they depend on the machine. A changed tile makes update
// relabel the whole map, so the two variants separate the cost of the rectangle from that of the relabel.
TEST_CASE("PassabilityCache update time on a 3x3 rect", "[sim][slow][benchmark]") {
    using Clock = std::chrono::steady_clock;
    constexpr int kSamples = 20;
    for (const std::int32_t size : {256, 1024}) {
        CAPTURE(size);
        const std::int32_t mid = size / 2;
        Terrain terrain(size, size);
        for (std::int32_t x = 0; x < size; ++x) {
            terrain.setTileOverlay(x, mid, TileOverlay::Road);
        }
        kr::sim::PassabilityCache cache;
        cache.rebuild(terrain, passabilityRules());
        const kr::sim::TileRect rect{mid - 1, mid - 1, mid + 2, mid + 2};

        std::vector<double> unchangedMs;
        for (int i = 0; i < kSamples; ++i) {
            const auto start = Clock::now();
            const bool changed = cache.update(terrain, passabilityRules(), rect);
            const auto end = Clock::now();
            REQUIRE_FALSE(changed);
            unchangedMs.push_back(std::chrono::duration<double, std::milli>(end - start).count());
        }

        std::vector<double> changedMs;
        for (int i = 0; i < kSamples; ++i) {
            const bool cut = i % 2 == 0;
            terrain.setTileOverlay(mid, mid, cut ? TileOverlay::None : TileOverlay::Road);
            const auto start = Clock::now();
            const bool changed = cache.update(terrain, passabilityRules(), rect);
            const auto end = Clock::now();
            REQUIRE(changed);
            changedMs.push_back(std::chrono::duration<double, std::milli>(end - start).count());
            const auto west = cache.walkConnectAt(mid - 2, mid, Passability::WalkRoad);
            const auto east = cache.walkConnectAt(mid + 2, mid, Passability::WalkRoad);
            REQUIRE((west != east) == cut);
        }

        std::cout << "PassabilityCache::update 3x3, size " << size << ": unchanged median "
                  << median(unchangedMs) << " ms, changed median " << median(changedMs) << " ms\n";
    }
}
