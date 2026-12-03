#include "archive_helpers.hpp"
#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/ware_types.hpp>
#include <kr/data/work_plans.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_save.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// Construction site supply (economy-g2-construction.md L1, L2, L5, L8, S1, S9; g2-8-logistics-map.md §5).
// Scenario files cannot express builders until the G2-14 vocabulary, so the world is built by hand as in
// site_dig_test.cpp, with the store, serf and roads of delivery_test.cpp.

using kr::sim::BuildState;
using kr::sim::BuildTask;
using kr::sim::Delivery;
using kr::sim::EntityId;
using kr::sim::House;
using kr::sim::TileOverlay;
using kr::sim::Unit;
using kr::sim::World;
using kr::sim::test::hashOfState;

namespace {

    constexpr std::uint8_t kSawmill = 0; // takes trunk when done
    constexpr std::uint8_t kStore = 1;
    constexpr std::uint8_t kQuarry = 2;   // no input slots
    constexpr std::uint8_t kWorkshop = 3; // takes timber when done
    constexpr std::uint8_t kSplit = 4;    // a footprint tile apart from the others, dug last
    constexpr std::uint8_t kRing = 5;     // eight tiles around an empty centre
    constexpr std::uint8_t kNotch = 6;    // the 3x3 plan without its top right tile

    constexpr std::uint8_t kTrunk = 0;
    constexpr std::uint8_t kStone = 1;
    constexpr std::uint8_t kTimber = 2;

    constexpr std::uint8_t kSawmillWood = 3;
    constexpr std::uint8_t kSawmillStone = 2;
    constexpr std::uint8_t kQuarryWood = 2;
    constexpr std::uint8_t kQuarryStone = 1;
    constexpr std::uint16_t kStocked = 5; // of each ware in the store

    constexpr auto kBuilder = static_cast<kr::sim::UnitType>(0);
    constexpr auto kSerf = static_cast<kr::sim::UnitType>(1);

    // A 3x3 house in a 4x4 plan: the site at (10, 10) covers 8..10 x 8..10, door (9, 11); the store at
    // (20, 20) has its door at (19, 21). A road joins the doors: y = 21 from x = 9, then x = 9 up to y = 11.
    // `entranceRoad` also puts a road on the site's entrance tile (9, 10).
    World makeWorld(bool entranceRoad = false) {
        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        plan[3][1] = kr::data::HousePlanTile::Entrance;
        kr::data::HouseTypeTable types;
        types.types.push_back({.id = kSawmill, .key = "sawmill", .scriptId = kSawmill, .plan = plan});
        types.types.push_back({.id = kStore,
                               .key = "store",
                               .scriptId = kStore,
                               .plan = plan,
                               .accepts = kr::data::HouseAccepts::Any});
        types.types.push_back(
            {.id = kQuarry, .key = "quarry", .scriptId = kQuarry, .plan = plan, .maxBuilders = 2});
        types.types.push_back({.id = kWorkshop,
                               .key = "workshop",
                               .scriptId = kWorkshop,
                               .plan = plan,
                               .releasedBy = kSawmill});
        // At (10, 10) the split plan covers (8, 7), (9, 10) and (10, 10); a ring at (9, 8) closes (8, 7) in.
        kr::data::HousePlan split{};
        split[0][0] = kr::data::HousePlanTile::House;
        split[3][1] = kr::data::HousePlanTile::Entrance;
        split[3][2] = kr::data::HousePlanTile::House;
        types.types.push_back({.id = kSplit, .key = "split", .scriptId = kSplit, .plan = split});
        kr::data::HousePlan ring = plan;
        ring[2][1] = kr::data::HousePlanTile::None;
        types.types.push_back({.id = kRing, .key = "ring", .scriptId = kRing, .plan = ring});
        kr::data::HousePlan notch = plan;
        notch[1][2] = kr::data::HousePlanTile::None;
        types.types.push_back({.id = kNotch, .key = "notch", .scriptId = kNotch, .plan = notch});
        std::vector<kr::data::HouseEconomy> economy(7);
        economy[kSplit].cost = {.wood = 1, .stone = 1};
        economy[kSawmill].cost = {.wood = kSawmillWood, .stone = kSawmillStone};
        economy[kSawmill].inputs = {kTrunk};
        economy[kSawmill].outputs = {kTimber};
        economy[kQuarry].cost = {.wood = kQuarryWood, .stone = kQuarryStone};
        economy[kQuarry].outputs = {kStone};
        economy[kWorkshop].inputs = {kTimber};

        kr::sim::UnitDefinitions units;
        kr::data::UnitTypeDefinition type;
        type.key = "builder";
        units.types.types.push_back(type);
        type.id = 1;
        type.key = "serf";
        units.types.types.push_back(type);
        units.stats.resize(2);
        units.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}};
        units.pathCost = {.straight = 10, .diagonal = 14, .unit = 15, .locked = 200, .offRoad = 25};
        units.walk.closestTileDepth = 256;
        units.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks

        kr::data::WareTable wares;
        wares.types = {
            {.id = kTrunk, .key = "trunk"}, {.id = kStone, .key = "stone"}, {.id = kTimber, .key = "timber"}};

        kr::sim::Terrain terrain(24, 24);
        for (std::int32_t i = 9; i <= 19; ++i) {
            terrain.setTileOverlay(i, 21, TileOverlay::Road);
        }
        for (std::int32_t y = 11; y <= 21; ++y) {
            terrain.setTileOverlay(9, y, TileOverlay::Road);
        }
        if (entranceRoad) {
            terrain.setTileOverlay(9, 10, TileOverlay::Road);
        }
        const auto kinds =
            kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
        REQUIRE(kinds.ok());
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        kr::data::FieldStages stages;
        stages.corn.resize(1);
        return withMapExplored(World(std::move(terrain), 7, std::move(types), std::move(units),
                                     {kinds.table, objects}, {}, std::move(economy), stages, wares));
    }

    std::vector<Delivery> records(const World& world) {
        std::vector<Delivery> result;
        world.deliveries().forEachAlive([&](EntityId<Delivery>, const Delivery& d) { result.push_back(d); });
        return result;
    }

    struct Supply {
        World world;
        EntityId<House> store;
        EntityId<Unit> builder;
        EntityId<Unit> serf;
        EntityId<House> site;

        // A stocked store, a serf by it and a builder that digs a `type` plan and walks out: the site is
        // Wood. The digger then dies, so no builder takes the site (A8) until hire() adds one.
        explicit Supply(std::uint8_t type = kSawmill, bool entranceRoad = false)
            : world(makeWorld(entranceRoad)) {
            store = world.insertBuiltHouse(kStore, 0, 20, 20);
            for (const std::uint8_t ware : {kTrunk, kStone, kTimber}) {
                REQUIRE(world.addStoreWares(store, ware, kStocked));
            }
            serf = world.insertUnit(kSerf, 0, {16, 21}, kr::sim::Direction::S, kFedCondition);
            builder = world.insertUnit(kBuilder, 0, {9, 13}, kr::sim::Direction::N, kFedCondition);
            REQUIRE_FALSE(world.placeHousePlan(0, type, 10, 10).empty());
            runUntil([&] { return task() != nullptr && !task()->site.empty(); });
            REQUIRE(task() != nullptr);
            site = task()->site;
            runUntil([&] { return world.houses().get(site)->buildState == BuildState::Wood; });
            REQUIRE(world.houses().get(site)->buildState == BuildState::Wood);
            world.kill(builder, kr::sim::kNoHand);
        }

        // A free builder east of the site, not yet assigned.
        void hire() {
            builder = world.insertUnit(kBuilder, 0, {13, 13}, kr::sim::Direction::N, kFedCondition);
        }

        [[nodiscard]] const BuildTask* task() const {
            return std::get_if<BuildTask>(&world.units().get(builder)->task);
        }

        [[nodiscard]] const House& siteHouse() const { return *world.houses().get(site); }

        // Ticks until `done` holds, at most `limit` ticks; the ticks taken.
        template <class Done> int runUntil(Done done, int limit = 5000) {
            int ticks = 0;
            while (!done() && ticks < limit) {
                world.tick();
                ++ticks;
            }
            return ticks;
        }

        // A carrier outside any house holds a build ware for the site.
        [[nodiscard]] bool carrying() const {
            const auto list = records(world);
            return list.size() == 1 && list.front().pickedUp && list.front().target == site &&
                   !world.units().get(list.front().carrier)->insideHouse;
        }

        [[nodiscard]] bool supplied(std::uint8_t wood, std::uint8_t stone) const {
            return siteHouse().wareIn[0] == wood && siteHouse().wareIn[1] == stone;
        }

        [[nodiscard]] bool hitting() const {
            return task() != nullptr && task()->phase == kr::sim::BuildPhase::Hit;
        }

        // The whole sawmill cost delivered, so hits do not run dry (S17).
        void supplyAll() {
            runUntil([&] { return supplied(kSawmillWood, kSawmillStone) && records(world).empty(); });
            REQUIRE(supplied(kSawmillWood, kSawmillStone));
        }

        [[nodiscard]] kr::sim::TileLock lockAt(std::int32_t x, std::int32_t y) const {
            return world.terrain().lockAt(x, y);
        }
    };

    // S12: a cell just outside the 8..10 x 8..10 footprint, by an edge, and the facing toward it.
    [[nodiscard]] bool besideSite(kr::sim::TilePos tile) {
        const bool alongX = tile.x >= 8 && tile.x <= 10 && (tile.y == 7 || tile.y == 11);
        const bool alongY = tile.y >= 8 && tile.y <= 10 && (tile.x == 7 || tile.x == 11);
        return alongX || alongY;
    }

    // What handStats must equal at any moment (economy-g5-market-panel.md ST2, §7): per hand and type,
    // living Done houses as quantity and, unless closed for the worker, open; living plans and sites as wip.
    [[nodiscard]] bool statsMatchRecount(const World& world) {
        const std::size_t types = world.houseTypes().types.size();
        std::vector<kr::sim::HouseStats> counted(kr::sim::kMaxPlayers * types);
        world.houses().forEachAlive([&](EntityId<House>, const House& house) {
            kr::sim::HouseStats& stats = counted[(house.owner * types) + house.type];
            if (house.buildState == BuildState::Done) {
                ++stats.quantity;
                if (!house.closedForWorker) {
                    ++stats.open;
                }
            } else {
                ++stats.wip;
            }
        });
        world.housePlans().forEachAlive([&](EntityId<kr::sim::HousePlan>, const kr::sim::HousePlan& plan) {
            ++counted[(plan.hand * types) + plan.type].wip;
        });
        // ST3: owned units that are not dead or dying, and trainees in the queues of living houses.
        const std::size_t unitTypes = world.unitDefinitions().types.types.size();
        std::vector<kr::sim::UnitStats> units(kr::sim::kMaxPlayers * unitTypes);
        world.units().forEachAlive([&](EntityId<kr::sim::Unit>, const kr::sim::Unit& unit) {
            if (unit.owner < kr::sim::kMaxPlayers && !kr::sim::isDeadOrDying(unit)) {
                ++units[(unit.owner * unitTypes) + static_cast<std::size_t>(unit.type)].quantity;
            }
        });
        world.houses().forEachAlive([&](EntityId<House>, const House& house) {
            for (const std::uint8_t trainee : house.schoolQueue) {
                if (trainee != kr::sim::kNoTrainee) {
                    ++units[(house.owner * unitTypes) + trainee].training;
                }
            }
        });
        for (std::uint8_t hand = 0; hand < kr::sim::kMaxPlayers; ++hand) {
            for (std::size_t type = 0; type < types; ++type) {
                if (world.handStats(hand).houses[type] != counted[(hand * types) + type]) {
                    return false;
                }
            }
            for (std::size_t type = 0; type < unitTypes; ++type) {
                if (world.handStats(hand).units[type] != units[(hand * unitTypes) + type]) {
                    return false;
                }
            }
        }
        return true;
    }

    [[nodiscard]] kr::sim::Direction facingSite(kr::sim::TilePos tile) {
        using kr::sim::Direction;
        return tile.y == 7    ? Direction::S
               : tile.y == 11 ? Direction::N
               : tile.x == 7  ? Direction::E
                              : Direction::W;
    }

}

TEST_CASE("A Wood site gets its wood and stone cost delivered to slots 0 and 1, and no more (L1, L2, S1, S9)",
          "[sim][build][economy]") {
    Supply supply;
    // The whole cost is demanded at the walk-out end, a pass of the same tick may already carry a piece.
    const House& site = supply.siteHouse();
    CHECK(site.openDemand[0] + site.inTransitDemand[0] == kSawmillWood);
    CHECK(site.openDemand[1] + site.inTransitDemand[1] == kSawmillStone);
    // The type's trunk input is not a site's (L2: the build state wins over the type).
    CHECK(supply.world.openDemand(supply.site, kTrunk) == 0);

    supply.runUntil(
        [&] { return supply.supplied(kSawmillWood, kSawmillStone) && records(supply.world).empty(); });
    REQUIRE(supply.supplied(kSawmillWood, kSawmillStone));
    supply.runUntil([] { return false; }, 1000);
    CHECK(supply.supplied(kSawmillWood, kSawmillStone));
    CHECK(records(supply.world).empty());
    const House& done = supply.siteHouse();
    for (std::size_t slot = 0; slot < 2; ++slot) {
        CHECK(done.openDemand[slot] == 0);
        CHECK(done.inTransitDemand[slot] == 0);
    }
    const House& store = *supply.world.houses().get(supply.store);
    CHECK(store.stock[kTimber] == kStocked - kSawmillWood);
    CHECK(store.stock[kStone] == kStocked - kSawmillStone);
    CHECK(store.stock[kTrunk] == kStocked);
    CHECK(std::holds_alternative<kr::sim::NoTask>(supply.world.units().get(supply.serf)->task));
}

TEST_CASE("A site's High4 demand is served before a nearer house's Norm demand for the same ware (L1)",
          "[sim][build][economy]") {
    Supply supply;
    // Door (13, 21) on the road, 6 tiles from the store's door; the site's is about 14 away.
    const EntityId<House> workshop = supply.world.insertBuiltHouse(kWorkshop, 0, 14, 20);
    REQUIRE(supply.world.openDemand(workshop, kTimber) > 0);
    const auto toWorkshop = [&] {
        const auto list = records(supply.world);
        return std::ranges::any_of(list, [&](const Delivery& d) { return d.target == workshop; });
    };
    supply.runUntil(toWorkshop);
    REQUIRE(toWorkshop());
    // One serf: the workshop's first piece is booked only once the whole cost of the site is.
    CHECK(supply.siteHouse().openDemand[0] == 0);
    CHECK(supply.siteHouse().openDemand[1] == 0);
}

TEST_CASE("A save with a build ware in flight to a site continues to the same state (L5, S1)",
          "[sim][build][economy][save]") {
    Supply supply;
    // The second piece, so the site already holds one.
    supply.runUntil([&] {
        return supply.carrying() && supply.siteHouse().wareIn[0] + supply.siteHouse().wareIn[1] == 1;
    });
    REQUIRE(supply.carrying());
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(supply.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(supply.world));
    for (int i = 0; i < 600; ++i) {
        supply.world.tick();
        loaded.tick();
    }
    CHECK(hashOfState(loaded) == hashOfState(supply.world));
}

TEST_CASE("A site destroyed with a build ware in flight loses its wares, and the carrier takes the piece to "
          "a store (L8, S21, L20)",
          "[sim][build][economy][save]") {
    Supply supply;
    supply.runUntil([&] {
        return supply.carrying() && supply.siteHouse().wareIn[0] + supply.siteHouse().wareIn[1] == 1;
    });
    REQUIRE(supply.carrying());
    supply.world.destroyHouse(supply.site, kr::sim::kNoHand);
    REQUIRE_FALSE(supply.world.houses().isAlive(supply.site));
    supply.runUntil([&] { return records(supply.world).empty(); }, 1000);
    supply.runUntil([] { return false; }, 100);
    CHECK(records(supply.world).empty());
    CHECK(std::holds_alternative<kr::sim::NoTask>(supply.world.units().get(supply.serf)->task));
    // The piece delivered went with the site; the one in hand is back in the store.
    const House& store = *supply.world.houses().get(supply.store);
    CHECK(store.stock[kTimber] + store.stock[kStone] == 2 * kStocked - 1);
    CHECK(store.reserved[kTimber] == 0);
    CHECK(store.reserved[kStone] == 0);
    World loaded = makeWorld();
    CHECK(kr::sim::loadWorld(kr::sim::saveWorld(supply.world), loaded) == kr::core::ReadError::None);
}

TEST_CASE("A Wood site of a type with no input slots holds its build wares and saves and loads (L2)",
          "[sim][build][economy][save]") {
    Supply supply(kQuarry);
    supply.runUntil(
        [&] { return supply.supplied(kQuarryWood, kQuarryStone) && records(supply.world).empty(); });
    REQUIRE(supply.supplied(kQuarryWood, kQuarryStone));
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(supply.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(supply.world));
    CHECK(loaded.houses().get(supply.site)->wareIn[0] == kQuarryWood);
    CHECK(loaded.houses().get(supply.site)->wareIn[1] == kQuarryStone);
}

TEST_CASE("A builder assigned to a Wood site hits it 5 times from a spot beside it, then from another (S12, "
          "S13)",
          "[sim][build]") {
    Supply supply;
    supply.supplyAll();
    supply.hire();
    REQUIRE(supply.world.assignBuilder(supply.builder, supply.site));
    // One candidate per footprint edge: the 3x3 footprint has 12, all walkable here.
    REQUIRE(supply.task() != nullptr);
    CHECK(std::popcount(supply.task()->hitSpots) == 12);
    supply.runUntil([&] { return supply.hitting(); });
    REQUIRE(supply.hitting());
    const Unit& builder = *supply.world.units().get(supply.builder);
    const kr::sim::TilePos first = builder.tile;
    CHECK(besideSite(first));
    CHECK(builder.direction == facingSite(first));
    // Remake (economy-construction-hit-ticks.md): on arrival a 1-tick turn, then hits of a 5-tick wind-up
    // and a 6-tick swing, the progress landing as the swing starts.
    const auto progressIn = [&](std::int32_t progress) {
        return supply.runUntil([&] { return supply.siteHouse().progress == progress; });
    };
    CHECK(progressIn(5) == 1 + 5);
    for (const std::int32_t progress : {10, 15, 20, 25}) {
        CHECK(progressIn(progress) == 11);
    }
    // The next spot is picked as the 5th hit's swing ends, never the own cell, so the builder walks L >= 1
    // ticks; the 6th hit lands 12 + L ticks after the 5th.
    supply.runUntil([] { return false; }, 5);
    CHECK(std::holds_alternative<kr::sim::StayAction>(builder.action));
    supply.runUntil([] { return false; }, 1);
    CHECK(std::holds_alternative<kr::sim::WalkAction>(builder.action));
    CHECK(builder.tile == first);
    const int walk = supply.runUntil([&] { return supply.hitting(); });
    REQUIRE(supply.hitting());
    CHECK(walk >= 1);
    CHECK(builder.tile != first);
    CHECK(besideSite(builder.tile));
    CHECK(builder.direction == facingSite(builder.tile));
    CHECK(progressIn(30) == 1 + 5);
}

TEST_CASE("A site takes no more hitting builders than its type's maxBuilders, and its destruction frees them "
          "(S18, S19)",
          "[sim][build]") {
    Supply supply;
    supply.supplyAll();
    const EntityId<Unit> second =
        supply.world.insertUnit(kBuilder, 0, {14, 13}, kr::sim::Direction::N, kFedCondition);
    supply.hire();
    REQUIRE(supply.world.assignBuilder(supply.builder, supply.site));
    CHECK_FALSE(supply.world.assignBuilder(second, supply.site));
    CHECK(std::holds_alternative<kr::sim::NoTask>(supply.world.units().get(second)->task));
    supply.runUntil([&] { return supply.hitting(); });
    REQUIRE(supply.hitting());
    supply.world.destroyHouse(supply.site, kr::sim::kNoHand);
    CHECK(supply.task() == nullptr);
    const auto* stay = std::get_if<kr::sim::StayAction>(&supply.world.units().get(supply.builder)->action);
    REQUIRE(stay != nullptr);
    CHECK_FALSE(stay->locked);
}

TEST_CASE("Damage destroys a Wood site when it reaches the progress, and the road its dig laid turns to dug "
          "earth (S16, S21)",
          "[sim][build]") {
    Supply supply;
    supply.supplyAll();
    supply.hire();
    REQUIRE(supply.world.assignBuilder(supply.builder, supply.site));
    supply.runUntil([&] { return supply.siteHouse().progress == 15; });
    REQUIRE(supply.siteHouse().progress == 15);
    REQUIRE(supply.world.terrain().overlayAt(9, 10) == TileOverlay::Road);
    supply.world.damageHouse(supply.site, 14, kr::sim::kNoHand);
    REQUIRE(supply.world.houses().isAlive(supply.site));
    CHECK(supply.world.houseHealth(supply.site) == 1);
    supply.world.damageHouse(supply.site, 1, kr::sim::kNoHand);
    CHECK_FALSE(supply.world.houses().isAlive(supply.site));
    bool building = false;
    supply.world.units().forEachAlive([&](EntityId<Unit>, const Unit& unit) {
        const auto* task = std::get_if<BuildTask>(&unit.task);
        building = building || (task != nullptr && task->site == supply.site);
    });
    CHECK_FALSE(building);
    CHECK(supply.world.terrain().overlayAt(9, 10) == TileOverlay::Dig3);
    CHECK(supply.world.terrain().objectAt(9, 10) == kr::sim::Terrain::kNoObject);
    CHECK(supply.world.terrain().overlayAt(9, 11) == TileOverlay::Road);
}

TEST_CASE("Any damage destroys a Wood site with no progress, which keeps a road its plan was placed over "
          "(S16, S21)",
          "[sim][build]") {
    Supply supply(kSawmill, true);
    REQUIRE(supply.siteHouse().progress == 0);
    supply.world.damageHouse(supply.site, 1, kr::sim::kNoHand);
    CHECK_FALSE(supply.world.houses().isAlive(supply.site));
    CHECK(supply.world.terrain().overlayAt(9, 10) == TileOverlay::Road);
}

namespace {

    // S21: a ruin's rubble objects, 68 + random(6).
    [[nodiscard]] bool rubble(std::uint8_t object) {
        return object >= 68 && object <= 73;
    }

}

TEST_CASE("A destroyed house leaves Dig3 on its footprint and rubble only where a 2x2 block of it ends, the "
          "same for the same seed (S21)",
          "[sim][build][determinism]") {
    const auto ruin = [] {
        World world = makeWorld();
        const EntityId<House> house = world.insertBuiltHouse(kNotch, 0, 10, 10);
        REQUIRE_FALSE(house.empty());
        world.destroyHouse(house, kr::sim::kNoHand);
        return world;
    };
    const World world = ruin();
    // The notch covers 8..10 x 8..10 but (10, 8), so (10, 9) gets no rubble.
    for (std::int32_t y = 0; y < world.terrain().height(); ++y) {
        for (std::int32_t x = 0; x < world.terrain().width(); ++x) {
            const bool footprint = x >= 8 && x <= 10 && y >= 8 && y <= 10 && !(x == 10 && y == 8);
            const bool block = (x == 9 && y == 9) || (x == 9 && y == 10) || (x == 10 && y == 10);
            if (footprint) {
                CHECK(world.terrain().overlayAt(x, y) == TileOverlay::Dig3);
                CHECK(world.terrain().lockAt(x, y) == kr::sim::TileLock::None);
            }
            const std::uint8_t object = world.terrain().objectAt(x, y);
            CHECK((block ? rubble(object) : object == kr::sim::Terrain::kNoObject));
        }
    }
    const World again = ruin();
    CHECK(std::ranges::equal(again.terrain().objects(), world.terrain().objects()));
    CHECK(hashOfState(again) == hashOfState(world));
}

TEST_CASE("A destroyed Stone site leaves a ruin, with Dig3 in place of the road its dig laid (S21)",
          "[sim][build]") {
    Supply supply;
    supply.supplyAll();
    supply.hire();
    REQUIRE(supply.world.assignBuilder(supply.builder, supply.site));
    supply.runUntil([&] { return supply.siteHouse().progress == kSawmillWood * 50 + 5; });
    REQUIRE(supply.siteHouse().buildState == BuildState::Stone);
    REQUIRE(supply.world.terrain().overlayAt(9, 10) == TileOverlay::Road);
    supply.world.destroyHouse(supply.site, kr::sim::kNoHand);
    for (std::int32_t y = 8; y <= 10; ++y) {
        for (std::int32_t x = 8; x <= 10; ++x) {
            CHECK(supply.world.terrain().overlayAt(x, y) == TileOverlay::Dig3);
            CHECK(supply.lockAt(x, y) == kr::sim::TileLock::None);
            const std::uint8_t object = supply.world.terrain().objectAt(x, y);
            CHECK((x >= 9 && y >= 9 ? rubble(object) : object == kr::sim::Terrain::kNoObject));
        }
    }
    CHECK(supply.world.terrain().overlayAt(9, 11) == TileOverlay::Road);
}

TEST_CASE("A save in the middle of a hit continues to the same state (S13)", "[sim][build][save]") {
    Supply supply;
    supply.supplyAll();
    supply.hire();
    REQUIRE(supply.world.assignBuilder(supply.builder, supply.site));
    // In the swing of the spot's second hit.
    supply.runUntil(
        [&] { return supply.hitting() && supply.task()->hitsLeft == 3 && supply.task()->hitStage == 0; });
    REQUIRE(supply.hitting());
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(supply.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(supply.world));
    for (int i = 0; i < 300; ++i) {
        supply.world.tick();
        loaded.tick();
    }
    CHECK(hashOfState(loaded) == hashOfState(supply.world));
}

TEST_CASE("Hits build a supplied site 5 at a time, a ware per 50, wood before stone, and lock the footprint "
          "at the first hit in Stone (S2, S14, S15, S16, S22)",
          "[sim][build]") {
    using kr::sim::TileLock;
    Supply supply;
    supply.supplyAll();
    // S22: a unit left on the footprint, away from the door.
    const EntityId<Unit> stray =
        supply.world.insertUnit(kBuilder, 0, {8, 8}, kr::sim::Direction::N, kFedCondition);
    REQUIRE_FALSE(stray.empty());
    supply.hire();
    REQUIRE(supply.world.assignBuilder(supply.builder, supply.site));
    const auto progressIs = [&](std::int32_t progress) {
        supply.runUntil([&] { return supply.siteHouse().progress == progress; });
        REQUIRE(supply.siteHouse().progress == progress);
    };
    // The first hit starts the first band and takes its wood (economy-g2-construction.md test 12).
    progressIs(5);
    CHECK(supply.supplied(kSawmillWood - 1, kSawmillStone));
    progressIs(15);
    CHECK(supply.world.houseHealth(supply.site) == 15);
    progressIs(50);
    CHECK(supply.supplied(kSawmillWood - 1, kSawmillStone));
    progressIs(55);
    CHECK(supply.supplied(kSawmillWood - 2, kSawmillStone));
    // Stone once the wood is built in; the footprint stays Digged until the next hit.
    progressIs(kSawmillWood * 50);
    CHECK(supply.siteHouse().buildState == BuildState::Stone);
    CHECK(supply.supplied(0, kSawmillStone));
    CHECK(supply.lockAt(9, 9) == TileLock::Digged);
    progressIs(kSawmillWood * 50 + 5);
    CHECK(supply.supplied(0, kSawmillStone - 1));
    for (std::int32_t y = 8; y <= 10; ++y) {
        for (std::int32_t x = 8; x <= 10; ++x) {
            CHECK(supply.lockAt(x, y) == TileLock::House);
        }
    }
    const kr::sim::TilePos moved = supply.world.units().get(stray)->tile;
    CHECK(std::abs(moved.x - 9) <= 1);
    CHECK((moved.y == 11 || moved.y == 12));
    // S20: the last hit ends the task and completes the site, which then demands its input and releases
    // the workshop.
    REQUIRE_FALSE(supply.world.houseUnlocked(0, kWorkshop));
    supply.runUntil([&] { return supply.task() == nullptr; });
    const House& done = supply.siteHouse();
    CHECK(done.progress == (kSawmillWood + kSawmillStone) * 50);
    CHECK(done.buildState == BuildState::Done);
    CHECK(supply.supplied(0, 0));
    CHECK(done.inTransitDemand[1] == 0);
    CHECK(done.openDemand[1] == 0);
    CHECK(done.openDemand[0] + done.inTransitDemand[0] > 0);
    CHECK(supply.world.houseUnlocked(0, kWorkshop));
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(supply.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(supply.world));
}

TEST_CASE("Completing a site frees every builder hitting it and saves and loads (S2, S19, S20)",
          "[sim][build][save]") {
    using kr::sim::TileLock;
    Supply supply(kQuarry);
    supply.runUntil(
        [&] { return supply.supplied(kQuarryWood, kQuarryStone) && records(supply.world).empty(); });
    REQUIRE(supply.supplied(kQuarryWood, kQuarryStone));
    const EntityId<Unit> second =
        supply.world.insertUnit(kBuilder, 0, {14, 13}, kr::sim::Direction::N, kFedCondition);
    supply.hire();
    REQUIRE(supply.world.assignBuilder(supply.builder, supply.site));
    REQUIRE(supply.world.assignBuilder(second, supply.site));
    supply.runUntil([&] { return supply.siteHouse().buildState == BuildState::Done; });
    REQUIRE(supply.siteHouse().buildState == BuildState::Done);
    CHECK(supply.task() == nullptr);
    CHECK(std::holds_alternative<kr::sim::NoTask>(supply.world.units().get(second)->task));
    CHECK(supply.supplied(0, 0));
    for (std::int32_t y = 8; y <= 10; ++y) {
        for (std::int32_t x = 8; x <= 10; ++x) {
            CHECK(supply.lockAt(x, y) == TileLock::House);
        }
    }
    supply.runUntil([] { return false; }, 100);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(supply.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(supply.world));
}

TEST_CASE("Hand statistics equal a recount of houses and plans through plans, sites, completion and "
          "destruction, and load from a save (ST2)",
          "[sim][build][save]") {
    using kr::sim::HouseStats;
    Supply supply(kQuarry); // a mission store, and a quarry plan its builder dug into a Wood site
    World& world = supply.world;
    const auto stats = [&](std::uint8_t type) { return world.handStats(0).houses[type]; };
    bool recounted = true;
    const auto checkedUntil = [&](auto done) {
        supply.runUntil([&] {
            recounted = recounted && statsMatchRecount(world);
            return done();
        });
    };
    CHECK(statsMatchRecount(world));
    CHECK(stats(kStore) == HouseStats{.quantity = 1, .wip = 0, .open = 1});
    CHECK(stats(kQuarry) == HouseStats{.quantity = 0, .wip = 1, .open = 0});

    const EntityId<kr::sim::HousePlan> kept = world.placeHousePlan(0, kSawmill, 15, 10);
    REQUIRE_FALSE(kept.empty());
    REQUIRE_FALSE(world.placeHousePlan(0, kSawmill, 5, 17).empty());
    CHECK(stats(kSawmill).wip == 2);
    REQUIRE(world.removeHousePlan(0, {5, 17}));
    CHECK(stats(kSawmill).wip == 1);
    CHECK(statsMatchRecount(world));

    checkedUntil([&] { return supply.supplied(kQuarryWood, kQuarryStone) && records(world).empty(); });
    supply.hire();
    REQUIRE(world.assignBuilder(supply.builder, supply.site));
    checkedUntil([&] { return supply.siteHouse().buildState == BuildState::Done; });
    REQUIRE(supply.siteHouse().buildState == BuildState::Done);
    CHECK(stats(kQuarry) == HouseStats{.quantity = 1, .wip = 0, .open = 1});

    // The plan becoming a site leaves wip at 1 on every tick, with no dip.
    static_cast<void>(world.assignBuilder(supply.builder, kept));
    bool steady = true;
    checkedUntil([&] {
        steady = steady && stats(kSawmill).wip == 1;
        return !world.housePlans().isAlive(kept);
    });
    CHECK(steady);
    const EntityId<House> sawmill = world.houseAt({15, 10});
    REQUIRE_FALSE(sawmill.empty());
    REQUIRE(world.houses().get(sawmill)->buildState != BuildState::Done);
    CHECK(stats(kSawmill) == HouseStats{.quantity = 0, .wip = 1, .open = 0});

    // ST3: a death leaves the count at the death tick, while the corpse still lies there.
    const auto builderType = static_cast<std::size_t>(world.units().get(supply.builder)->type);
    const std::uint16_t builders = world.handStats(0).units[builderType].quantity;
    REQUIRE(builders > 0);
    world.kill(supply.builder, kr::sim::kNoHand);
    CHECK(world.handStats(0).units[builderType].quantity == builders - 1);
    CHECK(statsMatchRecount(world));

    world.destroyHouse(sawmill, kr::sim::kNoHand);
    CHECK(stats(kSawmill) == HouseStats{});
    REQUIRE(world.demolishHouse(0, supply.store));
    CHECK(stats(kStore) == HouseStats{});
    CHECK(stats(kQuarry) == HouseStats{.quantity = 1, .wip = 0, .open = 1});
    CHECK(statsMatchRecount(world));
    CHECK(recounted);

    world.tick(); // a save holds no house killed in the same tick
    CHECK(statsMatchRecount(world));
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(world), loaded) == kr::core::ReadError::None);
    CHECK(loaded.handStats(0) == world.handStats(0));
    CHECK(hashOfState(loaded) == hashOfState(world));
}

TEST_CASE("A builder on a site with no ware of its phase ends its task, and a delivery makes it a job again "
          "(S17)",
          "[sim][build]") {
    Supply supply;
    REQUIRE(supply.supplied(0, 0));
    supply.hire();
    REQUIRE(supply.world.assignBuilder(supply.builder, supply.site));
    supply.world.tick();
    CHECK(supply.task() == nullptr);
    CHECK(supply.siteHouse().progress == 0);
    // A8: the assignment pass leaves a dry site alone and gives it the builder once a ware is in.
    supply.runUntil([&] { return supply.siteHouse().wareIn[0] > 0 || supply.task() != nullptr; });
    CHECK(supply.siteHouse().wareIn[0] > 0);
    supply.runUntil([&] { return supply.task() != nullptr; }, 2);
    REQUIRE(supply.task() != nullptr);
    CHECK(supply.task()->site == supply.site);
    supply.runUntil([&] { return supply.siteHouse().progress > 0; });
    CHECK(supply.siteHouse().progress == 5);
}

namespace {

    // The builders whose task holds `site`: hitting or walking to a spot (A4, S18).
    [[nodiscard]] int buildersOn(const World& world, EntityId<House> site) {
        int count = 0;
        world.units().forEachAlive([&](EntityId<Unit>, const Unit& unit) {
            const auto* task = std::get_if<BuildTask>(&unit.task);
            count +=
                task != nullptr && task->site == site && task->phase >= kr::sim::BuildPhase::Approach ? 1 : 0;
        });
        return count;
    }

    [[nodiscard]] const BuildTask* taskOf(const World& world, EntityId<Unit> unit) {
        return std::get_if<BuildTask>(&world.units().get(unit)->task);
    }

}

TEST_CASE("The assignment pass gives a supplied site no more builders than its type's maxBuilders (A7, S18)",
          "[sim][build]") {
    Supply supply(kQuarry);
    supply.runUntil(
        [&] { return supply.supplied(kQuarryWood, kQuarryStone) && records(supply.world).empty(); });
    REQUIRE(supply.supplied(kQuarryWood, kQuarryStone));
    std::vector<EntityId<Unit>> builders;
    for (const std::int32_t x : {12, 13, 14}) {
        builders.push_back(
            supply.world.insertUnit(kBuilder, 0, {x, 13}, kr::sim::Direction::N, kFedCondition));
    }
    const auto hittingCount = [&] {
        return std::ranges::count_if(builders, [&](EntityId<Unit> id) {
            const BuildTask* task = taskOf(supply.world, id);
            return task != nullptr && task->phase == kr::sim::BuildPhase::Hit;
        });
    };
    supply.runUntil([&] { return hittingCount() == 2; });
    CHECK(hittingCount() == 2);
    CHECK(buildersOn(supply.world, supply.site) == 2);
    CHECK(std::ranges::count_if(builders,
                                [&](EntityId<Unit> id) { return taskOf(supply.world, id) == nullptr; }) == 1);
}

TEST_CASE("The assignment pass spreads builders over sites by +500 per builder already on one (A4)",
          "[sim][build]") {
    // Site A at (10, 10) is the quarry of Supply; site B at (14, 20) has its door (13, 21) on the road.
    Supply supply(kQuarry);
    const EntityId<Unit> digger =
        supply.world.insertUnit(kBuilder, 0, {13, 16}, kr::sim::Direction::N, kFedCondition);
    REQUIRE_FALSE(supply.world.placeHousePlan(0, kQuarry, 14, 20).empty());
    supply.runUntil([&] {
        return taskOf(supply.world, digger) != nullptr && !taskOf(supply.world, digger)->site.empty();
    });
    REQUIRE(taskOf(supply.world, digger) != nullptr);
    const EntityId<House> siteB = taskOf(supply.world, digger)->site;
    supply.runUntil([&] { return supply.world.houses().get(siteB)->buildState == BuildState::Wood; });
    REQUIRE(supply.world.houses().get(siteB)->buildState == BuildState::Wood);
    supply.world.kill(digger, kr::sim::kNoHand);
    const auto suppliedBoth = [&] {
        const House& b = *supply.world.houses().get(siteB);
        return supply.supplied(kQuarryWood, kQuarryStone) && b.wareIn[0] == kQuarryWood &&
               b.wareIn[1] == kQuarryStone && records(supply.world).empty();
    };
    supply.runUntil(suppliedBoth);
    REQUIRE(suppliedBoth());
    // Costs x 100 to A and B: from (12, 13) 382 and 782, from (11, 14) 441 and 723, so both prefer A, and
    // the second only takes B with A's +500 for the first.
    const EntityId<Unit> first =
        supply.world.insertUnit(kBuilder, 0, {12, 13}, kr::sim::Direction::N, kFedCondition);
    const EntityId<Unit> second =
        supply.world.insertUnit(kBuilder, 0, {11, 14}, kr::sim::Direction::N, kFedCondition);
    supply.runUntil(
        [&] { return taskOf(supply.world, first) != nullptr && taskOf(supply.world, second) != nullptr; }, 2);
    REQUIRE(taskOf(supply.world, first) != nullptr);
    REQUIRE(taskOf(supply.world, second) != nullptr);
    CHECK(buildersOn(supply.world, supply.site) == 1);
    CHECK(buildersOn(supply.world, siteB) == 1);
}

TEST_CASE(
    "A Fenced site whose digger gave up on an unreachable tile is resumed at its first undug tile (S5, S6)",
    "[sim][build]") {
    using kr::sim::TileLock;
    World world = makeWorld();
    const EntityId<Unit> builder =
        world.insertUnit(kBuilder, 0, {9, 13}, kr::sim::Direction::N, kFedCondition);
    REQUIRE_FALSE(world.placeHousePlan(0, kSplit, 10, 10).empty());
    const auto runUntil = [&](auto done) {
        for (int ticks = 0; !done() && ticks < 5000; ++ticks) {
            world.tick();
        }
    };
    runUntil([&] { return taskOf(world, builder) != nullptr && !taskOf(world, builder)->site.empty(); });
    REQUIRE(taskOf(world, builder) != nullptr);
    const EntityId<House> site = taskOf(world, builder)->site;
    // The ring goes in once the site is open, as the plan check would refuse the plan beside it.
    const EntityId<House> ring = world.insertBuiltHouse(kRing, 0, 9, 8);
    REQUIRE_FALSE(ring.empty());
    // Dig order (10, 10), (9, 10), (8, 7): the last is closed in, so the digger ends its task (S6).
    runUntil([&] { return taskOf(world, builder) == nullptr; });
    REQUIRE(taskOf(world, builder) == nullptr);
    REQUIRE(world.houses().get(site)->buildState == BuildState::Fenced);
    CHECK(world.terrain().lockAt(9, 10) == TileLock::Digged);
    CHECK(world.terrain().lockAt(8, 7) == TileLock::Fenced);
    world.destroyHouse(ring, kr::sim::kNoHand);
    // The digger stands on its Digged tile and still takes the job (gap 3).
    runUntil([&] { return taskOf(world, builder) != nullptr; });
    REQUIRE(taskOf(world, builder) != nullptr);
    CHECK(taskOf(world, builder)->site == site);
    CHECK(taskOf(world, builder)->phase == kr::sim::BuildPhase::Dig);
    CHECK(taskOf(world, builder)->tileIndex == 2);
    runUntil([&] { return world.houses().get(site)->buildState == BuildState::Wood; });
    CHECK(world.houses().get(site)->buildState == BuildState::Wood);
}

TEST_CASE(
    "A placed plan is built to Done by the assignment pass alone, and the same seed gives the same state "
    "(A3, S2, S20)",
    "[sim][build][determinism]") {
    const auto build = [] {
        World world = makeWorld();
        const EntityId<House> store = world.insertBuiltHouse(kStore, 0, 20, 20);
        for (const std::uint8_t ware : {kTrunk, kStone, kTimber}) {
            REQUIRE(world.addStoreWares(store, ware, kStocked));
        }
        REQUIRE_FALSE(world.insertUnit(kSerf, 0, {16, 21}, kr::sim::Direction::S, kFedCondition).empty());
        REQUIRE_FALSE(world.insertUnit(kBuilder, 0, {9, 13}, kr::sim::Direction::N, kFedCondition).empty());
        REQUIRE_FALSE(world.placeHousePlan(0, kSawmill, 10, 10).empty());
        const auto done = [&] {
            bool found = false;
            world.houses().forEachAlive([&](EntityId<House> id, const House& house) {
                found = found || (id != store && house.buildState == BuildState::Done);
            });
            return found;
        };
        int ticks = 0;
        for (; !done() && ticks < 20000; ++ticks) {
            world.tick();
        }
        REQUIRE(done());
        return std::pair{ticks, hashOfState(world)};
    };
    const auto first = build();
    CHECK(first == build());
}

namespace {

    // A finished sawmill at (10, 10) with `damage` and a free builder east of it. No type has a max HP, so
    // the damage never destroys the house.
    struct Repair {
        World world = makeWorld();
        EntityId<House> house;
        EntityId<Unit> builder;

        explicit Repair(std::uint16_t damage) {
            house = world.insertBuiltHouse(kSawmill, 0, 10, 10);
            world.damageHouse(house, damage, 1);
            builder = world.insertUnit(kBuilder, 0, {13, 13}, kr::sim::Direction::N, kFedCondition);
        }

        [[nodiscard]] const BuildTask* task() const {
            return std::get_if<BuildTask>(&world.units().get(builder)->task);
        }

        [[nodiscard]] const House& houseState() const { return *world.houses().get(house); }

        void setRepair(std::uint8_t hand, bool on) {
            world.enqueue(hand, kr::sim::SetRepair{.house = house, .on = on});
        }

        template <class Done> void runUntil(Done done, int limit = 5000) {
            for (int ticks = 0; !done() && ticks < limit; ++ticks) {
                world.tick();
            }
        }
    };

}

TEST_CASE("A damaged house with its repair flag on gets a builder that takes 5 damage per hit down to 0 and "
          "is then free (R1, R2)",
          "[sim][build]") {
    Repair repair(12);
    repair.setRepair(0, true);
    repair.runUntil([&] { return repair.task() != nullptr; });
    REQUIRE(repair.task() != nullptr);
    CHECK(repair.task()->repair);
    CHECK(repair.task()->site == repair.house);
    std::vector<std::int32_t> damages{repair.houseState().damage};
    repair.runUntil([&] {
        if (repair.houseState().damage != damages.back()) {
            damages.push_back(repair.houseState().damage);
        }
        return repair.task() == nullptr;
    });
    CHECK(damages == std::vector<std::int32_t>{12, 7, 2, 0});
    CHECK(repair.task() == nullptr);
    CHECK(repair.houseState().repair);
    // An undamaged house is no job, even with the flag on.
    repair.runUntil([] { return false; }, 100);
    CHECK(repair.task() == nullptr);
}

TEST_CASE("A damaged house gets no builder without its repair flag, and another hand cannot set it (R1, X1)",
          "[sim][build]") {
    Repair repair(12);
    repair.setRepair(1, true);
    repair.runUntil([] { return false; }, 300);
    CHECK_FALSE(repair.houseState().repair);
    CHECK(repair.task() == nullptr);
    CHECK(repair.houseState().damage == 12);
    CHECK_FALSE(repair.world.setRepair(1, repair.house, true));
}

TEST_CASE("Turning the repair flag off ends the repair at the builder's next step (R2)", "[sim][build]") {
    Repair repair(12);
    repair.setRepair(0, true);
    repair.runUntil(
        [&] { return repair.task() != nullptr && repair.task()->phase == kr::sim::BuildPhase::Hit; });
    REQUIRE(repair.task() != nullptr);
    repair.setRepair(0, false);
    repair.runUntil([&] { return repair.task() == nullptr; }, 13);
    CHECK(repair.task() == nullptr);
    CHECK(repair.houseState().damage > 0);
}

TEST_CASE("A save in the middle of a repair continues to the same state (R2)", "[sim][build][save]") {
    Repair repair(12);
    repair.setRepair(0, true);
    repair.runUntil([&] {
        return repair.task() != nullptr && repair.task()->phase == kr::sim::BuildPhase::Hit &&
               repair.task()->hitStage == 0 && repair.houseState().damage == 7;
    });
    REQUIRE(repair.task() != nullptr);
    REQUIRE(repair.task()->repair);
    World loaded = makeWorld();
    REQUIRE(kr::sim::loadWorld(kr::sim::saveWorld(repair.world), loaded) == kr::core::ReadError::None);
    CHECK(hashOfState(loaded) == hashOfState(repair.world));
    for (int i = 0; i < 300; ++i) {
        repair.world.tick();
        loaded.tick();
    }
    CHECK(hashOfState(loaded) == hashOfState(repair.world));
    CHECK(loaded.houses().get(repair.house)->damage == 0);
}
