#include "unit_condition.hpp"

#include <kr/core/state_hasher.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// economy-g1-logistics.md L4, L5, L21: the reservations a delivery record stands for, in the save.

using kr::core::ReadError;
using kr::sim::DeliverTask;
using kr::sim::Delivery;
using kr::sim::EntityId;
using kr::sim::House;
using kr::sim::NoTask;
using kr::sim::Terrain;
using kr::sim::TileOverlay;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::World;

namespace {

    constexpr std::uint8_t kGrain = 0;
    constexpr std::uint8_t kFlour = 1;

    struct Houses {
        EntityId<House> store;
        EntityId<House> mill;   // takes grain, makes flour
        EntityId<House> bakery; // makes flour
    };

    // Position (x, y) covers x-2..x, y-2..y. Type 0 is a store, 1 takes grain, 2 makes flour. With `roads`
    // a road joins the doors of stockedHouses() (y = 7, then x = 21 round the store, then y = 21) and
    // routes have costs, so the logistics pass finds pairs.
    World makeWorld(bool roads = false) {
        kr::data::HouseTypeTable types;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        for (std::uint8_t id = 0; id < 3; ++id) {
            types.types.push_back(
                {.id = id,
                 .key = "type_" + std::to_string(id),
                 .scriptId = id,
                 .plan = plan,
                 .accepts = id == 0 ? kr::data::HouseAccepts::Any : kr::data::HouseAccepts::None});
        }
        std::vector<kr::data::HouseEconomy> economy(3);
        economy[1].inputs = {kGrain};
        economy[1].outputs = {kFlour}; // only the L17 cases fill it
        economy[2].outputs = {kFlour};
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition unit;
        unit.key = "citizen";
        definitions.types.types.push_back(unit);
        unit.id = 1;
        unit.key = "serf";
        definitions.types.types.push_back(unit);
        definitions.stats.resize(2);
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        // Without step ticks a walk ends before its first step.
        definitions.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}};
        Terrain terrain(24, 24);
        if (roads) {
            definitions.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
            for (std::int32_t i = 5; i <= 21; ++i) {
                terrain.setTileOverlay(i, 7, TileOverlay::Road);
                terrain.setTileOverlay(21, i, TileOverlay::Road);
            }
            for (std::int32_t x = 19; x <= 20; ++x) {
                terrain.setTileOverlay(x, 21, TileOverlay::Road);
            }
        }
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return World(std::move(terrain), 5, std::move(types), std::move(definitions), {kinds.table, objects},
                     {}, std::move(economy));
    }

    // Two grain in the store and two flour in the bakery's output.
    Houses stockedHouses(World& world) {
        const Houses houses{world.insertBuiltHouse(0, 0, 20, 20), world.insertBuiltHouse(1, 0, 6, 6),
                            world.insertBuiltHouse(2, 0, 12, 6)};
        REQUIRE(world.addStoreWares(houses.store, kGrain, 2));
        // Only production fills an output; the test sets it directly.
        const_cast<House&>(*world.houses().get(houses.bakery)).wareOut[0] = 2;
        return houses;
    }

    std::uint64_t stateHash(const World& world) {
        kr::core::StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    std::vector<Delivery> records(const World& world) {
        std::vector<Delivery> result;
        world.deliveries().forEachAlive([&](EntityId<Delivery>, const Delivery& d) { result.push_back(d); });
        return result;
    }

    House& edit(World& world, EntityId<House> id) {
        return const_cast<House&>(*world.houses().get(id));
    }

    Unit& editUnit(World& world, EntityId<Unit> id) {
        return const_cast<Unit&>(*world.units().get(id));
    }

    constexpr auto kSerf = static_cast<kr::sim::UnitType>(1);

    // A serf on a free tile with the store->mill record assigned. The assignment pass is private; the test
    // links both sides as World::assignCarrier does.
    struct Carried {
        EntityId<Delivery> delivery;
        EntityId<Unit> carrier;
    };
    Carried carriedDelivery(World& world, const Houses& houses) {
        const Carried carried{
            world.openDelivery(houses.store, kGrain, houses.mill),
            world.insertUnit(kSerf, 0, {.x = 2, .y = 15}, kr::sim::Direction::S, kFedCondition)};
        REQUIRE_FALSE(carried.delivery.empty());
        REQUIRE_FALSE(carried.carrier.empty());
        const_cast<Delivery&>(*world.deliveries().get(carried.delivery)).carrier = carried.carrier;
        editUnit(world, carried.carrier).task = DeliverTask{.delivery = carried.delivery};
        return carried;
    }

    // A store with one grain and the mill on the road, and a serf that took the grain to the mill and has
    // walked 30 ticks from the store with it.
    struct Retarget {
        EntityId<House> store;
        EntityId<House> mill;
        EntityId<Unit> serf;
    };
    Retarget walkingWithGrain(World& world) {
        const Retarget setup{
            world.insertBuiltHouse(0, 0, 20, 20), world.insertBuiltHouse(1, 0, 6, 6),
            world.insertUnit(kSerf, 0, {.x = 16, .y = 21}, kr::sim::Direction::S, kFedCondition)};
        REQUIRE(world.addStoreWares(setup.store, kGrain, 1));
        std::uint32_t tick = 0;
        for (; tick < 300; ++tick) {
            world.tick();
            const auto list = records(world);
            if (!list.empty() && list.front().pickedUp && !world.units().get(setup.serf)->insideHouse) {
                break;
            }
        }
        REQUIRE(tick < 300);
        for (tick = 0; tick < 30; ++tick) {
            world.tick();
        }
        REQUIRE(std::holds_alternative<kr::sim::WalkAction>(world.units().get(setup.serf)->action));
        return setup;
    }

    // The records whose carrier holds the DeliverTask of that record.
    std::size_t carriedCount(const World& world) {
        std::size_t count = 0;
        world.deliveries().forEachAlive([&](EntityId<Delivery> id, const Delivery& d) {
            const Unit* carrier = world.units().get(d.carrier);
            const auto* task = carrier == nullptr ? nullptr : std::get_if<DeliverTask>(&carrier->task);
            count += task != nullptr && task->delivery == id ? 1 : 0;
        });
        return count;
    }

}

TEST_CASE("Open deliveries save and load with identical counters, records and hash (L21)",
          "[sim][economy][save]") {
    World original = makeWorld();
    const Houses houses = stockedHouses(original);
    REQUIRE_FALSE(original.openDelivery(houses.store, kGrain, houses.mill).empty());
    REQUIRE_FALSE(original.openDelivery(houses.bakery, kFlour, houses.store).empty());
    REQUIRE(original.houses().get(houses.store)->reserved[kGrain] == 1);
    REQUIRE(original.houses().get(houses.bakery)->reservedOut[0] == 1);

    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(original), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(records(loaded) == records(original));
    CHECK(records(loaded).size() == 2);
    for (const EntityId<House> id : {houses.store, houses.mill, houses.bakery}) {
        CHECK(*loaded.houses().get(id) == *original.houses().get(id));
    }
}

TEST_CASE("Closing a delivery restores every counter its opening changed (L4, L5, L21)", "[sim][economy]") {
    World world = makeWorld();
    const Houses houses = stockedHouses(world);
    const House store = *world.houses().get(houses.store);
    const House mill = *world.houses().get(houses.mill);
    const House bakery = *world.houses().get(houses.bakery);
    REQUIRE(world.openDemand(houses.mill, kGrain) == 5); // Z = 5

    const EntityId<Delivery> in = world.openDelivery(houses.store, kGrain, houses.mill);
    REQUIRE_FALSE(in.empty());
    CHECK(world.offeredWares(houses.store, kGrain) == 1);
    CHECK(world.openDemand(houses.mill, kGrain) == 4);
    CHECK(world.houses().get(houses.mill)->inTransitDemand[0] == 1);
    REQUIRE(world.closeDelivery(in));
    CHECK(*world.houses().get(houses.store) == store);
    CHECK(*world.houses().get(houses.mill) == mill);

    const EntityId<Delivery> out = world.openDelivery(houses.bakery, kFlour, houses.store);
    REQUIRE_FALSE(out.empty());
    CHECK(world.offeredWares(houses.bakery, kFlour) == 1);
    REQUIRE(world.closeDelivery(out));
    CHECK(*world.houses().get(houses.bakery) == bakery);
    CHECK(*world.houses().get(houses.store) == store);
    CHECK(world.deliveries().size() == 0);
}

TEST_CASE("A save whose reservations disagree with its delivery records is rejected (L21)",
          "[sim][economy][save]") {
    // Each edit breaks one counter of a world with a store->mill and a bakery->store delivery.
    const auto rejected = [](auto&& corrupt) {
        World world = makeWorld();
        const Houses houses = stockedHouses(world);
        REQUIRE_FALSE(world.openDelivery(houses.store, kGrain, houses.mill).empty());
        REQUIRE_FALSE(world.openDelivery(houses.bakery, kFlour, houses.store).empty());
        corrupt(world, houses);
        World target = makeWorld();
        const std::uint64_t before = stateHash(target);
        const ReadError error = kr::sim::loadWorld(kr::sim::saveWorld(world), target);
        return error == ReadError::InvalidValue && stateHash(target) == before;
    };
    CHECK(rejected([](World& w, const Houses& h) { edit(w, h.store).reserved[kGrain] = 3; })); // over stock 2
    CHECK(rejected([](World& w, const Houses& h) { edit(w, h.store).reserved[kGrain] = 0; }));
    CHECK(
        rejected([](World& w, const Houses& h) { edit(w, h.bakery).reservedOut[0] = 3; })); // over wareOut 2
    CHECK(rejected([](World& w, const Houses& h) { edit(w, h.bakery).reservedOut[0] = 0; }));
    CHECK(rejected([](World& w, const Houses& h) { edit(w, h.mill).inTransitDemand[0] = 2; }));
}

TEST_CASE(
    "A carrier's delivery saves and loads, and a carrier link that does not point back is rejected (L21)",
    "[sim][economy][save]") {
    World original = makeWorld();
    const Houses houses = stockedHouses(original);
    const Carried carried = carriedDelivery(original, houses);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(original), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(records(loaded) == records(original));
    CHECK(loaded.units().get(carried.carrier)->task == original.units().get(carried.carrier)->task);

    const auto rejected = [](auto&& corrupt) {
        World world = makeWorld();
        const Houses stocked = stockedHouses(world);
        corrupt(world, carriedDelivery(world, stocked));
        World target = makeWorld();
        const std::uint64_t before = stateHash(target);
        const ReadError error = kr::sim::loadWorld(kr::sim::saveWorld(world), target);
        return error == ReadError::InvalidValue && stateHash(target) == before;
    };
    // The record names the carrier, the carrier holds nothing; the carrier holds a record naming no one.
    CHECK(rejected([](World& w, const Carried& c) { editUnit(w, c.carrier).task = NoTask{}; }));
    CHECK(rejected([](World& w, const Carried& c) {
        const_cast<Delivery&>(*w.deliveries().get(c.delivery)).carrier = {};
    }));
}

TEST_CASE("A dying carrier or a destroyed source ends the delivery before pickup (L21, L22)",
          "[sim][economy]") {
    World world = makeWorld();
    const Houses houses = stockedHouses(world);
    const House store = *world.houses().get(houses.store);
    const House mill = *world.houses().get(houses.mill);

    const Carried dying = carriedDelivery(world, houses);
    world.kill(dying.carrier, 1);
    CHECK(world.deliveries().size() == 0);
    CHECK(*world.houses().get(houses.store) == store);
    CHECK(*world.houses().get(houses.mill) == mill);

    const Carried freed = carriedDelivery(world, houses);
    world.destroyHouse(houses.store, 1);
    CHECK(world.deliveries().size() == 0);
    CHECK(std::holds_alternative<NoTask>(world.units().get(freed.carrier)->task));
    CHECK(*world.houses().get(houses.mill) == mill);

    // A carrier on its way to the source ends its step and stays free where it stands (L17, L23).
    World roads = makeWorld(true);
    const Houses walked = stockedHouses(roads);
    const Carried walking = carriedDelivery(roads, walked);
    const auto run = [&roads](std::uint32_t ticks) {
        for (std::uint32_t tick = 0; tick < ticks; ++tick) {
            roads.tick();
        }
    };
    run(20);
    REQUIRE(std::holds_alternative<kr::sim::WalkAction>(roads.units().get(walking.carrier)->action));
    roads.destroyHouse(walked.store, 1);
    run(20);
    const TilePos stopped = roads.units().get(walking.carrier)->tile;
    run(20);
    CHECK_FALSE(std::holds_alternative<kr::sim::WalkAction>(roads.units().get(walking.carrier)->action));
    CHECK(roads.units().get(walking.carrier)->tile == stopped);
}

TEST_CASE("The logistics pass run every tick gives the state of the pass run only after a change (L14)",
          "[sim][economy][logistics]") {
    // economy-g1-logistics.md §11: a pass with nothing changed is a no-op, so no tick's hash differs.
    World dirtyOnly = makeWorld(true);
    World everyTick = makeWorld(true);
    everyTick.setLogisticsEveryTick(true);
    Houses houses;
    for (World* world : {&dirtyOnly, &everyTick}) {
        houses = stockedHouses(*world);
        // On the road and off it; 4 possible deliveries for 2 carriers, so each carrier picks its own.
        world->insertUnit(kSerf, 0, {.x = 10, .y = 7}, kr::sim::Direction::S, kFedCondition);
        world->insertUnit(kSerf, 0, {.x = 2, .y = 15}, kr::sim::Direction::S, kFedCondition);
    }
    for (std::int32_t i = 5; i <= 21; ++i) {
        CHECK(dirtyOnly.passability().passable(i, 7, kr::sim::Passability::Walk));
        CHECK(dirtyOnly.passability().passable(21, i, kr::sim::Passability::Walk));
    }
    const TilePos storeDoor{.x = 19, .y = 21};
    REQUIRE(dirtyOnly.roadConnected(storeDoor, {.x = 5, .y = 7}));
    REQUIRE(dirtyOnly.roadConnected(storeDoor, {.x = 11, .y = 7}));

    std::uint32_t tick = 1;
    for (; tick <= 40; ++tick) {
        if (tick == 10) { // a later change: a third carrier takes one of the two deliveries left
            for (World* world : {&dirtyOnly, &everyTick}) {
                world->insertUnit(kSerf, 0, {.x = 14, .y = 10}, kr::sim::Direction::S, kFedCondition);
            }
        }
        dirtyOnly.tick();
        everyTick.tick();
        INFO("tick " << tick);
        REQUIRE(stateHash(everyTick) == stateHash(dirtyOnly));
    }
    CHECK(carriedCount(everyTick) == 3);
    CHECK(records(everyTick).size() == 3);
    CHECK(everyTick.offeredWares(houses.store, kGrain) + everyTick.offeredWares(houses.bakery, kFlour) == 1);

    // The carriers walk (L18): run on until a grain reaches the mill. The store's 2 grain are then in its
    // stock, in a carrier's hands or in the mill, and a delivered piece leaves no record behind.
    const auto storeToMill = [&houses](const World& world, bool pickedOnly) {
        return static_cast<std::int32_t>(std::ranges::count_if(records(world), [&](const Delivery& d) {
            return d.source == houses.store && d.target == houses.mill && (d.pickedUp || !pickedOnly);
        }));
    };
    for (; tick <= 800 && everyTick.houses().get(houses.mill)->wareIn[0] == 0; ++tick) {
        dirtyOnly.tick();
        everyTick.tick();
        INFO("tick " << tick);
        REQUIRE(stateHash(everyTick) == stateHash(dirtyOnly));
    }
    const House& mill = *everyTick.houses().get(houses.mill);
    REQUIRE(mill.wareIn[0] >= 1);
    CHECK(everyTick.houses().get(houses.store)->stock[kGrain] + storeToMill(everyTick, true) +
              mill.wareIn[0] ==
          2);
    CHECK(storeToMill(everyTick, false) + mill.wareIn[0] <= 2);
    CHECK(mill.inTransitDemand[0] == storeToMill(everyTick, false));
}

TEST_CASE("A carrier holding its ware saves and loads with the same hash, and a reservation it spent "
          "is rejected (L18, L21)",
          "[sim][economy][logistics][save]") {
    const auto holding = [](World& world) {
        const Houses houses = stockedHouses(world);
        REQUIRE_FALSE(
            world.insertUnit(kSerf, 0, {.x = 16, .y = 21}, kr::sim::Direction::S, kFedCondition).empty());
        for (std::uint32_t tick = 0; tick < 300; ++tick) {
            world.tick();
            const auto list = records(world);
            if (!list.empty() && list.front().pickedUp &&
                !world.units().get(list.front().carrier)->insideHouse) {
                return houses;
            }
        }
        FAIL("no carrier left a house with its ware");
        return houses;
    };
    World original = makeWorld(true);
    const Houses houses = holding(original);
    World loaded = makeWorld(true);
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(original), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(records(loaded) == records(original));
    for (std::uint32_t tick = 0; tick < 5; ++tick) {
        original.tick();
        loaded.tick();
    }
    CHECK(stateHash(loaded) == stateHash(original));

    // The piece left the source with the carrier: a source still reserving it does not load.
    const Delivery carried = records(original).front();
    if (carried.source == houses.store) {
        ++edit(original, houses.store).reserved[carried.ware];
    } else {
        ++edit(original, carried.source).reservedOut[0];
    }
    World target = makeWorld(true);
    CHECK(kr::sim::loadWorld(kr::sim::saveWorld(original), target) == ReadError::InvalidValue);
}

TEST_CASE("A world saved after the pass assigned its carriers loads with the same hash (L21)",
          "[sim][economy][logistics][save]") {
    World original = makeWorld(true);
    static_cast<void>(stockedHouses(original));
    // 5 carriers for 4 possible deliveries: the pass assigns one per round.
    for (std::int32_t x = 8; x <= 16; x += 2) {
        REQUIRE_FALSE(
            original.insertUnit(kSerf, 0, {.x = x, .y = 10}, kr::sim::Direction::S, kFedCondition).empty());
    }
    original.tick();
    REQUIRE(carriedCount(original) == 4);
    REQUIRE(records(original).size() == 4);

    World loaded = makeWorld(true);
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(original), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(records(loaded) == records(original));
    CHECK(carriedCount(loaded) == 4);
    original.tick();
    loaded.tick();
    CHECK(stateHash(loaded) == stateHash(original));
}

TEST_CASE("A free serf steps out into Stay(60) loops, and an order during a stay is still its (L16, L23)",
          "[sim][economy][logistics]") {
    World world = makeWorld(true);
    const Houses houses{world.insertBuiltHouse(0, 0, 20, 20), world.insertBuiltHouse(1, 0, 6, 6),
                        world.insertBuiltHouse(2, 0, 12, 6)};
    const TilePos millDoor{.x = 5, .y = 7};
    const EntityId<Unit> serf = world.insertUnit(kSerf, 0, millDoor, kr::sim::Direction::N, kFedCondition);
    REQUIRE(world.enterHouse(serf, houses.mill));
    const auto stay = [&world, serf] {
        return std::get_if<kr::sim::StayAction>(&world.units().get(serf)->action);
    };

    // The free serf hides and starts out in the same tick (KaM Remake), so his step in ending on the
    // entrance is what shows he got inside.
    const TilePos millEntrance{.x = 5, .y = 6};
    bool wasInside = false;
    for (std::uint32_t tick = 0; tick < 100 && (!wasInside || stay() == nullptr || stay()->ticksLeft == 0);
         ++tick) {
        world.tick();
        wasInside = wasInside || world.units().get(serf)->tile == millEntrance;
    }
    REQUIRE(wasInside);
    REQUIRE(stay() != nullptr);
    CHECK_FALSE(world.units().get(serf)->insideHouse);
    CHECK(world.units().get(serf)->tile == millDoor);
    CHECK(std::holds_alternative<NoTask>(world.units().get(serf)->task));

    // The stay ends free, and the next Stay(60) starts in the same tick.
    const std::uint16_t left = stay()->ticksLeft;
    for (std::uint16_t tick = 0; tick < left; ++tick) {
        world.tick();
    }
    REQUIRE(stay() != nullptr);
    CHECK(stay()->ticksLeft == 60);

    for (std::uint32_t tick = 0; tick < 20; ++tick) {
        world.tick();
    }
    REQUIRE(stay() != nullptr);
    REQUIRE(stay()->ticksLeft == 40);
    REQUIRE(world.addStoreWares(houses.store, kGrain, 1));
    world.tick();
    const Unit& carrier = *world.units().get(serf);
    REQUIRE(std::holds_alternative<DeliverTask>(carrier.task));
    CHECK(carrier.thought == kr::sim::UnitThought::None);
    CHECK(records(world).size() == 1);
    CHECK(records(world).front().carrier == serf);
    world.tick();
    CHECK(std::holds_alternative<kr::sim::WalkAction>(world.units().get(serf)->action));
}

TEST_CASE("A carrier whose target is destroyed after pickup takes the ware to a store, and its pause "
          "saves and loads with the same hash (L20, L21)",
          "[sim][economy][logistics][save]") {
    World original = makeWorld(true);
    const Retarget setup = walkingWithGrain(original);
    original.destroyHouse(setup.mill, 1);
    REQUIRE(records(original).size() == 1);
    CHECK(records(original).front().target.empty());

    const auto phase = [](const World& world, EntityId<Unit> serf) {
        const auto* task = std::get_if<DeliverTask>(&world.units().get(serf)->task);
        return task == nullptr ? std::optional<kr::sim::DeliverPhase>{} : task->phase;
    };
    std::uint32_t tick = 0;
    for (; tick < 20 && phase(original, setup.serf) != kr::sim::DeliverPhase::Rethink; ++tick) {
        original.tick();
    }
    REQUIRE(phase(original, setup.serf) == kr::sim::DeliverPhase::Rethink);
    original.tick();
    CHECK(original.units().get(setup.serf)->thought == kr::sim::UnitThought::Quest);
    CHECK(records(original).front().target == setup.store);

    // The load checks every counter against the records (L21).
    World loaded = makeWorld(true);
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(original), loaded) == ReadError::None);
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(records(loaded) == records(original));
    for (tick = 0; tick < 10; ++tick) {
        original.tick();
        loaded.tick();
    }
    CHECK(stateHash(loaded) == stateHash(original));
    CHECK(phase(original, setup.serf) == kr::sim::DeliverPhase::ToTarget);
    CHECK(original.units().get(setup.serf)->thought == kr::sim::UnitThought::None);

    for (tick = 0; tick < 600 && !records(original).empty(); ++tick) {
        original.tick();
    }
    CHECK(records(original).empty());
    CHECK(original.houses().get(setup.store)->stock[kGrain] == 1);
    CHECK(original.houses().get(setup.store)->reserved[kGrain] == 0);
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(original), loaded) == ReadError::None);
}

TEST_CASE("A nearer demand that appears before pickup takes the delivery at pickup, and the counters "
          "follow the record (L19, L21)",
          "[sim][economy][logistics]") {
    World world = makeWorld(true);
    const EntityId<House> store = world.insertBuiltHouse(0, 0, 20, 20);
    const EntityId<House> far = world.insertBuiltHouse(1, 0, 6, 6);
    const EntityId<Unit> serf =
        world.insertUnit(kSerf, 0, {.x = 16, .y = 21}, kr::sim::Direction::S, kFedCondition);
    REQUIRE(world.addStoreWares(store, kGrain, 1));
    std::uint32_t tick = 0;
    for (; tick < 20 && records(world).empty(); ++tick) {
        world.tick();
    }
    REQUIRE(records(world).size() == 1);
    REQUIRE_FALSE(records(world).front().pickedUp);
    REQUIRE(records(world).front().target == far);
    const std::uint16_t farOpen = world.houses().get(far)->openDemand[0];

    // By road from the store's door the near mill's door is 12 tiles nearer: x 0.9, a gap of 1080 the
    // noise (at most 900) cannot close.
    const EntityId<House> near = world.insertBuiltHouse(1, 0, 18, 6);
    const std::uint16_t nearOpen = world.houses().get(near)->openDemand[0];
    for (tick = 0; tick < 300 && !records(world).front().pickedUp; ++tick) {
        world.tick();
    }
    REQUIRE(records(world).front().pickedUp);
    CHECK(records(world).front().target == near);
    CHECK(world.houses().get(far)->inTransitDemand[0] == 0);
    CHECK(world.houses().get(far)->openDemand[0] == farOpen + 1);
    CHECK(world.houses().get(near)->inTransitDemand[0] == 1);
    CHECK(world.houses().get(near)->openDemand[0] == nearOpen - 1);
    // The load checks every counter against the records (deliveriesMatchHouses).
    World loaded = makeWorld(true);
    CHECK(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == ReadError::None);

    for (tick = 0; tick < 600 && !records(world).empty(); ++tick) {
        world.tick();
    }
    CHECK(records(world).empty());
    CHECK(world.houses().get(near)->wareIn[0] == 1);
    CHECK(std::holds_alternative<NoTask>(world.units().get(serf)->task));
}

TEST_CASE("A carrier with no demand and no store left loses its ware, and the counters stay consistent "
          "(L20, L21)",
          "[sim][economy][logistics]") {
    World world = makeWorld(true);
    const Retarget setup = walkingWithGrain(world);
    world.destroyHouse(setup.store, 1);
    // The source no longer matters once the piece is in hand: the carrier walks on.
    REQUIRE(records(world).size() == 1);
    CHECK(records(world).front().source.empty());
    world.destroyHouse(setup.mill, 1);
    for (std::uint32_t tick = 0; tick < 20 && !records(world).empty(); ++tick) {
        world.tick();
    }
    CHECK(records(world).empty());
    CHECK(std::holds_alternative<NoTask>(world.units().get(setup.serf)->task));
    World loaded = makeWorld(true);
    CHECK(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == ReadError::None);
}

TEST_CASE("A carrier that hands a ware over takes the order out of that house on the spot, without "
          "stepping out (L17)",
          "[sim][economy][logistics]") {
    World world = makeWorld(true);
    const EntityId<House> store = world.insertBuiltHouse(0, 0, 20, 20);
    const EntityId<House> mill = world.insertBuiltHouse(1, 0, 6, 6);
    REQUIRE(world.addStoreWares(store, kGrain, 1));
    edit(world, mill).wareOut[0] = 1; // a finished flour
    // Nearer the store, so the pass sends it with the grain first.
    const EntityId<Unit> serf =
        world.insertUnit(kSerf, 0, {.x = 16, .y = 21}, kr::sim::Direction::S, kFedCondition);
    const auto inMill = [&] {
        const Unit& unit = *world.units().get(serf);
        return unit.insideHouse && unit.insideOf == mill;
    };
    std::uint32_t tick = 0;
    for (; tick < 800 && !inMill(); ++tick) {
        world.tick();
    }
    REQUIRE(inMill());
    for (; tick < 800 && world.houses().get(mill)->wareIn[0] == 0; ++tick) {
        world.tick();
        REQUIRE(inMill());
    }
    // In the tick of the hand-over the same carrier already holds the flour, still inside the mill.
    REQUIRE(world.houses().get(mill)->wareIn[0] == 1);
    CHECK(inMill());
    const auto list = records(world);
    REQUIRE(list.size() == 1);
    CHECK(list.front().source == mill);
    CHECK(list.front().ware == kFlour);
    CHECK(list.front().carrier == serf);
    CHECK(list.front().pickedUp);
}

TEST_CASE("A carrier with no order out of the house it handed over to takes over one whose carrier still "
          "walks there, and that carrier is free where it stands (L17)",
          "[sim][economy][logistics]") {
    World world = makeWorld(true);
    const EntityId<House> store = world.insertBuiltHouse(0, 0, 20, 20);
    const EntityId<House> mill = world.insertBuiltHouse(1, 0, 6, 6);
    REQUIRE(world.addStoreWares(store, kGrain, 1));
    const EntityId<Unit> serf =
        world.insertUnit(kSerf, 0, {.x = 16, .y = 21}, kr::sim::Direction::S, kFedCondition);
    const EntityId<Unit> walker =
        world.insertUnit(kSerf, 0, {.x = 2, .y = 22}, kr::sim::Direction::S, kFedCondition);
    const auto inMill = [&] {
        const Unit& unit = *world.units().get(serf);
        return unit.insideHouse && unit.insideOf == mill;
    };
    std::uint32_t tick = 0;
    for (; tick < 800 && !inMill(); ++tick) {
        world.tick();
    }
    REQUIRE(inMill());
    // A flour order out of the mill for the far serf, linked as World::assignCarrier does.
    edit(world, mill).wareOut[0] = 1;
    const EntityId<Delivery> flour = world.openDelivery(mill, kFlour, store);
    REQUIRE_FALSE(flour.empty());
    const_cast<Delivery&>(*world.deliveries().get(flour)).carrier = walker;
    Unit& walking = editUnit(world, walker);
    walking.task = DeliverTask{.delivery = flour};
    if (auto* stay = std::get_if<kr::sim::StayAction>(&walking.action)) {
        stay->ticksLeft = 0;
    }
    for (; tick < 800 && world.houses().get(mill)->wareIn[0] == 0; ++tick) {
        world.tick();
    }
    REQUIRE(world.houses().get(mill)->wareIn[0] == 1);
    REQUIRE(world.deliveries().isAlive(flour));
    const Delivery& record = *world.deliveries().get(flour);
    CHECK(record.carrier == serf);
    CHECK(record.pickedUp);
    CHECK(inMill());
    CHECK(std::holds_alternative<NoTask>(world.units().get(walker)->task));
    for (std::uint32_t i = 0; i < 20; ++i) {
        world.tick();
    }
    const Unit& freed = *world.units().get(walker);
    CHECK(std::holds_alternative<NoTask>(freed.task));
    CHECK(std::holds_alternative<kr::sim::StayAction>(freed.action));
    CHECK_FALSE(freed.isStepping());
    CHECK(freed.tile != TilePos{.x = 5, .y = 7}); // it stopped short of the mill's door
}
