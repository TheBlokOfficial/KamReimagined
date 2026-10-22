#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::InteractionStatus;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::WalkAction;
using kr::sim::World;

namespace {

    constexpr UnitType kSerf{0};       // Speed 24: 10 ticks a straight step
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

    // The shipped thresholds (unit-walk.md §Q2: exchange 0, waiting 40).
    World makeWorld() {
        const auto movement =
            kr::data::readMovementRules(std::string(KR_UNITS_ASSETS_DIR) + "/movement.json");
        REQUIRE(movement.ok());
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.key = "serf";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.interaction = movement.rules.interaction;
        return World(Terrain(10, 10), kSeed, {}, std::move(definitions), passabilityRules());
    }

    EntityId<Unit> place(World& world, TilePos tile, std::uint8_t owner = 0) {
        const EntityId<Unit> id = world.insertUnit(kSerf, owner, tile, Direction::S, 100);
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

    void tick(World& world, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            world.tick();
        }
    }

}

// T8 (movement review §12): walkers meeting head-on agree in tick t and swap in t+1; the wait count is reset.
TEST_CASE("Walkers meeting head-on exchange in the tick after agreeing", "[sim][unit][interaction]") {
    World world = makeWorld();
    const EntityId<Unit> west = place(world, {2, 2});
    const EntityId<Unit> east = place(world, {3, 2});
    const std::vector<Direction> toEast{Direction::E};
    const std::vector<Direction> toWest{Direction::W};
    REQUIRE(world.walkUnit(west, toEast));
    tick(world, 5); // blocked by an idle unit: no exchange, every tick counts
    REQUIRE(walkOf(world, west).interactionCount == 5);

    REQUIRE(world.walkUnit(east, toWest));
    tick(world, 1);
    for (const EntityId<Unit> id : {west, east}) {
        CHECK((walkOf(world, id).flags & WalkAction::kDoExchange) != 0);
        CHECK_FALSE(unitOf(world, id).isStepping());
    }
    CHECK(walkOf(world, west).interactionCount == 5); // agreeing does not count

    tick(world, 1);
    for (const auto [id, next] : {std::pair{west, TilePos{3, 2}}, std::pair{east, TilePos{2, 2}}}) {
        const Unit& unit = unitOf(world, id);
        CHECK(unit.next == next);
        CHECK(unit.step == 1);
        CHECK(unit.exchanging);
        CHECK(walkOf(world, id).interactionCount == 0);
        CHECK(walkOf(world, id).flags == 0);
        CHECK(world.unitAt(next) == id);
    }

    tick(world, 10); // the arrival is processed in the update after the 10th step tick
    CHECK(unitOf(world, west).tile == TilePos{3, 2});
    CHECK(unitOf(world, east).tile == TilePos{2, 2});
    CHECK_FALSE(unitOf(world, west).exchanging);
    CHECK_FALSE(unitOf(world, east).exchanging);
}

// Movement review I2: a person behind an animal waits without escalating until the animal moves on.
TEST_CASE("A walker behind an animal waits without counting", "[sim][unit][interaction]") {
    World world = makeWorld();
    const EntityId<Unit> walker = place(world, {2, 2});
    place(world, {3, 2}, kr::sim::kNatureOwner);
    const std::vector<Direction> toEast{Direction::E};
    REQUIRE(world.walkUnit(walker, toEast));
    tick(world, 60);
    CHECK(unitOf(world, walker).tile == TilePos{2, 2});
    CHECK_FALSE(unitOf(world, walker).isStepping());
    CHECK(walkOf(world, walker).interactionCount == 0);
    CHECK(walkOf(world, walker).status == InteractionStatus::None);
}

// T8: a walker blocked by a unit no row resolves reports Waiting at count 40.
TEST_CASE("A blocked walker reports Waiting at wait count 40", "[sim][unit][interaction]") {
    World world = makeWorld();
    const EntityId<Unit> walker = place(world, {2, 2});
    place(world, {3, 2});
    const std::vector<Direction> toEast{Direction::E};
    REQUIRE(world.walkUnit(walker, toEast));
    tick(world, 40);
    CHECK(walkOf(world, walker).interactionCount == 40);
    CHECK(walkOf(world, walker).status == InteractionStatus::None);
    tick(world, 1);
    CHECK(walkOf(world, walker).interactionCount == 41);
    CHECK(walkOf(world, walker).status == InteractionStatus::Waiting);
}
