#include "archive_helpers.hpp"
#include "unit_condition.hpp"

#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/formation_assignment.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::GroupOrder;
using kr::sim::MemberOrderTask;
using kr::sim::OrderSource;
using kr::sim::PendingOrder;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::World;
using kr::sim::test::hashOfState;

// Deviation #28: a walker trades order targets with a member standing on its slot only when that member is
// closer to the walker's target, and a member that traded trades no more before it stands on its slot.
namespace {

    constexpr UnitType kSoldier{0};
    constexpr std::uint64_t kSeed = 1; // a fixed match seed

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

    // movement.json as shipped: the trade lives in its interaction and group sections.
    World makeWorld(Terrain terrain) {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.id = 0;
        type.key = "soldier";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        const auto movement =
            kr::data::readMovementRules(std::string(KR_UNITS_ASSETS_DIR) + "/movement.json");
        REQUIRE(movement.ok());
        definitions.pathCost = movement.rules.pathCost;
        definitions.walk = movement.rules.walk;
        definitions.group = movement.rules.group;
        definitions.interaction = movement.rules.interaction;
        definitions.outOfTheWay = movement.rules.outOfTheWay;
        definitions.jam = movement.rules.jam;
        return World(std::move(terrain), kSeed, {}, std::move(definitions), passabilityRules());
    }

    EntityId<Group> placeGroup(World& world, Direction direction, std::uint8_t unitsPerRow,
                               const std::vector<TilePos>& tiles) {
        std::vector<World::MemberPlacement> members;
        for (const TilePos tile : tiles) {
            members.push_back({.type = kSoldier, .tile = tile, .condition = kFedCondition});
        }
        const EntityId<Group> id = world.insertGroup(0, direction, unitsPerRow, members);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    const Group& groupOf(const World& world, EntityId<Group> id) {
        const Group* group = world.groups().get(id);
        REQUIRE(group != nullptr);
        return *group;
    }

    const Unit& unitOf(const World& world, EntityId<Unit> id) {
        const Unit* unit = world.units().get(id);
        REQUIRE(unit != nullptr);
        return *unit;
    }

    // The member stands on its exact slot with its order taken: the only member a walker trades with.
    bool onSlot(const Unit& unit) {
        const auto* order = std::get_if<MemberOrderTask>(&unit.task);
        return order != nullptr && order->pending == PendingOrder::None && order->exact &&
               unit.tile == order->orderTile;
    }

    // Ticks the group's walk order to its end and checks every trade, seen as two members swapping their
    // indices (slots) in one tick: the walker, the one off its slot, gains on its target by taking the
    // standing member's tile, and has not traded since it last stood on its slot. Returns the trades.
    std::size_t tickCheckingTrades(World& world, EntityId<Group> id, std::uint32_t limit = 600) {
        std::size_t trades = 0;
        std::vector<EntityId<Unit>> traded;
        for (std::uint32_t tick = 0; tick < limit && groupOf(world, id).order != GroupOrder::None; ++tick) {
            const std::vector<EntityId<Unit>> before = groupOf(world, id).members;
            std::vector<Unit> units;
            for (const EntityId<Unit> member : before) {
                units.push_back(unitOf(world, member));
            }
            world.tick();
            const std::vector<EntityId<Unit>>& after = groupOf(world, id).members;
            REQUIRE(after.size() == before.size());
            for (std::size_t i = 0; i < before.size(); ++i) {
                for (std::size_t j = i + 1; j < before.size(); ++j) {
                    if (before[i] != after[j] || before[j] != after[i]) {
                        continue;
                    }
                    ++trades;
                    REQUIRE(onSlot(units[i]) != onSlot(units[j]));
                    const std::size_t walker = onSlot(units[i]) ? j : i;
                    const std::size_t standing = walker == i ? j : i;
                    const TilePos target = std::get<MemberOrderTask>(units[walker].task).orderTile;
                    INFO("tick " << world.tickCount() << ", members " << i << " and " << j);
                    CHECK(kr::sim::assignmentCost(units[standing].tile, target) <
                          kr::sim::assignmentCost(units[walker].tile, target));
                    CHECK(std::ranges::find(traded, before[walker]) == traded.end());
                    traded.push_back(before[i]);
                    traded.push_back(before[j]);
                }
            }
            std::erase_if(traded, [&](EntityId<Unit> member) { return onSlot(unitOf(world, member)); });
        }
        REQUIRE(groupOf(world, id).order == GroupOrder::None);
        return trades;
    }

    // A 4 x 5 group facing N at (12, 4), ordered 10 tiles south facing S: every row turns 180 degrees, so
    // members walk through the ones already on their slots.
    std::size_t marchTurned(World& world) {
        std::vector<TilePos> tiles;
        for (std::int32_t i = 0; i < 20; ++i) {
            const TilePos offset = kr::sim::groupOffset(Direction::N, i, 5);
            tiles.push_back({12 + offset.x, 4 + offset.y});
        }
        const EntityId<Group> id = placeGroup(world, Direction::N, 5, tiles);
        REQUIRE(world.orderGroupWalk(id, {12, 14}, Direction::S, OrderSource::Player));
        return tickCheckingTrades(world, id);
    }

}

// A U-shaped corridor: down x = 3, along y = 10, up x = 6 to the leader at (6, 3). The member ahead takes
// the slot reached first, (6, 5), and blocks the one behind on the way to (6, 4); it is closer to that
// slot, so the two trade and each walks on, without one walking back.
TEST_CASE("A walker trades slots with a member standing closer to its target", "[sim][group]") {
    REQUIRE(kr::sim::groupOffset(Direction::N, 1, 1) == TilePos{0, 1});
    Terrain terrain(16, 16);
    for (std::int32_t y = 0; y < 16; ++y) {
        for (std::int32_t x = 0; x < 16; ++x) {
            const bool open = ((x == 3 || x == 6) && y >= 3 && y <= 10) || (y == 10 && x >= 3 && x <= 6);
            if (!open) {
                terrain.setTileLock(x, y, kr::sim::TileLock::House);
            }
        }
    }
    World world = makeWorld(std::move(terrain));
    const EntityId<Group> id = placeGroup(world, Direction::N, 1, {{6, 3}, {3, 5}, {3, 7}});
    const EntityId<Unit> behind = groupOf(world, id).members[1];
    const EntityId<Unit> ahead = groupOf(world, id).members[2];
    REQUIRE(unitOf(world, behind).tile == TilePos{3, 5});
    REQUIRE(world.orderGroupWalk(id, {6, 3}, Direction::N, OrderSource::Player));
    REQUIRE(groupOf(world, id).members[1] == behind);

    CHECK(tickCheckingTrades(world, id) == 1);
    CHECK(groupOf(world, id).members[1] == ahead);
    CHECK(unitOf(world, ahead).tile == TilePos{6, 4});
    CHECK(unitOf(world, behind).tile == TilePos{6, 5});
}

// The checks of every trade in tickCheckingTrades: none sends a walker to a slot no closer than its own
// target, none chains through a member that traded already.
TEST_CASE("Trades in a turned march gain on the target and never chain", "[sim][group]") {
    World world = makeWorld(Terrain(24, 24));
    marchTurned(world);
}

TEST_CASE("A turned march with trades plays to the same state hash", "[sim][group]") {
    World first = makeWorld(Terrain(24, 24));
    World second = makeWorld(Terrain(24, 24));
    const std::size_t firstTrades = marchTurned(first);
    const std::size_t secondTrades = marchTurned(second);
    CHECK(firstTrades == secondTrades);
    CHECK(first.tickCount() == second.tickCount());
    CHECK(hashOfState(first) == hashOfState(second));
}
