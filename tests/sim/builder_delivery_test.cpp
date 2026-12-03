#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/core/state_hasher.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/ware_types.hpp>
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

// A road builder's stone demand in the logistics pass (economy-g2-construction.md L1, L3, L4, L7): the
// record naming the builder, its booking on the task, its end with the builder, and the save. Scenario files
// cannot express plans or builders until G2-14, so the worlds are built by hand.

using kr::core::ReadError;
using kr::sim::BuildPhase;
using kr::sim::BuildTask;
using kr::sim::DeliverTask;
using kr::sim::Delivery;
using kr::sim::EntityId;
using kr::sim::House;
using kr::sim::PlanKind;
using kr::sim::TileOverlay;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::World;

namespace {

    constexpr std::uint8_t kStone = 0;
    constexpr auto kBuilder = static_cast<kr::sim::UnitType>(0);
    constexpr auto kSerf = static_cast<kr::sim::UnitType>(1);
    constexpr TilePos kRoad{10, 10};

    // Type 0 is a store at (12, 6) covering 10..12, 4..6, its door on (11, 7). A road runs from the door
    // along y = 7 to x = 14 and down x = 11 to the tile above the road plan on kRoad, or is only the
    // door's tile.
    World makeWorld(bool fullRoad = true) {
        kr::data::HouseTypeTable types;
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        types.types.push_back(
            {.id = 0, .key = "store", .scriptId = 0, .plan = plan, .accepts = kr::data::HouseAccepts::Any});
        kr::sim::UnitDefinitions units;
        kr::data::UnitTypeDefinition unit;
        unit.key = "builder";
        units.types.types.push_back(unit);
        unit.id = 1;
        unit.key = "serf";
        units.types.types.push_back(unit);
        units.stats.resize(2);
        units.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}};
        units.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        units.walk.closestTileDepth = 256;
        units.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        kr::data::WareTable wares;
        wares.types = {{.id = kStone, .key = "stone"}};
        kr::sim::Terrain terrain(24, 24);
        for (std::int32_t x = 11; x <= (fullRoad ? 14 : 11); ++x) {
            terrain.setTileOverlay(x, 7, TileOverlay::Road);
        }
        for (std::int32_t y = 8; fullRoad && y <= 9; ++y) {
            terrain.setTileOverlay(11, y, TileOverlay::Road);
        }
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return withMapExplored(World(std::move(terrain), 5, std::move(types), std::move(units),
                                     {kinds.table, objects}, {}, std::vector<kr::data::HouseEconomy>(1), {},
                                     wares));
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

    // A builder sent to a road plan on kRoad, a store with three stone and two free serfs.
    struct BuilderRun {
        World world;
        EntityId<House> store;
        EntityId<Unit> builder;

        explicit BuilderRun(bool fullRoad = true) : world(makeWorld(fullRoad)) {
            store = world.insertBuiltHouse(0, 0, 12, 6);
            REQUIRE(world.addStoreWares(store, kStone, 3));
            builder = world.insertUnit(kBuilder, 0, {5, 10}, kr::sim::Direction::S, kFedCondition);
            REQUIRE_FALSE(world.insertUnit(kSerf, 0, {14, 8}, kr::sim::Direction::S, kFedCondition).empty());
            REQUIRE_FALSE(world.insertUnit(kSerf, 0, {13, 9}, kr::sim::Direction::S, kFedCondition).empty());
            REQUIRE_FALSE(world.addFieldPlan(0, kRoad, PlanKind::Road).empty());
        }

        [[nodiscard]] const BuildTask* task() const {
            return std::get_if<BuildTask>(&world.units().get(builder)->task);
        }

        // Ticks until `done` holds, at most `limit` ticks; whether it holds.
        template <class Done> bool runUntil(Done done, int limit = 1000) {
            for (int tick = 0; tick < limit && !done(); ++tick) {
                world.tick();
            }
            return done();
        }

        // Ticks until the logistics pass has opened the record for the builder; that record.
        Delivery opened() {
            REQUIRE(runUntil([&] { return world.deliveries().size() > 0; }));
            const std::vector<Delivery> list = records(world);
            REQUIRE(list.size() == 1);
            return list.front();
        }

        // The save loads, which checks every booking against the records, and keeps the state.
        void checkRoundTrip() {
            World loaded = makeWorld();
            REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == ReadError::None);
            CHECK(stateHash(loaded) == stateHash(world));
        }
    };

}

TEST_CASE("A road builder's stone demand gets one delivery and the task books it (L1, L3, L4)",
          "[sim][economy][build]") {
    BuilderRun run;
    const Delivery delivery = run.opened();
    CHECK(delivery.targetUnit == run.builder);
    CHECK(delivery.target.empty());
    CHECK(delivery.source == run.store);
    CHECK(delivery.ware == kStone);
    CHECK_FALSE(delivery.carrier.empty());
    REQUIRE(run.task() != nullptr);
    CHECK(run.task()->phase == BuildPhase::FieldWork);
    CHECK(run.task()->wareDemand);
    CHECK(run.task()->wareInTransit);

    // Two more stone and a free serf stay, yet the booked demand opens no second record.
    REQUIRE(run.runUntil([&] { return records(run.world).front().pickedUp; }));
    const std::vector<Delivery> later = records(run.world);
    REQUIRE(later.size() == 1);
    CHECK(later.front().targetUnit == run.builder);
    REQUIRE(run.task() != nullptr);
    CHECK(run.task()->wareInTransit);
    run.checkRoundTrip();
}

TEST_CASE("A lone road tile at the offer's door is enough for a builder's delivery (L4)",
          "[sim][economy][build]") {
    BuilderRun run(false);
    const Delivery delivery = run.opened();
    CHECK(delivery.targetUnit == run.builder);
    CHECK(delivery.source == run.store);
}

TEST_CASE("A carrier hands the stone over beside the builder, who finishes the road (L6, F9)",
          "[sim][economy][build]") {
    BuilderRun run;
    const EntityId<Unit> carrier = run.opened().carrier;
    const auto handingOver = [&] {
        const auto* task = std::get_if<DeliverTask>(&run.world.units().get(carrier)->task);
        return task != nullptr && task->phase == kr::sim::DeliverPhase::InTarget;
    };
    REQUIRE(run.runUntil(handingOver));
    run.checkRoundTrip();
    REQUIRE(run.runUntil([&] { return run.task() == nullptr; }));
    CHECK(run.world.terrain().overlayAt(kRoad.x, kRoad.y) == TileOverlay::Road);
    CHECK(run.world.houses().get(run.store)->stock[kStone] == 2);
    CHECK(run.world.deliveries().size() == 0);
    CHECK_FALSE(std::holds_alternative<DeliverTask>(run.world.units().get(carrier)->task));
}

TEST_CASE("A builder's death ends its delivery: an uncarried record closes, a carried piece is "
          "retargeted (L7)",
          "[sim][economy][build]") {
    SECTION("before pickup") {
        BuilderRun run;
        const Delivery delivery = run.opened();
        REQUIRE_FALSE(delivery.pickedUp);
        const EntityId<Unit> carrier = delivery.carrier;
        run.world.kill(run.builder, 1);
        CHECK(run.world.deliveries().size() == 0);
        CHECK(run.task() == nullptr);
        CHECK_FALSE(std::holds_alternative<DeliverTask>(run.world.units().get(carrier)->task));
        run.checkRoundTrip();
        // The periodic consistency asserts run over these ticks; no record is opened for the dead builder.
        run.runUntil([] { return false; }, 300);
        CHECK(run.world.deliveries().size() == 0);
        run.checkRoundTrip();
    }
    SECTION("after pickup") {
        BuilderRun run;
        const EntityId<Unit> carrier = run.opened().carrier;
        REQUIRE(run.runUntil([&] {
            const std::vector<Delivery> list = records(run.world);
            return list.size() == 1 && list.front().pickedUp && !run.world.units().get(carrier)->insideHouse;
        }));
        run.world.kill(run.builder, 1);
        const std::vector<Delivery> list = records(run.world);
        REQUIRE(list.size() == 1);
        CHECK(list.front().targetUnit.empty());
        CHECK(list.front().pickedUp);
        CHECK(run.task() == nullptr);
        run.checkRoundTrip();
        // The carrier takes the piece the G1 abandon way: back to a store, and the record closes.
        CHECK(run.runUntil([&] { return run.world.deliveries().size() == 0; }, 600));
        run.checkRoundTrip();
    }
}
