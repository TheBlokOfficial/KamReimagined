#include "archive_helpers.hpp"
#include "unit_condition.hpp"

#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::GroupDied;
using kr::sim::OrderSource;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitDied;
using kr::sim::UnitRemoved;
using kr::sim::UnitType;
using kr::sim::World;
using kr::sim::WorldEvent;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    constexpr UnitType kSoldier{0};
    constexpr std::int16_t kMaxHitPoints = 3;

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

    // Count(Die, direction) = 3 + direction index, so the facing at the death matters (none without
    // `corpses`); regeneration every 10 ticks.
    World makeWorld(bool corpses = true) {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.id = 0;
        type.key = "soldier";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(1);
        definitions.stats[0].hitPoints = kMaxHitPoints;
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
        definitions.group = {.orderDoneEvery = 7,
                             .fightCheckEvery = 5,
                             .pushbackPerMember100 = 250,
                             .pushbackExponent100 = 107,
                             .turnStay = 50,
                             .exactAssignmentMax = 25,
                             .greedySwapPasses = 4};
        definitions.combat.hitPoints.restorePace = 10;
        kr::data::UnitCombatTraits traits;
        for (std::uint8_t d = 0; d < traits.dieCount.size(); ++d) {
            traits.dieCount[d] = static_cast<std::uint8_t>(3 + d);
        }
        if (corpses) {
            definitions.combatTraits = {traits};
        }
        return World(kr::sim::Terrain(16, 16), 1, {}, std::move(definitions), passabilityRules());
    }

    EntityId<Group> placeGroup(World& world, const std::vector<TilePos>& tiles) {
        std::vector<World::MemberPlacement> members;
        for (const TilePos tile : tiles) {
            members.push_back({.type = kSoldier, .tile = tile, .condition = kFedCondition});
        }
        const EntityId<Group> id = world.insertGroup(0, Direction::S, 2, members);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    // A walking group that loses a member mid-walk, and a lone unit hit once and regenerating.
    struct Battle {
        World world = makeWorld();
        EntityId<Group> group;
        EntityId<Unit> lone;

        Battle() {
            group = placeGroup(world, {{3, 3}, {4, 3}, {3, 4}, {4, 4}});
            lone = world.insertUnit(kSoldier, 1, {12, 12}, Direction::N, kFedCondition);
            REQUIRE_FALSE(lone.empty());
            REQUIRE(world.orderGroupWalk(group, {10, 6}, Direction::E, OrderSource::Player));
            for (int i = 0; i < 4; ++i) {
                world.tick();
            }
            world.hit(lone, 2, 0);
            world.kill(world.groups().get(group)->members[1], 1);
        }
    };

}

// ADR-0011 pkt 1, design E1 C1: a save during a death and a regeneration runs on like the original.
TEST_CASE("World save during dying and regeneration continues like the original run", "[sim][combat]") {
    Battle original;
    original.world.tick(); // the corpse lies at least 3 ticks
    World loaded = makeWorld();
    REQUIRE(loadState(saveState(original.world), loaded) == kr::core::ReadError::None);
    REQUIRE(hashOfState(loaded) == hashOfState(original.world));
    for (int i = 0; i < 60; ++i) {
        original.world.tick();
        loaded.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(original.world));
    }
    CHECK(original.world.units().get(original.lone)->hitPoints == kMaxHitPoints);
}

// Rules → Testy: the same seed and commands give the same state, a death in a group included.
TEST_CASE("World with a death in a group is deterministic", "[sim][combat]") {
    Battle first;
    Battle second;
    for (int i = 0; i < 200; ++i) {
        REQUIRE(hashOfState(first.world) == hashOfState(second.world));
        first.world.tick();
        second.world.tick();
    }
    CHECK(first.world.groups().get(first.group)->members.size() == 3);
}

// Design E11 C47: the corpse holds its tile until exactly Count(Die, direction) ticks after the death.
TEST_CASE("World frees a corpse's tile exactly Count(Die) ticks after the kill", "[sim][combat]") {
    World world = makeWorld();
    const TilePos tile{5, 5};
    const EntityId<Unit> id = world.insertUnit(kSoldier, 0, tile, Direction::S, kFedCondition);
    world.tick();
    world.kill(id, 1);
    const std::uint32_t dieTicks = 3 + static_cast<std::uint32_t>(Direction::S);
    for (std::uint32_t i = 1; i < dieTicks; ++i) {
        world.tick();
        INFO("tick " << i << " after the kill");
        REQUIRE(world.unitAt(tile) == id);
        REQUIRE(kr::sim::isDeadOrDying(*world.units().get(id)));
    }
    world.tick();
    CHECK(world.unitAt(tile).empty());
    CHECK(world.units().get(id) == nullptr);
}

// Design E11 C48, combat-tiebreaks.md Q1: the flag goes to the member nearest the fallen bearer by
// squared tile distance, the lower index on a tie, in the tick of the kill.
TEST_CASE("World gives a dead flag bearer's flag to the nearest member", "[sim][combat]") {
    World world = makeWorld();
    // Squared distances from the bearer: 4, 1, 1.
    const EntityId<Group> id = placeGroup(world, {{5, 5}, {7, 5}, {5, 6}, {4, 5}});
    const std::vector<EntityId<Unit>> before = world.groups().get(id)->members;
    world.kill(before[0], 1);
    const Group& group = *world.groups().get(id);
    REQUIRE(group.members.size() == 3);
    CHECK(group.members[0] == before[2]);
    CHECK(world.units().get(before[0])->group.empty());
}

// ADR-0011 pkt 10, 15: UnitDied on the corpse's tile before the GroupDied of the emptied group, both in
// the tick of the kill; the next tick starts with no events.
TEST_CASE("World reports UnitDied before GroupDied when a group's last member dies", "[sim][combat]") {
    World world = makeWorld();
    const EntityId<Group> group = placeGroup(world, {{5, 5}});
    const EntityId<Unit> id = world.groups().get(group)->members[0];
    world.kill(id, 1);
    const auto events = world.lastEvents();
    REQUIRE(events.size() == 2);
    CHECK(events[0] ==
          WorldEvent{UnitDied{.unit = id, .type = kSoldier, .owner = 0, .killerHand = 1, .tile = {5, 5}}});
    CHECK(events[1] == WorldEvent{GroupDied{.group = group, .owner = 0}});
    world.tick();
    CHECK(world.lastEvents().empty());
}

// ADR-0011 pkt 1, 10, 15: the corpse plays Die from step 0, one step per tick from the tick after the
// kill, and its closure Count(Die) ticks later reports UnitRemoved on its tile.
TEST_CASE("World animates a corpse and reports UnitRemoved when it closes", "[sim][combat]") {
    World world = makeWorld();
    const TilePos tile{5, 5};
    const EntityId<Unit> id = world.insertUnit(kSoldier, 0, tile, Direction::S, kFedCondition);
    world.tick();
    world.kill(id, 1);
    REQUIRE(kr::sim::animationOf(world.units().get(id)->action) == kr::data::UnitAction::Die);
    REQUIRE(world.units().get(id)->animStep == 0);
    const std::uint32_t dieTicks = 3 + static_cast<std::uint32_t>(Direction::S);
    for (std::uint32_t i = 1; i < dieTicks; ++i) {
        world.tick();
        INFO("tick " << i << " after the kill");
        REQUIRE(world.units().get(id)->animStep == i);
        REQUIRE(world.lastEvents().empty());
    }
    world.tick();
    const auto events = world.lastEvents();
    REQUIRE(events.size() == 1);
    CHECK(events[0] == WorldEvent{UnitRemoved{.unit = id, .type = kSoldier, .owner = 0, .tile = tile}});
}

// ADR-0011 pkt 10: with no die animation the unit is removed in the tick of its death, after UnitDied.
TEST_CASE("World reports UnitDied then UnitRemoved for a death without a corpse", "[sim][combat]") {
    World world = makeWorld(false);
    const TilePos tile{5, 5};
    const EntityId<Unit> id = world.insertUnit(kSoldier, 0, tile, Direction::S, kFedCondition);
    world.kill(id, 2);
    const auto events = world.lastEvents();
    REQUIRE(events.size() == 2);
    CHECK(events[0] ==
          WorldEvent{UnitDied{.unit = id, .type = kSoldier, .owner = 0, .killerHand = 2, .tile = tile}});
    CHECK(events[1] == WorldEvent{UnitRemoved{.unit = id, .type = kSoldier, .owner = 0, .tile = tile}});
    CHECK(world.unitAt(tile).empty());
}
