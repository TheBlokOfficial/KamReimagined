#include "archive_helpers.hpp"

#include <kr/core/random.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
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
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    constexpr UnitType kSerf{0};                 // Speed 24: 10 ticks a straight step
    constexpr std::uint64_t kSeed = 1;           // a fixed match seed
    constexpr std::uint8_t kDiagonalObject = 20; // blocks diagonal steps across its tile's top-left vertex

    const kr::sim::PassabilityRules& passabilityRules() {
        static const kr::sim::PassabilityRules rules = [] {
            const auto kinds =
                kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
            REQUIRE(kinds.ok());
            std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
            objects[kDiagonalObject].diagonalBlocked = true;
            return kr::sim::PassabilityRules(kinds.table, objects);
        }();
        return rules;
    }

    const kr::data::MovementRules& shippedMovement() {
        static const kr::data::MovementRules rules = [] {
            const auto movement =
                kr::data::readMovementRules(std::string(KR_UNITS_ASSETS_DIR) + "/movement.json");
            REQUIRE(movement.ok());
            return movement.rules;
        }();
        return rules;
    }

    // The shipped thresholds (unit-walk.md §Q2: exchange 0, push 1, pushed 10, waiting 40).
    kr::data::InteractionRules shippedRules() {
        return shippedMovement().interaction;
    }

    World makeWorld(const kr::data::InteractionRules& rules, Terrain terrain = Terrain(10, 10)) {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.key = "serf";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.stats.resize(1);
        definitions.stepTicks = {{10, 14, 7, 9}};
        definitions.interaction = rules;
        definitions.outOfTheWay = shippedMovement().outOfTheWay;
        definitions.jam = shippedMovement().jam;
        definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        definitions.walk.closestTileDepth = 256;
        definitions.group.orderDoneEvery = 7;
        return World(std::move(terrain), kSeed, {}, std::move(definitions), passabilityRules());
    }

    World makeWorld() {
        return makeWorld(shippedRules());
    }

    // High push, dodge and side-step thresholds: an idle blocker stays where it stands and the walker stays
    // on its route, so only the rows that wait and count decide.
    World makeWorldWithoutSolutions() {
        kr::data::InteractionRules rules = shippedRules();
        rules.push = 1000;
        rules.dodge.after = 1000;
        rules.sideStep.after = 1000;
        return makeWorld(rules);
    }

    // Only the push is off: rows 5 and 7 decide.
    World makeWorldWithSideSteps() {
        kr::data::InteractionRules rules = shippedRules();
        rules.push = 1000;
        return makeWorld(rules);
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

    // A busy unit (Unit::isBusy): no task starts a locked stay yet, so it is patched into a save.
    void makeBusy(World& world, EntityId<Unit> id) {
        auto bytes = saveState(world);
        Unit unit = unitOf(world, id);
        const auto record = saveState(unit);
        unit.action = kr::sim::StayAction{.locked = true};
        const auto busy = saveState(unit);
        REQUIRE(busy.size() == record.size());
        const auto found = std::ranges::search(bytes, record);
        REQUIRE(found.begin() != bytes.end());
        std::ranges::copy(busy, found.begin());
        REQUIRE(loadState(bytes, world) == kr::core::ReadError::None);
        REQUIRE(unitOf(world, id).isBusy());
    }

    bool agreedToExchange(const World& world, EntityId<Unit> id) {
        return (walkOf(world, id).flags & WalkAction::kDoExchange) != 0;
    }

    // Where the unit ends once it walks what is left of its route.
    TilePos routeEnd(const World& world, EntityId<Unit> id) {
        const WalkAction& walk = walkOf(world, id);
        TilePos end = unitOf(world, id).next;
        for (std::size_t i = walk.routeIndex; i < walk.route.size(); ++i) {
            end = kr::sim::neighbour(end, static_cast<Direction>(walk.route[i]));
        }
        return end;
    }

    // `blocked` wants (3,0) through (3,1), where an idle unit stands, so it waits long. Its wait count is 20
    // when `walker` is sent east through the tile `blocked` holds.
    struct ForcedScenario {
        World world;
        EntityId<Unit> walker;
        EntityId<Unit> blocked;
    };

    World makeWorldWithoutAvoid() {
        kr::data::InteractionRules rules = shippedRules();
        rules.push = 1000;
        rules.dodge.after = 1000;
        rules.avoid.after = 1000; // row 6 would go round a stalled blocker instead of the exchange
        rules.sideStep.after = 1000;
        return makeWorld(rules);
    }

    ForcedScenario forcedScenario() {
        World world = makeWorldWithoutAvoid();
        const EntityId<Unit> blocked = place(world, {3, 2});
        place(world, {3, 1});
        const EntityId<Unit> walker = place(world, {2, 2});
        const std::vector<Direction> north{Direction::N, Direction::N};
        REQUIRE(world.walkUnit(blocked, north));
        tick(world, 20);
        const std::vector<Direction> east{Direction::E, Direction::E};
        REQUIRE(world.walkUnit(walker, east));
        return {std::move(world), walker, blocked};
    }

}

// T8 (movement review §12): walkers meeting head-on agree in tick t and swap in t+1; the wait count is
// reset.
TEST_CASE("Walkers meeting head-on exchange in the tick after agreeing", "[sim][unit][interaction]") {
    World world = makeWorldWithoutSolutions();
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
    for (const auto& [id, next] : {std::pair{west, TilePos{3, 2}}, std::pair{east, TilePos{2, 2}}}) {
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
    World world = makeWorldWithoutSolutions();
    const EntityId<Unit> walker = place(world, {2, 2});
    place(world, {3, 2});
    const std::vector<Direction> toEast{Direction::E};
    REQUIRE(world.walkUnit(walker, toEast));
    tick(world, 40);
    CHECK(walkOf(world, walker).interactionCount == 40);
    CHECK(walkOf(world, walker).status == InteractionStatus::Trying);
    tick(world, 1);
    CHECK(walkOf(world, walker).interactionCount == 41);
    CHECK(walkOf(world, walker).status == InteractionStatus::Waiting);
}

// Movement review I2 row 0a (unit-walk.md §Q2): the opposite diagonal waits for the vertex without counting.
TEST_CASE("A walker waits for an occupied vertex without counting", "[sim][unit][interaction]") {
    World world = makeWorld();
    const EntityId<Unit> first = place(world, {2, 2});
    const EntityId<Unit> second = place(world, {3, 2});
    const std::vector<Direction> southEast{Direction::SE};
    const std::vector<Direction> southWest{Direction::SW};
    REQUIRE(world.walkUnit(first, southEast));
    REQUIRE(world.walkUnit(second, southWest));
    tick(world, 12); // the diagonal step takes 14 ticks
    CHECK(unitOf(world, first).isStepping());
    CHECK_FALSE(unitOf(world, second).isStepping());
    CHECK(walkOf(world, second).interactionCount == 0);

    for (int i = 0; i < 20 && !unitOf(world, second).isStepping(); ++i) {
        world.tick();
    }
    CHECK(unitOf(world, second).isStepping()); // it crosses once the first has arrived
    CHECK(walkOf(world, second).interactionCount == 0);
}

// Movement review I2 row 0b: a tile reserved by a unit that has not arrived yet is waited for, uncounted.
TEST_CASE("A walker waits for a reserved tile without counting", "[sim][unit][interaction]") {
    World world = makeWorldWithoutSolutions(); // the arrived unit stays as an ordinary blocker
    const EntityId<Unit> arriving = place(world, {4, 2});
    const EntityId<Unit> walker = place(world, {2, 2});
    const std::vector<Direction> west{Direction::W};
    const std::vector<Direction> east{Direction::E, Direction::E};
    REQUIRE(world.walkUnit(arriving, west));
    REQUIRE(world.walkUnit(walker, east));
    tick(world, 4); // the unit is on the tile for others from half its step (T3)
    CHECK(unitOf(world, arriving).next == TilePos{3, 2});
    CHECK_FALSE(unitOf(world, walker).isStepping());
    CHECK(walkOf(world, walker).interactionCount == 0);

    tick(world, 24); // the unit stands on the tile: an ordinary blocker
    CHECK(unitOf(world, arriving).tile == TilePos{3, 2});
    CHECK(walkOf(world, walker).interactionCount > 0);
}

// Movement review I2 row 0b, KaM Remake's 3x3 search by rounded position: the tile is reserved by a unit that
// has not arrived, but the unit still stepping off it (before half its step) is the opponent, and counts.
TEST_CASE("A walker behind a unit stepping off the tile counts from the first tick",
          "[sim][unit][interaction]") {
    World world = makeWorld();
    const EntityId<Unit> leaving = place(world, {3, 2});
    const EntityId<Unit> arriving = place(world, {4, 2});
    const EntityId<Unit> walker = place(world, {2, 2});
    const std::vector<Direction> north{Direction::N};
    const std::vector<Direction> west{Direction::W};
    const std::vector<Direction> east{Direction::E, Direction::E};
    REQUIRE(world.walkUnit(leaving, north));
    REQUIRE(world.walkUnit(arriving, west));
    REQUIRE(world.walkUnit(walker, east));
    tick(world, 1);
    REQUIRE(unitOf(world, arriving).next == TilePos{3, 2});
    REQUIRE(unitOf(world, leaving).tile == TilePos{3, 2});
    CHECK(walkOf(world, walker).interactionCount == 1);
    tick(world, 3);
    CHECK(walkOf(world, walker).interactionCount == 4);
}

// KaM Remake CanBeInterrupted: a walk that agreed to an exchange keeps it. A group order given then waits
// for the swap, and redirects the member on the node of the step it has started (ChangeWalkTo).
TEST_CASE("A group order waits for an agreed exchange", "[sim][unit][interaction][group]") {
    World world = makeWorldWithoutSolutions();
    const std::array<World::MemberPlacement, 1> members{{{.type = kSerf, .tile = {3, 2}, .condition = 100}}};
    const EntityId<kr::sim::Group> group = world.insertGroup(0, Direction::S, 1, members);
    REQUIRE_FALSE(group.empty());
    const EntityId<Unit> member = world.groups().get(group)->members[0];
    const EntityId<Unit> west = place(world, {2, 2});
    const std::vector<Direction> toEast{Direction::E};
    const std::vector<Direction> toWest{Direction::W};
    REQUIRE(world.walkUnit(west, toEast));
    tick(world, 5);
    REQUIRE(world.walkUnit(member, toWest));
    tick(world, 1);
    REQUIRE(agreedToExchange(world, member));
    REQUIRE(agreedToExchange(world, west));

    REQUIRE(world.orderGroupWalk(group, {2, 6}, std::nullopt, kr::sim::OrderSource::Player));
    tick(world, 1);
    for (const EntityId<Unit> id : {member, west}) {
        CHECK(unitOf(world, id).exchanging);
        CHECK(unitOf(world, id).step == 1);
    }
    CHECK(unitOf(world, member).next == TilePos{2, 2});
    const auto* order = std::get_if<kr::sim::MemberOrderTask>(&unitOf(world, member).task);
    REQUIRE(order != nullptr);
    CHECK(order->pending == kr::sim::PendingOrder::Walk);

    tick(world, 1);
    order = std::get_if<kr::sim::MemberOrderTask>(&unitOf(world, member).task);
    REQUIRE(order != nullptr);
    CHECK(order->pending == kr::sim::PendingOrder::None);
    CHECK(walkOf(world, member).newTarget == TilePos{2, 6});
    tick(world, 100);
    CHECK(unitOf(world, member).tile == TilePos{2, 6});
    CHECK(unitOf(world, west).tile == TilePos{3, 2});
}

// Movement review I4: the count that decides is the larger of the walker's and the opposite walker's.
TEST_CASE("Interactions use the larger count of both walkers", "[sim][unit][interaction]") {
    kr::data::InteractionRules rules = shippedRules();
    rules.exchange = 3;
    rules.push = 1000;
    World world = makeWorld(rules);
    const EntityId<Unit> east = place(world, {3, 2}); // updates before the other
    const EntityId<Unit> west = place(world, {2, 2});
    const std::vector<Direction> toEast{Direction::E};
    const std::vector<Direction> toWest{Direction::W};
    REQUIRE(world.walkUnit(west, toEast));
    tick(world, 5); // an idle blocker is no exchange: the count is 5
    REQUIRE(walkOf(world, west).interactionCount == 5);

    REQUIRE(world.walkUnit(east, toWest));
    tick(world, 1);
    // Its own count is 0 < 3, but the waiting walker's 5 makes the exchange: nothing is counted.
    CHECK(agreedToExchange(world, east));
    CHECK(agreedToExchange(world, west));
    CHECK(walkOf(world, east).interactionCount == 0);
}

// Movement review §5.1 row 3 and T8: a blocker that is not walking to my tile is exchanged with only once it
// reports Waiting; its route then still leads to its goal.
TEST_CASE("A walker forces an exchange with a Waiting blocker", "[sim][unit][interaction]") {
    ForcedScenario scenario = forcedScenario();
    World& world = scenario.world;
    bool agreed = false;
    for (int i = 0; i < 80 && !agreed; ++i) {
        world.tick();
        agreed = agreedToExchange(world, scenario.walker);
        if (!agreed) {
            CHECK(walkOf(world, scenario.blocked).status != InteractionStatus::Waiting);
            CHECK_FALSE(unitOf(world, scenario.walker).isStepping());
        }
    }
    REQUIRE(agreed);
    CHECK(walkOf(world, scenario.blocked).status == InteractionStatus::Waiting);
    CHECK(agreedToExchange(world, scenario.blocked));
    CHECK_FALSE(unitOf(world, scenario.walker).isStepping());

    tick(world, 1);
    CHECK(unitOf(world, scenario.walker).next == TilePos{3, 2});
    CHECK(unitOf(world, scenario.blocked).next == TilePos{2, 2});
    CHECK(unitOf(world, scenario.walker).exchanging);
    CHECK(unitOf(world, scenario.blocked).exchanging);
    CHECK(walkOf(world, scenario.walker).status == InteractionStatus::None);
    CHECK(walkOf(world, scenario.blocked).status == InteractionStatus::None);

    tick(world, 10);
    CHECK(unitOf(world, scenario.walker).tile == TilePos{3, 2});
    CHECK(unitOf(world, scenario.blocked).tile == TilePos{2, 2});
    CHECK(routeEnd(world, scenario.walker) == TilePos{4, 2});
    CHECK(routeEnd(world, scenario.blocked) == TilePos{3, 0});
}

// Movement review §5.1: nothing exchanges with a unit that has no walk; without the push it stays put.
TEST_CASE("An idle blocker is never exchanged with", "[sim][unit][interaction]") {
    World world = makeWorldWithoutSolutions();
    const EntityId<Unit> walker = place(world, {2, 2});
    const EntityId<Unit> idle = place(world, {3, 2});
    const std::vector<Direction> toEast{Direction::E, Direction::E};
    REQUIRE(world.walkUnit(walker, toEast));
    for (int i = 0; i < 60; ++i) {
        world.tick();
        CHECK_FALSE(agreedToExchange(world, walker));
        CHECK_FALSE(unitOf(world, walker).exchanging);
        CHECK_FALSE(unitOf(world, idle).exchanging);
    }
}

// Movement review §5.1: the count ends with the step the walker finally takes; the status stays, as in KaM
// Remake, until an exchange or a new walk resets it.
TEST_CASE("A step taken resets the wait count but keeps the status", "[sim][unit][interaction]") {
    World world = makeWorldWithoutSolutions();
    const EntityId<Unit> blocker = place(world, {3, 2});
    const EntityId<Unit> walker = place(world, {2, 2});
    const std::vector<Direction> toEast{Direction::E, Direction::E};
    const std::vector<Direction> north{Direction::N};
    REQUIRE(world.walkUnit(walker, toEast));
    tick(world, 45);
    REQUIRE(walkOf(world, walker).status == InteractionStatus::Waiting);

    REQUIRE(world.walkUnit(blocker, north));
    for (int i = 0; i < 5 && !unitOf(world, walker).isStepping(); ++i) {
        world.tick();
    }
    REQUIRE(unitOf(world, walker).isStepping());
    CHECK(unitOf(world, walker).next == TilePos{3, 2});
    CHECK(walkOf(world, walker).interactionCount == 0);
    CHECK(walkOf(world, walker).status == InteractionStatus::Waiting);
}

// Movement review §5.1: a Waiting walker that waits on without counting (rows 0a-0c) stays Waiting, so
// others may still force an exchange with it.
TEST_CASE("A Waiting walker stays Waiting while it waits without counting", "[sim][unit][interaction]") {
    World world = makeWorldWithoutSolutions();
    const EntityId<Unit> blocker = place(world, {3, 2});
    const EntityId<Unit> walker = place(world, {2, 2});
    const std::vector<Direction> toEast{Direction::E, Direction::E};
    const std::vector<Direction> north{Direction::N};
    REQUIRE(world.walkUnit(walker, toEast));
    tick(world, 45);
    REQUIRE(walkOf(world, walker).status == InteractionStatus::Waiting);

    // The blocker leaves; an animal takes the tile it frees, which the walker waits for uncounted.
    REQUIRE(world.walkUnit(blocker, north));
    place(world, {4, 2}, kr::sim::kNatureOwner);
    tick(world, 30);
    CHECK(unitOf(world, walker).tile == TilePos{3, 2}); // past the first step
    CHECK(walkOf(world, walker).interactionCount == 0);
    CHECK(walkOf(world, walker).status == InteractionStatus::Waiting);
}

// The interaction state is saved and hashed: a world loaded in the middle of an escalation, and in the tick
// two walkers agreed to exchange, continues with the same hash every tick.
TEST_CASE("Interaction state survives a save and load mid-escalation", "[sim][unit][interaction][archive]") {
    ForcedScenario scenario = forcedScenario();
    World& world = scenario.world;
    const auto checkpoint = [&world] {
        const auto bytes = saveState(world);
        World loaded = makeWorldWithoutAvoid();
        REQUIRE(loadState(bytes, loaded) == kr::core::ReadError::None);
        CHECK(saveState(loaded) == bytes);
        REQUIRE(hashOfState(loaded) == hashOfState(world));
        for (int i = 0; i < 8; ++i) {
            loaded.tick();
            world.tick();
            REQUIRE(hashOfState(loaded) == hashOfState(world));
        }
    };
    tick(world, 10);
    checkpoint();
    bool agreed = false;
    for (int i = 0; i < 80 && !agreed; ++i) {
        world.tick();
        agreed = agreedToExchange(world, scenario.walker);
    }
    REQUIRE(agreed);
    checkpoint();
}

// T8 and T10 (movement review §12): an idle blocker is pushed at wait count 1; it walks aside to a free
// tile, the pusher waits as Pushing, and JamMeter gains 1 on the tile left and the tile taken.
TEST_CASE("A walker pushes an idle blocker at wait count 1", "[sim][unit][interaction]") {
    World world = makeWorld();
    const EntityId<Unit> walker = place(world, {2, 2});
    const EntityId<Unit> idle = place(world, {3, 2});
    const std::vector<Direction> toEast{Direction::E, Direction::E};
    REQUIRE(world.walkUnit(walker, toEast));
    tick(world, 1);
    CHECK(walkOf(world, walker).interactionCount == 1);
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, idle).action));

    tick(world, 1);
    CHECK(walkOf(world, walker).status == InteractionStatus::Pushing);
    CHECK(walkOf(world, walker).interactionCount == 1);
    const WalkAction& pushed = walkOf(world, idle);
    CHECK(pushed.status == InteractionStatus::Pushed);
    const TilePos aside = pushed.target;
    CHECK(kr::sim::areNeighbours(aside, TilePos{3, 2}));
    CHECK(aside != TilePos{2, 2});            // a free tile beats the pusher's
    CHECK(unitOf(world, idle).next == aside); // a higher slot steps aside in the same tick
    CHECK(world.jamAt({3, 2}) == 1);
    CHECK(world.jamAt(aside) == 1);

    tick(world, 1);
    CHECK(unitOf(world, walker).next == TilePos{3, 2});
}

// T8: a pushed unit blocked on its way aside counts, and at wait count 10 picks another tile.
TEST_CASE("A pushed unit picks another tile at wait count 10", "[sim][unit][interaction]") {
    // Along the top edge: the pusher at (0,0), the idle unit at (1,0), the one free tile (2,0) next to it
    // and animals, which stand locked without animal rules, below. A walker takes (2,0) as the push is
    // made and stays there, waiting for an animal without counting.
    World world = makeWorld();
    const EntityId<Unit> pusher = place(world, {0, 0});
    const EntityId<Unit> taker = place(world, {3, 0});
    const EntityId<Unit> idle = place(world, {1, 0});
    for (const TilePos animal : {TilePos{0, 1}, TilePos{1, 1}, TilePos{2, 1}}) {
        place(world, animal, kr::sim::kNatureOwner);
    }
    const std::vector<Direction> toEast{Direction::E};
    const std::vector<Direction> westThenSouth{Direction::W, Direction::S};
    REQUIRE(world.walkUnit(pusher, toEast));
    tick(world, 1);
    REQUIRE(world.walkUnit(taker, westThenSouth));
    tick(world, 1);
    REQUIRE(walkOf(world, idle).target == TilePos{2, 0});
    REQUIRE(unitOf(world, taker).next == TilePos{2, 0});

    for (int i = 0; i < 30 && walkOf(world, idle).interactionCount < 10; ++i) {
        world.tick();
    }
    REQUIRE(walkOf(world, idle).interactionCount == 10);
    CHECK(walkOf(world, idle).status == InteractionStatus::Pushed);
    CHECK(world.jamAt({1, 0}) == 1);

    tick(world, 1);
    CHECK(walkOf(world, idle).interactionCount == 0);
    CHECK(walkOf(world, idle).status == InteractionStatus::Pushed);
    CHECK(world.jamAt({1, 0}) == 2); // a new pushed walk
    CHECK(walkOf(world, pusher).status == InteractionStatus::Pushing);
}

// T9 (movement review §12): a free tile always beats one held by a unit, even an idle one that could be
// pushed in turn.
TEST_CASE("getOutOfTheWay prefers a free tile to a held one", "[sim][unit][interaction]") {
    World world = makeWorld();
    const EntityId<Unit> pushed = place(world, {5, 5});
    for (std::int32_t code = 0; code < kr::sim::kDirectionCount; ++code) {
        const auto direction = static_cast<Direction>(code);
        if (direction != Direction::SE) { // the last candidate, so no tie favours it
            place(world, kr::sim::neighbour({5, 5}, direction));
        }
    }
    for (std::uint32_t nonce = 0; nonce < 1000; ++nonce) {
        kr::core::RandomStream random(
            kr::core::RngKey{.seed = kSeed,
                             .domain = static_cast<std::uint16_t>(kr::sim::RngDomain::UnitMove),
                             .salt = 0,
                             .subject = pushed.slot,
                             .nonce = nonce});
        const World::OutOfTheWay aside =
            world.getOutOfTheWay(unitOf(world, pushed), TilePos{4, 5}, false, random);
        REQUIRE(aside.tile == TilePos{6, 6});
        CHECK_FALSE(aside.badExchange);
    }
}

// Same scenario twice: the same hash in every tick, through the wait, the forced exchange and the walk on.
TEST_CASE("Interactions are deterministic", "[sim][unit][interaction]") {
    ForcedScenario first = forcedScenario();
    ForcedScenario second = forcedScenario();
    for (int i = 0; i < 100; ++i) {
        first.world.tick();
        second.world.tick();
        REQUIRE(hashOfState(first.world) == hashOfState(second.world));
    }
    CHECK(unitOf(first.world, first.walker).tile == TilePos{4, 2});
}

// Movement review §5.1 row 5 (unit-walk.md §Q2, L3: dodge at 5): a walker beside the step, 45 degrees off,
// that wants the walker's tile swaps with it; the walker's next node is replaced, since the side tile is next
// to the node after it.
TEST_CASE("A blocked walker dodges with a walker beside its step at count 5", "[sim][unit][interaction]") {
    World world = makeWorldWithSideSteps();
    const EntityId<Unit> walker = place(world, {2, 2});
    place(world, {3, 2});
    const EntityId<Unit> beside = place(world, {3, 1});
    const std::vector<Direction> east{Direction::E, Direction::E};
    const std::vector<Direction> southWest{Direction::SW, Direction::W};
    REQUIRE(world.walkUnit(walker, east));
    REQUIRE(world.walkUnit(beside, southWest));
    tick(world, 5);
    REQUIRE(walkOf(world, walker).interactionCount == 5);
    CHECK_FALSE(agreedToExchange(world, walker));

    tick(world, 1);
    CHECK(agreedToExchange(world, walker));
    CHECK(agreedToExchange(world, beside));
    CHECK(walkOf(world, walker).route == std::vector<std::uint8_t>{static_cast<std::uint8_t>(Direction::NE),
                                                                   static_cast<std::uint8_t>(Direction::SE)});
    CHECK(unitOf(world, walker).direction == Direction::NE);

    tick(world, 1);
    CHECK(unitOf(world, walker).next == TilePos{3, 1});
    CHECK(unitOf(world, beside).next == TilePos{2, 2});
    CHECK(unitOf(world, walker).exchanging);
}

// Movement review §5.1 row 7 (unit-walk.md §Q2, L3: side step at own count 10): the walker steps to a free
// tile beside the blocker that is next to the node after it, so the blocked node is replaced. The last side
// step is saved and hashed.
TEST_CASE("A blocked walker side-steps around an idle blocker at count 10",
          "[sim][unit][interaction][archive]") {
    World world = makeWorldWithSideSteps();
    const EntityId<Unit> walker = place(world, {2, 2});
    place(world, {3, 2});
    const std::vector<Direction> east{Direction::E, Direction::E, Direction::E};
    REQUIRE(world.walkUnit(walker, east));
    tick(world, 10);
    REQUIRE(walkOf(world, walker).interactionCount == 10);
    CHECK(walkOf(world, walker).lastSideStep == WalkAction::kNoSideStep);

    tick(world, 1);
    const WalkAction& walk = walkOf(world, walker);
    CHECK(walk.interactionCount == 10); // the side step does not count
    CHECK(walk.lastSideStep == 0);
    REQUIRE(walk.route.size() == 3);
    const auto first = static_cast<Direction>(walk.route[0]);
    CHECK((first == Direction::NE || first == Direction::SE));
    CHECK(unitOf(world, walker).direction == first);
    CHECK(routeEnd(world, walker) == TilePos{5, 2});

    const auto bytes = saveState(world);
    World loaded = makeWorldWithSideSteps();
    REQUIRE(loadState(bytes, loaded) == kr::core::ReadError::None);
    CHECK(walkOf(loaded, walker).lastSideStep == 0);
    REQUIRE(hashOfState(loaded) == hashOfState(world));
    for (int i = 0; i < 8; ++i) {
        loaded.tick();
        world.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(world));
    }
    tick(world, 40);
    CHECK(unitOf(world, walker).tile == TilePos{5, 2});
}

namespace {

    // An idle blocker (placed first, so it updates first) at (3,2) jams a walker sent east from (2,2).
    struct SideStepJam {
        World world = makeWorldWithSideSteps();
        EntityId<Unit> blocker = place(world, {3, 2});
        EntityId<Unit> walker = place(world, {2, 2});

        SideStepJam() {
            const std::vector<Direction> east{Direction::E, Direction::E, Direction::E};
            REQUIRE(world.walkUnit(walker, east));
        }
    };

}

// unit-walk.md Q2 row 7: side step at own count 10, 25, 40 (freq 15). Both tiles that could serve are held
// until count 11, so the step waits for the next firing count, 25, and does not fire in between.
TEST_CASE("A side step waits for the next firing count when no tile is free", "[sim][unit][interaction]") {
    World world = makeWorldWithSideSteps();
    place(world, {3, 2});
    const EntityId<Unit> above = place(world, {3, 1});
    place(world, {3, 3});
    const EntityId<Unit> walker = place(world, {2, 2});
    const std::vector<Direction> east{Direction::E, Direction::E, Direction::E};
    const std::vector<Direction> north{Direction::N};
    REQUIRE(world.walkUnit(walker, east));
    tick(world, 11);
    REQUIRE(walkOf(world, walker).interactionCount == 11);
    REQUIRE(walkOf(world, walker).lastSideStep == WalkAction::kNoSideStep);
    REQUIRE(world.walkUnit(above, north));
    for (int i = 0; i < 20 && walkOf(world, walker).lastSideStep == WalkAction::kNoSideStep; ++i) {
        world.tick();
    }
    CHECK(walkOf(world, walker).lastSideStep == 0);
    CHECK(walkOf(world, walker).interactionCount == 25);
}

// unit-walk.md Q2 row 5: dodge at highest count 5, then every 8 (13, 21). The neighbour only comes to want
// the walker's tile at count 8, so the swap waits for 13.
TEST_CASE("A dodge fires at the next firing count after a neighbour wants the tile",
          "[sim][unit][interaction]") {
    kr::data::InteractionRules rules = shippedRules();
    rules.push = 1000;
    rules.sideStep.after = 1000;
    World world = makeWorld(rules);
    const EntityId<Unit> walker = place(world, {2, 2});
    place(world, {3, 2});
    const EntityId<Unit> beside = place(world, {3, 1});
    const std::vector<Direction> east{Direction::E, Direction::E};
    const std::vector<Direction> southWest{Direction::SW, Direction::W};
    REQUIRE(world.walkUnit(walker, east));
    tick(world, 8);
    REQUIRE(world.walkUnit(beside, southWest));
    for (int i = 0; i < 20 && !agreedToExchange(world, walker); ++i) {
        world.tick();
    }
    REQUIRE(agreedToExchange(world, walker));
    CHECK(walkOf(world, walker).interactionCount == 13);
}

// unit-walk.md Q2 row 7: no side step while the blocker stands on the walk's goal.
TEST_CASE("A walker does not side-step around a blocker on its goal", "[sim][unit][interaction]") {
    World world = makeWorldWithSideSteps();
    place(world, {3, 2});
    const EntityId<Unit> walker = place(world, {2, 2});
    const std::vector<Direction> east{Direction::E};
    REQUIRE(world.walkUnit(walker, east));
    tick(world, 60);
    CHECK(walkOf(world, walker).lastSideStep == WalkAction::kNoSideStep);
    CHECK(unitOf(world, walker).next == TilePos{2, 2});
}

// unit-walk.md L3: no move in the tick of the route change; the walker steps aside, rejoins its row and still
// reaches the goal.
TEST_CASE("A side-stepping walker rejoins its route and reaches the goal", "[sim][unit][interaction]") {
    SideStepJam jam;
    tick(jam.world, 11);
    CHECK(walkOf(jam.world, jam.walker).lastSideStep == 0);
    CHECK(unitOf(jam.world, jam.walker).next == TilePos{2, 2});
    tick(jam.world, 1);
    const TilePos aside = unitOf(jam.world, jam.walker).next;
    CHECK((aside == TilePos{3, 1} || aside == TilePos{3, 3}));
    bool onRoute = false;
    for (int i = 0; i < 60; ++i) {
        jam.world.tick();
        onRoute = onRoute || unitOf(jam.world, jam.walker).tile == TilePos{4, 2};
    }
    CHECK(onRoute);
    CHECK(unitOf(jam.world, jam.walker).tile == TilePos{5, 2});
}

// unit-walk.md Q2 row 7: a side step onto the node after next skips a node, which KaM Remake keeps twice, so
// the index distance to the last side step stays 2 and the next one may take a tile that is not next to the
// node after next.
TEST_CASE("A side step that skips a node leaves the next one a random tile", "[sim][unit][interaction]") {
    World world = makeWorldWithSideSteps();
    place(world, {3, 2});
    place(world, {4, 1});
    place(world, {4, 0}); // the only tile next to the node after next, (5,0)
    const EntityId<Unit> walker = place(world, {2, 2});
    const std::vector<Direction> route{Direction::E, Direction::N, Direction::E, Direction::NE};
    REQUIRE(world.walkUnit(walker, route));
    tick(world, 11);
    REQUIRE(walkOf(world, walker).route.size() == 3); // NE replaced E and N
    CHECK(walkOf(world, walker).lastSideStep == -1);
    for (int i = 0; i < 60 && walkOf(world, walker).lastSideStep == -1; ++i) {
        world.tick();
    }
    CHECK(walkOf(world, walker).lastSideStep == 1);
    tick(world, 1);
    CHECK(unitOf(world, walker).next == TilePos{4, 2});
}

// unit-walk.md L2/L3: the tick after the route change the blocker is gone, so the jog is smoothed away and
// the walker takes the straight tile.
TEST_CASE("A side-step jog is undone when the blocker leaves", "[sim][unit][interaction]") {
    SideStepJam jam;
    tick(jam.world, 11);
    const std::vector<Direction> away{Direction::E, Direction::E, Direction::E};
    REQUIRE(jam.world.walkUnit(jam.blocker, away));
    tick(jam.world, 1);
    const std::uint8_t east = static_cast<std::uint8_t>(Direction::E);
    CHECK(walkOf(jam.world, jam.walker).route == std::vector<std::uint8_t>{east, east, east});
    CHECK(unitOf(jam.world, jam.walker).next == TilePos{3, 2});
}

// T16: a jam resolved by side step runs the same twice; a world loaded mid-walk (last side step set)
// continues with the same hash.
TEST_CASE("A side-step jam is deterministic and survives a save and load",
          "[sim][unit][interaction][archive]") {
    SideStepJam first;
    SideStepJam second;
    tick(first.world, 20);
    tick(second.world, 20);
    REQUIRE(hashOfState(first.world) == hashOfState(second.world));
    const auto bytes = saveState(first.world);
    World loaded = makeWorldWithSideSteps();
    REQUIRE(loadState(bytes, loaded) == kr::core::ReadError::None);
    CHECK(walkOf(loaded, first.walker).lastSideStep == walkOf(first.world, first.walker).lastSideStep);
    for (int i = 0; i < 50; ++i) {
        first.world.tick();
        second.world.tick();
        loaded.tick();
        REQUIRE(hashOfState(first.world) == hashOfState(second.world));
        REQUIRE(hashOfState(loaded) == hashOfState(first.world));
    }
}

// unit-walk.md L2: on a node, two diagonal steps around a free, passable tile become two straight steps; a
// held tile keeps the detour.
TEST_CASE("A diagonal detour around a free tile is smoothed into a straight line",
          "[sim][unit][interaction]") {
    World world = makeWorld();
    const EntityId<Unit> walker = place(world, {2, 2});
    const EntityId<Unit> held = place(world, {2, 6});
    place(world, {3, 6});
    const std::vector<Direction> detour{Direction::NE, Direction::SE};
    REQUIRE(world.walkUnit(walker, detour));
    REQUIRE(world.walkUnit(held, detour));
    tick(world, 1);
    CHECK(unitOf(world, walker).next == TilePos{3, 2});
    CHECK(walkOf(world, walker).route == std::vector<std::uint8_t>{static_cast<std::uint8_t>(Direction::E),
                                                                   static_cast<std::uint8_t>(Direction::E)});
    CHECK(unitOf(world, held).next == TilePos{3, 5});
}

// T8 (movement review §12, unit-walk.md Q2 row 6): a busy blocker is not pushed; at wait count 10 the walker
// plans a new route around its tile and takes it from the next tick, with the interaction state from
// scratch.
TEST_CASE("A walker routes around a busy blocker at wait count 10", "[sim][unit][interaction]") {
    World world = makeWorld();
    const EntityId<Unit> busy = place(world, {3, 5});
    makeBusy(world, busy);
    const EntityId<Unit> walker = place(world, {1, 5});
    const std::vector<Direction> east(5, Direction::E);
    REQUIRE(world.walkUnit(walker, east));

    tick(world, 20); // on (2, 5) from tick 11
    REQUIRE(unitOf(world, walker).tile == TilePos{2, 5});
    REQUIRE(walkOf(world, walker).routeIndex == 1);
    REQUIRE(walkOf(world, walker).interactionCount == 10);

    tick(world, 1);
    const WalkAction& walk = walkOf(world, walker);
    CHECK_FALSE(unitOf(world, walker).isStepping());
    CHECK(walk.routeIndex == 0);
    CHECK(walk.interactionCount == 0);
    CHECK(walk.status == InteractionStatus::None);
    CHECK(walk.lastSideStep == WalkAction::kNoSideStep);
    CHECK(routeEnd(world, walker) == TilePos{6, 5});
    TilePos tile = unitOf(world, walker).tile;
    for (const std::uint8_t code : walk.route) {
        tile = kr::sim::neighbour(tile, static_cast<Direction>(code));
        CHECK(tile != TilePos{3, 5});
    }

    tick(world, 1);
    CHECK(unitOf(world, walker).isStepping());
    tick(world, 80);
    CHECK(unitOf(world, walker).tile == TilePos{6, 5});
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, walker).action));
    CHECK(unitOf(world, busy).tile == TilePos{3, 5});
}

// unit-walk.md Q2 "Zakleszczenia": a next tile that became impassable is side-stepped at once, without the
// row 7 threshold; without a side step the walk plans a new route from its tile, taken from the next tick;
// without a route it ends.
TEST_CASE("A new obstacle on the route is side-stepped, routed around or ends the walk",
          "[sim][unit][interaction]") {
    // A raised vertex makes the four tiles around it impassable.
    const auto raise = [](World& world, std::initializer_list<TilePos> vertices) {
        for (const TilePos vertex : vertices) {
            world.enqueue(
                kr::sim::SetVertexHeight{.x = vertex.x, .y = vertex.y, .height = Terrain::kMaxHeight});
        }
    };
    const auto walkable = [](const World& world, TilePos tile) {
        return world.passability().passable(tile.x, tile.y, kr::sim::Passability::Walk);
    };
    World world = makeWorld();
    const EntityId<Unit> walker = place(world, {1, 5});

    SECTION("a free tile beside the obstacle: a side step in the tick the walker reaches it") {
        const std::vector<Direction> east(6, Direction::E);
        REQUIRE(world.walkUnit(walker, east));
        tick(world, 5);
        raise(world, {{4, 5}});
        tick(world, 6); // the walker reaches (2, 5) in tick 11
        REQUIRE_FALSE(walkable(world, {3, 5}));
        REQUIRE(walkable(world, {3, 6}));
        CHECK(unitOf(world, walker).next == TilePos{3, 6});
        CHECK(unitOf(world, walker).step == 1);

        tick(world, 80);
        CHECK(unitOf(world, walker).tile == TilePos{7, 5});
        CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, walker).action));
    }

    SECTION("no tile beside the obstacle: a new route, taken from the next tick") {
        const std::vector<Direction> east(6, Direction::E);
        REQUIRE(world.walkUnit(walker, east));
        tick(world, 5);
        raise(world, {{4, 4}, {4, 6}});
        tick(world, 6);
        REQUIRE_FALSE(walkable(world, {3, 4}));
        REQUIRE_FALSE(walkable(world, {3, 6}));
        const Unit& unit = unitOf(world, walker);
        CHECK(unit.tile == TilePos{2, 5});
        CHECK_FALSE(unit.isStepping());
        CHECK(walkOf(world, walker).routeIndex == 0);
        CHECK(routeEnd(world, walker) == TilePos{7, 5});

        tick(world, 1);
        CHECK(unitOf(world, walker).isStepping());
        CHECK(walkable(world, unitOf(world, walker).next));
        tick(world, 120);
        CHECK(unitOf(world, walker).tile == TilePos{7, 5});
        CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, walker).action));
    }

    SECTION("the obstacle on the walk's end: no route, the walk ends") {
        const std::vector<Direction> east(2, Direction::E);
        REQUIRE(world.walkUnit(walker, east));
        tick(world, 5);
        raise(world, {{4, 6}});
        tick(world, 6);
        CHECK(unitOf(world, walker).tile == TilePos{2, 5});
        CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, walker).action));
    }
}

// Movement review W9a: a route may hold a diagonal step that canStepDiagonal forbids (here given
// directly); the check before the step treats it as an obstacle and the walker goes by straight steps.
TEST_CASE("A diagonal step that canStepDiagonal forbids is never taken", "[sim][unit][interaction]") {
    Terrain terrain(10, 10);
    terrain.setTileObject(3, 6, kDiagonalObject); // blocks (2, 5) -> (3, 6)
    World world = makeWorld(shippedRules(), std::move(terrain));
    const EntityId<Unit> walker = place(world, {2, 5});
    const std::vector<Direction> southEast{Direction::SE};
    REQUIRE(world.walkUnit(walker, southEast));

    tick(world, 1);
    CHECK_FALSE(unitOf(world, walker).isStepping());
    CHECK(walkOf(world, walker).route.size() == 2);
    tick(world, 1);
    const TilePos next = unitOf(world, walker).next;
    CHECK((next == TilePos{3, 5} || next == TilePos{2, 6}));
    tick(world, 30);
    CHECK(unitOf(world, walker).tile == TilePos{3, 6});
    CHECK(std::holds_alternative<kr::sim::StayAction>(unitOf(world, walker).action));
}

namespace {

    template <class Done> bool tickUntil(World& world, int limit, Done done) {
        for (int i = 0; i < limit && !done(); ++i) {
            world.tick();
        }
        return done();
    }

    void raise(World& world, std::initializer_list<TilePos> vertices) {
        for (const TilePos vertex : vertices) {
            world.enqueue(
                kr::sim::SetVertexHeight{.x = vertex.x, .y = vertex.y, .height = Terrain::kMaxHeight});
        }
    }

    // Walls off tile rows 3, 4, 6 and 7 of the 10x10 map: row 5 is the only way east.
    void buildCorridor(World& world) {
        for (std::int32_t x = 0; x <= 10; ++x) {
            raise(world, {{x, 4}, {x, 7}});
        }
        tick(world, 1);
        REQUIRE(world.passability().passable(3, 5, kr::sim::Passability::Walk));
        REQUIRE_FALSE(world.passability().passable(3, 4, kr::sim::Passability::Walk));
        REQUIRE_FALSE(world.passability().passable(3, 6, kr::sim::Passability::Walk));
    }

    // Like makeBusy: an interaction status no input can reach in one place is patched into a save.
    void setStatus(World& world, EntityId<Unit> id, InteractionStatus status) {
        auto bytes = saveState(world);
        Unit unit = unitOf(world, id);
        const auto record = saveState(unit);
        std::get<WalkAction>(unit.action).status = status;
        const auto patched = saveState(unit);
        REQUIRE(patched.size() == record.size());
        const auto found = std::ranges::search(bytes, record);
        REQUIRE(found.begin() != bytes.end());
        std::ranges::copy(patched, found.begin());
        REQUIRE(loadState(bytes, world) == kr::core::ReadError::None);
    }

}

// unit-walk.md Q2 row 6 and "Cel zajety lub nieosiagalny": when the route around a busy unit still starts on
// its tile, or it holds the goal, the walker goes destBlocked, is Waiting at once and waits without limit.
TEST_CASE("A walker that avoiding cannot help is destBlocked and Waiting without limit",
          "[sim][unit][interaction]") {
    World world = makeWorld();
    TilePos busyTile{3, 5};
    TilePos goal{6, 5};
    SECTION("the first tile of every route is busy (corridor)") {
        buildCorridor(world);
    }
    SECTION("the busy unit holds the goal") {
        busyTile = goal = {4, 5};
    }
    makeBusy(world, place(world, busyTile));
    const EntityId<Unit> walker = place(world, {1, 5});
    REQUIRE(world.walkUnitTo(walker, {.target = goal, .distance100 = 0}));

    REQUIRE(
        tickUntil(world, 80, [&] { return (walkOf(world, walker).flags & WalkAction::kDestBlocked) != 0; }));
    const TilePos stuck = unitOf(world, walker).tile;
    CHECK(walkOf(world, walker).status == InteractionStatus::Waiting);
    tick(world, 400);
    CHECK((walkOf(world, walker).flags & WalkAction::kDestBlocked) != 0);
    CHECK(walkOf(world, walker).status == InteractionStatus::Waiting);
    CHECK(unitOf(world, walker).tile == stuck);
    CHECK(stuck == TilePos{busyTile.x - 1, 5});
}

// assets_src/units/movement.json interaction.avoid {after 10, every 50}: with push, dodge and side step off,
// a blocker that turns busy at wait count 20 is avoided at 60, one that turns busy at 70 at 110, and in
// between the walker only waits.
TEST_CASE("Avoid fires again at wait counts 60 and 110", "[sim][unit][interaction]") {
    const auto run = [](int busyFromCount, int firesAtCount) {
        World world = makeWorldWithoutSolutions();
        const EntityId<Unit> blocker = place(world, {3, 5});
        const EntityId<Unit> walker = place(world, {1, 5});
        REQUIRE(world.walkUnit(walker, std::vector<Direction>(5, Direction::E)));
        const auto countIs = [&](std::uint32_t count) {
            return tickUntil(world, 300, [&] { return walkOf(world, walker).interactionCount == count; });
        };
        REQUIRE(countIs(busyFromCount));
        makeBusy(world, blocker);
        REQUIRE(countIs(firesAtCount));
        CHECK(walkOf(world, walker).routeIndex == 1); // the old route until the firing count
        tick(world, 1);
        const WalkAction& walk = walkOf(world, walker);
        CHECK(walk.routeIndex == 0);
        CHECK(walk.interactionCount == 0);
        CHECK(walk.status == InteractionStatus::None);
        CHECK(routeEnd(world, walker) == TilePos{6, 5});
    };
    run(20, 60);
    run(70, 110);
}

// unit-walk.md Q2 "Nowa przeszkoda" and row 6: a re-route is a new walk, so the interaction state of the old
// one (Waiting, Pushed) is gone.
TEST_CASE("A re-route after a new obstacle drops the interaction status", "[sim][unit][interaction]") {
    World world = makeWorldWithoutSolutions();
    place(world, {3, 5});
    const EntityId<Unit> walker = place(world, {1, 5});
    REQUIRE(world.walkUnit(walker, std::vector<Direction>(5, Direction::E)));
    SECTION("Waiting") {
        tick(world, 60);
        REQUIRE(walkOf(world, walker).status == InteractionStatus::Waiting);
    }
    SECTION("Pushed") {
        tick(world, 14); // wait count 3, before the pushed walker would pick another tile at 10
        setStatus(world, walker, InteractionStatus::Pushed);
    }
    raise(world, {{4, 4}, {4, 6}}); // no tile beside the blocker is left: a new route
    REQUIRE(tickUntil(world, 5, [&] { return walkOf(world, walker).routeIndex == 0; }));
    const WalkAction& walk = walkOf(world, walker);
    CHECK(walk.status == InteractionStatus::None);
    CHECK(walk.interactionCount == 0);
    CHECK(routeEnd(world, walker) == TilePos{6, 5});
}

// ADR-0009 pt 3, W9c: lastSideStep stays when a new goal replaces the route, so it may exceed routeIndex.
// The save accepts it (bound kMaxRouteLength) and the loaded world plays on to the same hash.
TEST_CASE("A side step followed by a new goal survives a save and load",
          "[sim][unit][interaction][archive]") {
    World world = makeWorldWithSideSteps();
    const std::array<World::MemberPlacement, 1> members{{{.type = kSerf, .tile = {1, 2}, .condition = 100}}};
    const auto group = world.insertGroup(0, Direction::E, 1, members);
    REQUIRE_FALSE(group.empty());
    const EntityId<Unit> member = world.groups().get(group)->members[0];
    const auto walkOrNull = [&] { return std::get_if<WalkAction>(&unitOf(world, member).action); };
    REQUIRE(world.orderGroupWalk(group, {9, 2}, Direction::E, kr::sim::OrderSource::Player));
    tick(world, 5);
    place(world, {5, 2}); // after the route was planned around nothing, so the walker meets it
    REQUIRE(tickUntil(world, 200, [&] {
        return walkOrNull() != nullptr && walkOrNull()->lastSideStep != WalkAction::kNoSideStep;
    }));
    REQUIRE(world.orderGroupWalk(group, {2, 8}, Direction::S, kr::sim::OrderSource::Player));
    REQUIRE(tickUntil(world, 100,
                      [&] { return walkOrNull() != nullptr && walkOrNull()->target == TilePos{2, 8}; }));
    REQUIRE(walkOrNull()->lastSideStep > static_cast<std::int32_t>(walkOrNull()->routeIndex));

    const auto bytes = saveState(world);
    World loaded = makeWorldWithSideSteps();
    REQUIRE(loadState(bytes, loaded) == kr::core::ReadError::None);
    CHECK(saveState(loaded) == bytes);
    for (int i = 0; i < 120; ++i) {
        REQUIRE(hashOfState(loaded) == hashOfState(world));
        loaded.tick();
        world.tick();
    }
    CHECK(unitOf(loaded, member).tile == TilePos{2, 8});
}

// T16: an avoid, a push and an obstacle re-route run twice from the same seed and commands hash the same
// every tick.
TEST_CASE("Avoiding and obstacle re-routing are deterministic", "[sim][unit][interaction]") {
    const auto build = [] {
        World world = makeWorld();
        makeBusy(world, place(world, {3, 5}));
        place(world, {4, 8}); // idle: pushed
        const EntityId<Unit> avoider = place(world, {1, 5});
        const EntityId<Unit> pusher = place(world, {1, 8});
        REQUIRE(world.walkUnit(avoider, std::vector<Direction>(5, Direction::E)));
        REQUIRE(world.walkUnit(pusher, std::vector<Direction>(6, Direction::E)));
        raise(world, {{6, 8}});
        return std::pair{std::move(world), avoider};
    };
    auto first = build();
    auto second = build();
    for (int i = 0; i < 250; ++i) {
        first.first.tick();
        second.first.tick();
        REQUIRE(hashOfState(first.first) == hashOfState(second.first));
    }
    CHECK(unitOf(first.first, first.second).tile == TilePos{6, 5});
}
