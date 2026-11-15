#include "archive_helpers.hpp"
#include "unit_condition.hpp"

#include <kr/core/random.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/jam_meter.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::InteractionStatus;
using kr::sim::Terrain;
using kr::sim::TileLock;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::WalkAction;
using kr::sim::World;
using kr::sim::test::hashOfState;

namespace {

    constexpr kr::sim::UnitType kSerf{0};
    constexpr std::uint8_t kDiagonalObject = 20;
    const std::vector<Direction> kSouth{Direction::S};
    const std::vector<Direction> kNorth{Direction::N};

    const kr::data::MovementRules& shipped() {
        static const kr::data::MovementRules rules = [] {
            const auto movement =
                kr::data::readMovementRules(std::string(KR_UNITS_ASSETS_DIR) + "/movement.json");
            REQUIRE(movement.ok());
            return movement.rules;
        }();
        return rules;
    }

    World makeWorld(Terrain terrain, const kr::data::JamRules& jam) {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        objects[kDiagonalObject].diagonalBlocked = true;
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.key = "serf";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.interaction = shipped().interaction;
        definitions.outOfTheWay = shipped().outOfTheWay;
        definitions.jam = jam;
        return World(std::move(terrain), 1, {}, std::move(definitions),
                     kr::sim::PassabilityRules(kinds.table, objects));
    }

    // Locks the tiles around `centre` that are not in `open`.
    void lockAround(Terrain& terrain, TilePos centre, const std::vector<TilePos>& open) {
        for (int code = 0; code < kr::sim::kDirectionCount; ++code) {
            const TilePos tile = kr::sim::neighbour(centre, static_cast<Direction>(code));
            if (std::find(open.begin(), open.end(), tile) == open.end()) {
                terrain.setTileLock(tile.x, tile.y, TileLock::House);
            }
        }
    }

    EntityId<Unit> place(World& world, TilePos tile, std::uint8_t owner = 0) {
        const EntityId<Unit> id = world.insertUnit(kSerf, owner, tile, Direction::S, kFedCondition);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    const Unit& unitOf(const World& world, EntityId<Unit> id) {
        const Unit* unit = world.units().get(id);
        REQUIRE(unit != nullptr);
        return *unit;
    }

    const WalkAction& walkOf(const World& world, EntityId<Unit> id) {
        const auto* walk = std::get_if<WalkAction>(&unitOf(world, id).action);
        REQUIRE(walk != nullptr);
        return *walk;
    }

    void tickTo(World& world, std::uint32_t tick) {
        while (world.tickCount() < tick) {
            world.tick();
        }
    }

    // Ticks until the unit stands on `goal`.
    void settle(World& world, EntityId<Unit> id, TilePos goal) {
        for (int i = 0; i < 60 && !(unitOf(world, id).tile == goal && !unitOf(world, id).isStepping()); ++i) {
            world.tick();
        }
        REQUIRE(unitOf(world, id).tile == goal);
    }

    kr::core::RandomStream streamOf(std::uint32_t slot, std::uint32_t nonce) {
        return kr::core::RandomStream(
            kr::core::RngKey{.seed = 1 + nonce % 97,
                             .domain = static_cast<std::uint16_t>(kr::sim::RngDomain::UnitMove),
                             .salt = 0,
                             .subject = slot,
                             .nonce = nonce});
    }

}

// T9 (movement review Â§12, I6): a locked tile, an impassable one and a diagonal step that
// canStepDiagonal forbids are never chosen, although each is free and would win; with none left the
// unit keeps its own tile.
TEST_CASE("getOutOfTheWay skips locked, impassable and diagonal-blocked tiles", "[sim][unit][jam]") {
    for (const bool seOpen : {true, false}) {
        Terrain terrain(10, 10);
        // N is water (vertices of tile (5,4)); the object on tile (5,6) blocks the SW diagonal (the tile
        // right-below decides) while S itself is locked.
        for (const TilePos vertex : {TilePos{5, 4}, TilePos{6, 4}, TilePos{6, 5}, TilePos{5, 5}}) {
            terrain.setVertexKind(vertex.x, vertex.y, kr::sim::TerrainKind::Water);
        }
        terrain.setTileObject(5, 6, kDiagonalObject);
        std::vector<TilePos> open{{5, 4}, {4, 6}};
        if (seOpen) {
            open.push_back({6, 6});
        }
        lockAround(terrain, {5, 5}, open);
        World world = makeWorld(std::move(terrain), {});
        const EntityId<Unit> unit = place(world, {5, 5});
        for (std::uint32_t nonce = 0; nonce < 100; ++nonce) {
            auto random = streamOf(unit.slot, nonce);
            const TilePos aside = world.getOutOfTheWay(unitOf(world, unit), std::nullopt, false, random).tile;
            REQUIRE(aside == (seOpen ? TilePos{6, 6} : TilePos{5, 5}));
        }
    }
}

// Terrain-pace.md Â§3: the pusher's own tile is a candidate; when the pusher was pushed itself, choosing it
// is a bad exchange.
TEST_CASE("getOutOfTheWay reports a bad exchange only for a pusher that was pushed", "[sim][unit][jam]") {
    Terrain terrain(10, 10);
    lockAround(terrain, {5, 5}, {{4, 5}});
    World world = makeWorld(std::move(terrain), {});
    const EntityId<Unit> unit = place(world, {5, 5});
    place(world, {4, 5});
    for (const bool pushed : {false, true}) {
        auto random = streamOf(unit.slot, 1);
        const World::OutOfTheWay aside =
            world.getOutOfTheWay(unitOf(world, unit), TilePos{4, 5}, pushed, random);
        CHECK(aside.tile == TilePos{4, 5});
        CHECK(aside.badExchange == pushed);
    }
}

// T9: Jam lowers a tile's weight by jam * J = 300 * 3 = 900 against a random term below 2000, so of two
// free tiles the jammed (first in the order) one wins when r1 - 900 > r2: P = (1100/2000)^2 / 2 = 0.15
// (unjammed 0.5). The 1200..1800 bounds are about 8 sigma (sigma = 36) around 1512 of 10^4 draws.
TEST_CASE("Jam lowers the chance that getOutOfTheWay picks a tile", "[sim][unit][jam]") {
    Terrain terrain(10, 10);
    const std::vector<TilePos> open{{3, 0}, {3, 1}, {2, 1}, {3, 2}, {3, 3}};
    for (std::int32_t y = 0; y < 10; ++y) {
        for (std::int32_t x = 0; x < 10; ++x) {
            if (std::find(open.begin(), open.end(), TilePos{x, y}) == open.end()) {
                terrain.setTileLock(x, y, TileLock::House);
            }
        }
    }
    World world = makeWorld(std::move(terrain), {.perPush = 3, .decay = 0, .period = 200, .max = 255});
    const EntityId<Unit> pusher = place(world, {3, 0});
    place(world, {3, 1}); // pushed to the only free tile (2,1): (3,1) and (2,1) get jam 3
    const EntityId<Unit> chooser = place(world, {3, 2});
    REQUIRE(world.walkUnit(pusher, kSouth));
    settle(world, pusher, {3, 1});
    REQUIRE(world.walkUnit(pusher, kNorth));
    settle(world, pusher, {3, 0});
    REQUIRE(world.jamAt({3, 1}) == 3);
    REQUIRE(world.jamAt({3, 3}) == 0);

    int jammed = 0;
    for (std::uint32_t nonce = 0; nonce < 10000; ++nonce) {
        auto random = streamOf(chooser.slot, nonce);
        const TilePos aside = world.getOutOfTheWay(unitOf(world, chooser), std::nullopt, false, random).tile;
        REQUIRE((aside == TilePos{3, 1} || aside == TilePos{3, 3})); // a free tile beats the pushable unit
        jammed += aside == TilePos{3, 1} ? 1 : 0;
    }
    CHECK(jammed >= 1200);
    CHECK(jammed <= 1800);
}

// T10: +perPush on the tile left and the tile taken, none on the pusher's tile; -decay at ticks
// t = idx mod period (idx = y * 10 + x = 43), clamped at 0.
TEST_CASE("A push jams the pushed unit's tiles and the jam decays by tile phase", "[sim][unit][jam]") {
    World world = makeWorld(Terrain(10, 10), {.perPush = 10, .decay = 3, .period = 200, .max = 255});
    const EntityId<Unit> pusher = place(world, {3, 3});
    const EntityId<Unit> idle = place(world, {3, 4});
    REQUIRE(world.walkUnit(pusher, kSouth));
    tickTo(world, 2);
    REQUIRE(walkOf(world, idle).status == InteractionStatus::Pushed);
    CHECK(world.jamAt({3, 4}) == 10);
    CHECK(world.jamAt(walkOf(world, idle).target) == 10);
    CHECK(world.jamAt({3, 3}) == 0);

    const std::array<std::pair<std::uint32_t, int>, 6> expected{
        {{42, 10}, {43, 7}, {242, 7}, {243, 4}, {443, 1}, {643, 0}}};
    for (const auto& [tick, value] : expected) {
        tickTo(world, tick);
        CHECK(world.jamAt({3, 4}) == value);
    }
}

TEST_CASE("The JamMeter saturates at the maximum and at zero", "[sim][jam]") {
    const kr::data::JamRules rules{.perPush = 1, .decay = 3, .period = 200, .max = 255};
    kr::sim::JamMeter meter(4);
    meter.add(1, 5, 200, rules);
    meter.add(1, 5, 200, rules);
    CHECK(meter.valueAt(1, 200, rules) == 255);
    CHECK(meter.valueAt(1, 201, rules) == 252); // tile 1 is scanned in ticks 1, 201, ...
    CHECK(meter.valueAt(1, 201 + 200 * 90, rules) == 0);
}

// T8: the pusher waits as Pushing without stepping, the pushed unit steps aside, then the pusher walks on.
TEST_CASE("A pusher waits as Pushing, then takes the vacated tile", "[sim][unit][interaction]") {
    World world = makeWorld(Terrain(10, 10), shipped().jam);
    const EntityId<Unit> pusher = place(world, {3, 3});
    const EntityId<Unit> idle = place(world, {3, 4});
    REQUIRE(world.walkUnit(pusher, kSouth));
    tickTo(world, 2);
    CHECK(walkOf(world, pusher).status == InteractionStatus::Pushing);
    CHECK_FALSE(unitOf(world, pusher).isStepping());
    const TilePos aside = walkOf(world, idle).target;

    settle(world, pusher, {3, 4});
    for (int i = 0; i < 12; ++i) {
        world.tick();
    }
    CHECK(unitOf(world, idle).tile == aside);
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, idle).action));
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, pusher).action));
}

// KaM Remake takes the deciding count once, before the rows: when the pushed unit is gone and an idle unit
// stands on its tile, the pusher's count restarts at 0 but this tick's push still goes by the old count.
TEST_CASE("A new idle blocker is pushed in the tick its pusher notices the change",
          "[sim][unit][interaction]") {
    World world = makeWorld(Terrain(10, 10), shipped().jam);
    const EntityId<Unit> pusher = place(world, {3, 3});
    place(world, {3, 4});
    REQUIRE(world.walkUnit(pusher, kSouth));
    tickTo(world, 2);
    REQUIRE(walkOf(world, pusher).status == InteractionStatus::Pushing);
    // The pushed unit frees its tile when its step starts, a tick before the pusher, updated first, can
    // take it: the tile is vacant at the end of that tick.
    for (int i = 0; i < 60 && !world.unitAt({3, 4}).empty(); ++i) {
        world.tick();
    }
    REQUIRE(world.unitAt({3, 4}).empty());
    REQUIRE_FALSE(unitOf(world, pusher).isStepping());
    REQUIRE(walkOf(world, pusher).status == InteractionStatus::Pushing);

    const EntityId<Unit> second = place(world, {3, 4});
    world.tick();
    CHECK(walkOf(world, second).status == InteractionStatus::Pushed);
    CHECK(walkOf(world, pusher).status == InteractionStatus::Pushing);
}

// KaM Remake always makes the push: with every tile around the blocker locked it has nowhere to go, so the
// pusher waits as Pushing and the blocker keeps standing, with no jam.
TEST_CASE("A push with nowhere to send the blocker leaves it standing", "[sim][unit][interaction]") {
    Terrain terrain(10, 10);
    lockAround(terrain, {3, 4}, {});
    World world = makeWorld(std::move(terrain), shipped().jam);
    const EntityId<Unit> pusher = place(world, {3, 3});
    const EntityId<Unit> blocker = place(world, {3, 4});
    REQUIRE(world.walkUnit(pusher, kSouth));
    tickTo(world, 2);
    CHECK(walkOf(world, pusher).status == InteractionStatus::Pushing);
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, blocker).action));
    CHECK(world.jamAt({3, 4}) == 0);
    tickTo(world, 60);
    CHECK(unitOf(world, pusher).tile == TilePos{3, 3});
    CHECK(unitOf(world, blocker).tile == TilePos{3, 4});
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, blocker).action));
}

// Movement review I2: an animal is waited for, never pushed, and a refused push leaves no jam.
TEST_CASE("An animal is not pushed and leaves no jam", "[sim][unit][interaction]") {
    World world = makeWorld(Terrain(10, 10), shipped().jam);
    const EntityId<Unit> pusher = place(world, {3, 3});
    const EntityId<Unit> animal = place(world, {3, 4}, kr::sim::kNatureOwner);
    REQUIRE(world.walkUnit(pusher, kSouth));
    tickTo(world, 60);
    CHECK(world.unitAt({3, 4}) == animal);
    CHECK(walkOf(world, pusher).status == InteractionStatus::None);
    CHECK(world.jamAt({3, 4}) == 0);
}

namespace {

    World pushingWorld() {
        World world = makeWorld(Terrain(10, 10), {.perPush = 10, .decay = 3, .period = 200, .max = 255});
        const EntityId<Unit> pusher = place(world, {3, 3});
        place(world, {3, 4});
        REQUIRE(world.walkUnit(pusher, std::vector<Direction>{Direction::S, Direction::S}));
        return world;
    }

}

// Same scenario twice: the same hash in every tick through the push, and across the first decay of the
// pushed tile (tick 43). A world loaded in the middle of the push, JamMeter included, continues alike.
TEST_CASE("Pushes are deterministic and survive a save and load", "[sim][unit][jam][archive]") {
    World first = pushingWorld();
    World second = pushingWorld();
    tickTo(first, 3);
    tickTo(second, 3);
    REQUIRE(first.jamAt({3, 4}) == 10);
    const auto bytes = kr::sim::test::saveState(first);
    World loaded = pushingWorld();
    REQUIRE(kr::sim::test::loadState(bytes, loaded) == kr::core::ReadError::None);
    REQUIRE(loaded.jamAt({3, 4}) == 10);
    for (int i = 0; i < 80; ++i) {
        first.tick();
        second.tick();
        loaded.tick();
        REQUIRE(hashOfState(first) == hashOfState(second));
        REQUIRE(hashOfState(first) == hashOfState(loaded));
    }
    CHECK(loaded.jamAt({3, 4}) == 7);
}
