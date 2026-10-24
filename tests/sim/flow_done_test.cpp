#include <kr/core/state_hasher.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// ADR-0013 pkt 12: the end of a Flow order.

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::Group;
using kr::sim::GroupOrder;
using kr::sim::MovementMode;
using kr::sim::OrderSource;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr UnitType kSoldier{0};
    constexpr std::uint64_t kSeed = 5; // a fixed match seed

    kr::sim::UnitDefinitions unitDefinitions() {
        const auto read = kr::data::readMovementRules(KR_UNITS_ASSETS_DIR "/movement.json");
        INFO(read.error.toString());
        REQUIRE(read.ok());
        const kr::data::MovementRules& movement = read.rules;
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition soldier;
        soldier.key = "soldier";
        definitions.types.types.push_back(soldier);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}}; // Speed 24
        definitions.pathCost = movement.pathCost;
        definitions.walk = movement.walk;
        definitions.group = movement.group;
        definitions.interaction = movement.interaction;
        definitions.outOfTheWay = movement.outOfTheWay;
        definitions.jam = movement.jam;
        definitions.alternative = movement.alternative;
        definitions.flow = movement.flow;
        return definitions;
    }

    kr::sim::PassabilityRules passabilityRules() {
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return {kinds.table, objects};
    }

    World makeWorld(Terrain terrain = Terrain(32, 32)) {
        return World(std::move(terrain), kSeed, {}, unitDefinitions(), passabilityRules(),
                     MovementMode::Flow);
    }

    TilePos slotTile(TilePos origin, Direction direction, std::size_t index, std::int32_t unitsPerRow) {
        const TilePos offset = kr::sim::groupOffset(direction, static_cast<std::int32_t>(index), unitsPerRow);
        return {origin.x + offset.x, origin.y + offset.y};
    }

    EntityId<Group> insertBlock(World& world, TilePos origin, std::size_t count, std::int32_t unitsPerRow) {
        std::vector<World::MemberPlacement> placements;
        for (std::size_t i = 0; i < count; ++i) {
            placements.push_back({kSoldier, slotTile(origin, Direction::N, i, unitsPerRow), 100});
        }
        const EntityId<Group> id =
            world.insertGroup(0, Direction::N, static_cast<std::uint8_t>(unitsPerRow), placements);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    // As in flow_phase_test.cpp: a river through the arrival zone cuts the targets east of it off from
    // the members, who all start west of it, so the order can only end by the stall rule.
    World riverWorld() {
        Terrain terrain(48, 48);
        for (std::int32_t y = 0; y < 40; ++y) {
            terrain.setVertexKind(32, y, kr::sim::TerrainKind::Abyss);
        }
        return makeWorld(std::move(terrain));
    }

    EntityId<Group> orderAcrossRiver(World& world) {
        const EntityId<Group> id = insertBlock(world, {24, 22}, 8, 8);
        REQUIRE(world.orderGroupWalk(id, {30, 20}, Direction::N, OrderSource::Player));
        return id;
    }

}

TEST_CASE("Flow done: the order ends with every member on its target, facing the order direction",
          "[sim][group][flow]") {
    constexpr std::int32_t kPerRow = 3;
    constexpr TilePos kTarget{16, 14};
    World world = makeWorld();
    const EntityId<Group> id = insertBlock(world, {16, 20}, 9, kPerRow);
    REQUIRE(world.orderGroupWalk(id, kTarget, Direction::E, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    REQUIRE_FALSE(group.flowRoute.empty());
    for (int tick = 0; tick < 300 && group.order != GroupOrder::None; ++tick) {
        world.tick();
    }
    REQUIRE(group.order == GroupOrder::None);
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        INFO("slot " << i);
        const Unit& unit = *world.units().get(group.members[i]);
        CHECK(unit.tile == slotTile(kTarget, Direction::E, i, kPerRow));
        CHECK_FALSE(unit.isStepping());
        CHECK(unit.direction == Direction::E);
        CHECK(std::holds_alternative<kr::sim::NoTask>(unit.task));
    }
    CHECK(group.flowRoute.empty());
    CHECK(group.flowBestPotential == 0);
    CHECK(group.flowBestTick == 0);
}

TEST_CASE("Flow done: a march longer than stallTicks does not end by the stall rule", "[sim][group][flow]") {
    constexpr std::int32_t kPerRow = 3;
    constexpr TilePos kTarget{16, 8};
    World world = makeWorld(Terrain(48, 48));
    const EntityId<Group> id = insertBlock(world, {16, 40}, 9, kPerRow);
    REQUIRE(world.orderGroupWalk(id, kTarget, Direction::N, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    const std::uint32_t stallTicks = world.groupRules().flow.stallTicks;
    for (int tick = 0; tick < 1500 && group.order != GroupOrder::None; ++tick) {
        world.tick();
    }
    REQUIRE(group.order == GroupOrder::None);
    // Every improvement pushes the stall back, so the order ran past stallTicks and ended on arrival.
    CHECK(world.tickCount() > stallTicks);
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        INFO("slot " << i);
        CHECK(world.units().get(group.members[i])->tile == slotTile(kTarget, Direction::N, i, kPerRow));
    }
}

TEST_CASE("Flow done: a member on its target turns for turnStay ticks before the order ends",
          "[sim][group][flow]") {
    constexpr std::int32_t kPerRow = 3;
    constexpr TilePos kTarget{16, 14};
    World world = makeWorld();
    const EntityId<Group> id = insertBlock(world, {16, 20}, 9, kPerRow);
    REQUIRE(world.orderGroupWalk(id, kTarget, Direction::E, OrderSource::Player));
    const Group& group = *world.groups().get(id);
    const kr::sim::EffectiveGroupRules rules = world.groupRules();
    const Unit* arrived = nullptr;
    for (int tick = 0; tick < 300 && arrived == nullptr; ++tick) {
        world.tick();
        for (std::size_t i = 0; i < group.members.size() && arrived == nullptr; ++i) {
            const Unit& unit = *world.units().get(group.members[i]);
            if (!unit.isStepping() && unit.tile == slotTile(kTarget, Direction::E, i, kPerRow)) {
                arrived = &unit;
            }
        }
    }
    REQUIRE(arrived != nullptr);
    REQUIRE(group.order == GroupOrder::WalkTo);
    // The turn of the member itself, not the closing turn of the group: the order is still running.
    for (std::uint32_t tick = 0; tick < rules.group.orderDoneEvery; ++tick) {
        world.tick();
    }
    REQUIRE(group.order == GroupOrder::WalkTo);
    CHECK(arrived->direction == Direction::E);
    const auto* stay = std::get_if<kr::sim::StayAction>(&arrived->action);
    REQUIRE(stay != nullptr);
    CHECK(stay->ticksLeft > 0);
    for (std::uint32_t tick = 0; tick < rules.group.turnStay; ++tick) {
        world.tick();
    }
    CHECK(arrived->direction == Direction::E);
    stay = std::get_if<kr::sim::StayAction>(&arrived->action);
    REQUIRE(stay != nullptr);
    CHECK(stay->ticksLeft == 0);
}

TEST_CASE("Flow done: a target cut off by water ends the order after stallTicks without progress",
          "[sim][group][flow]") {
    World world = riverWorld();
    const EntityId<Group> id = orderAcrossRiver(world);
    const Group& group = *world.groups().get(id);
    const kr::sim::EffectiveGroupRules rules = world.groupRules();
    std::uint32_t bestTick = 0;
    std::uint64_t bestPotential = 0;
    while (group.order != GroupOrder::None && world.tickCount() < 3000) {
        world.tick();
        if (group.order != GroupOrder::None) {
            if (bestTick != 0) {
                REQUIRE(group.flowBestPotential <= bestPotential); // the best only improves
            }
            bestTick = group.flowBestTick;
            bestPotential = group.flowBestPotential;
        }
    }
    REQUIRE(group.order == GroupOrder::None);
    REQUIRE(bestTick != 0);
    const std::uint32_t ended = world.tickCount();
    CHECK(ended - bestTick >= rules.flow.stallTicks);
    CHECK(ended - bestTick < rules.flow.stallTicks + rules.group.orderDoneEvery);
    CHECK(group.flowRoute.empty());
    CHECK(group.flowBestPotential == 0);
    CHECK(group.flowBestTick == 0);

    // The members stay where they stand: one still stepping only finishes its step.
    std::vector<TilePos> stands;
    for (const EntityId<Unit> member : group.members) {
        CHECK(std::holds_alternative<kr::sim::NoTask>(world.units().get(member)->task));
        stands.push_back(world.units().get(member)->next);
    }
    for (int tick = 0; tick < 50; ++tick) {
        world.tick();
    }
    for (std::size_t i = 0; i < group.members.size(); ++i) {
        INFO("slot " << i);
        CHECK(world.units().get(group.members[i])->tile == stands[i]);
    }
}

TEST_CASE("Flow done: a save in the middle of the measurement replays to the same hashes",
          "[sim][group][flow][save]") {
    World world = riverWorld();
    const EntityId<Group> id = orderAcrossRiver(world);
    const Group& group = *world.groups().get(id);
    // Past the last improvement, so the loaded best potential and tick decide when the order ends.
    while (group.order == GroupOrder::WalkTo &&
           (group.flowBestTick == 0 || world.tickCount() - group.flowBestTick < 100)) {
        world.tick();
    }
    REQUIRE(group.order == GroupOrder::WalkTo);

    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == kr::core::ReadError::None);
    REQUIRE(stateHash(loaded) == stateHash(world));
    for (int tick = 0; tick < 400; ++tick) {
        world.tick();
        loaded.tick();
        INFO("tick " << world.tickCount());
        REQUIRE(stateHash(loaded) == stateHash(world));
    }
    CHECK(group.order == GroupOrder::None);
    CHECK(loaded.groups().get(id)->order == GroupOrder::None);
}
