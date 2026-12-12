#include "fog_setup.hpp"

#include <kr/data/house_types.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/data/ware_distribution.hpp>
#include <kr/game/house_panel.hpp>
#include <kr/game/pending_view.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>
#include <utility>
#include <vector>

namespace {

    using namespace kr;

    constexpr std::uint8_t kSmithy = 0;
    constexpr std::uint8_t kStore = 1;

    sim::World makeWorld() {
        const auto types = data::readUnitTypes(std::filesystem::path(KR_UNITS_ASSETS_DIR) / "units.json");
        REQUIRE(types.ok());
        const auto kinds = data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
        REQUIRE(kinds.ok());
        data::UnitDatFile dat;
        dat.records.resize(data::kUnitDatRecordCount);
        sim::UnitDefinitions definitions = sim::makeUnitDefinitions(types.table, dat, {});
        definitions.houseMaxHealth = {400, 400};
        data::HouseTypeTable houses;
        data::HousePlan plan{};
        plan[3][2] = data::HousePlanTile::House;
        houses.types.push_back(
            {.id = 0, .key = "smithy", .scriptId = 0, .plan = plan, .outputs = {"a", "b"}, .orders = true});
        houses.types.push_back(
            {.id = 1, .key = "store", .scriptId = 11, .plan = plan, .accepts = data::HouseAccepts::Any});
        houses.types.push_back(
            {.id = 2, .key = "barracks", .scriptId = 21, .plan = plan, .equips = {"militia", "axe_fighter"}});
        houses.types.push_back(
            {.id = 3, .key = "school", .scriptId = 13, .plan = plan, .trains = {"serf", "builder"}});
        std::vector<data::HouseEconomy> economy(4);
        economy[kSmithy].worker = 2;
        economy[kSmithy].outputs = {0, 1};
        data::WareDistribution distribution;
        distribution.rows.push_back(
            {.ware = "coal", .id = 6, .slots = {{.house = "smithy", .houseType = kSmithy, .initial = 3}}});
        const std::array<data::MapElement, data::kMapElementCount> objects{};
        return withMapExplored(sim::World(sim::Terrain(16, 16), 2, houses, std::move(definitions),
                                          sim::PassabilityRules(kinds.table, objects), {}, std::move(economy),
                                          {}, {}, {}, std::move(distribution)));
    }

    data::WareTable makeWares() {
        data::WareTable table;
        for (std::uint8_t id = 0; id < 28; ++id) {
            table.types.push_back({.id = id, .key = "w", .nameText = 30, .icon = 351});
        }
        return table;
    }

}

// Drift guard: the view folds the queue through World::applyToHouse and the sim's tick through World::apply,
// so a world-side step that changes a House field outside applyToHouse shows a wrong panel for one tick.
// Both must end on the same values.
TEST_CASE("pendingHouse: the folded queue equals the state the sim reaches", "[game][pending]") {
    sim::World world = makeWorld();
    const auto smithy = world.insertBuiltHouse(kSmithy, 0, 4, 8);
    const auto store = world.insertBuiltHouse(kStore, 0, 10, 8);
    REQUIRE_FALSE(smithy.empty());
    REQUIRE_FALSE(store.empty());

    world.enqueue(0, sim::SetRepair{smithy, true});
    world.enqueue(0, sim::SetWareOrder{smithy, 0, 5});
    world.enqueue(0, sim::SetWareOrder{smithy, 0, 10});
    world.enqueue(0, sim::SetWareOrder{smithy, 0, -3});
    world.enqueue(0, sim::SetWareOrder{smithy, 1, 2000}); // clamped to the same maximum as the sim's
    world.enqueue(0, sim::SetWareOrder{smithy, 9, 4});    // a slot past the outputs: dropped
    world.enqueue(0, sim::SetClosedForWorker{smithy});
    world.enqueue(0, sim::SetClosedForWorker{smithy});
    world.enqueue(0, sim::SetClosedForWorker{smithy}); // a toggle three times: closed
    world.enqueue(0, sim::SetHouseAccept{.house = store, .ware = 3, .accept = false});
    world.enqueue(0, sim::SetHouseAccept{.house = store, .ware = 4, .accept = false});
    world.enqueue(0, sim::SetHouseAccept{.house = store, .ware = 4, .accept = true}); // the last one wins
    world.enqueue(0, sim::SetHouseTakeOut{.house = store, .ware = 5, .allow = false});
    world.enqueue(0, sim::SetHouseTakeOut{.house = store, .ware = 6, .allow = false, .all = true});
    world.enqueue(0, sim::SetDeliveryMode{store, sim::DeliveryMode::TakeOut});
    world.enqueue(1, sim::SetRepair{store, true}); // another hand's: dropped

    const sim::House smithyView = *kr::game::pendingHouse(world, world.pendingCommands(), smithy);
    const sim::House storeView = *kr::game::pendingHouse(world, world.pendingCommands(), store);
    world.tick();
    const sim::House& smithyAfter = *world.houses().get(smithy);
    const sim::House& storeAfter = *world.houses().get(store);

    CHECK(smithyView.repair == smithyAfter.repair);
    CHECK(smithyView.closedForWorker == smithyAfter.closedForWorker);
    CHECK(smithyView.order == smithyAfter.order);
    CHECK(smithyAfter.order[0] == 12);
    CHECK(smithyAfter.order[1] == sim::kMaxWareOrder);
    CHECK(storeView.notAccept == storeAfter.notAccept);
    CHECK(storeView.notTakeOut == storeAfter.notTakeOut);
    CHECK(storeView.pendingMode == storeAfter.pendingMode);
    CHECK(storeView.repair == storeAfter.repair);
    CHECK(storeAfter.notAccept[3]);
    CHECK_FALSE(storeAfter.notAccept[4]);
}

TEST_CASE("pendingHouse: a queued rally point shows before the tick, an unreachable one is skipped",
          "[game][pending]") {
    sim::World world = makeWorld();
    const auto barracks = world.insertBuiltHouse(2, 0, 4, 8);
    REQUIRE_FALSE(barracks.empty());
    const sim::TilePos tile{.x = 8, .y = 12};
    REQUIRE(world.canSetRallyPoint(barracks, tile));

    world.enqueue(0, sim::SetRallyPoint{barracks, tile});
    world.enqueue(0, sim::SetRallyPoint{barracks, sim::TilePos{.x = 40, .y = 40}}); // off the map: dropped
    world.enqueue(1, sim::SetRallyPoint{barracks, sim::TilePos{.x = 9, .y = 12}});  // another hand's: dropped
    const sim::House view = *kr::game::pendingHouse(world, world.pendingCommands(), barracks);
    CHECK(view.rallyPoint == tile);
    CHECK_FALSE(world.houses().get(barracks)->rallyPoint); // the sim has not run it yet

    world.tick();
    CHECK(world.houses().get(barracks)->rallyPoint == view.rallyPoint);
}

TEST_CASE("pendingUnitChoice: a queued choice shows before the tick, one off the list is skipped",
          "[game][pending]") {
    sim::World world = makeWorld();
    const auto axeFighter = static_cast<sim::UnitType>(15);
    const auto builder = static_cast<sim::UnitType>(9);
    REQUIRE(world.unitChoice(0, sim::UnitChooser::Barracks) != axeFighter);

    world.enqueue(0, sim::SetUnitChoice{.building = sim::UnitChooser::Barracks, .unitType = axeFighter});
    world.enqueue(0,
                  sim::SetUnitChoice{.building = sim::UnitChooser::Barracks, .unitType = builder}); // dropped
    world.enqueue(0, sim::SetUnitChoice{.building = sim::UnitChooser::School, .unitType = builder});
    CHECK(kr::game::pendingUnitChoice(world, world.pendingCommands(), 0, sim::UnitChooser::Barracks) ==
          axeFighter);
    CHECK(kr::game::pendingUnitChoice(world, world.pendingCommands(), 0, sim::UnitChooser::School) ==
          builder);
    CHECK(kr::game::pendingUnitChoice(world, world.pendingCommands(), 1, sim::UnitChooser::Barracks) ==
          world.unitChoice(1, sim::UnitChooser::Barracks)); // another hand's queue is not this one's

    world.tick();
    CHECK(world.unitChoice(0, sim::UnitChooser::Barracks) == axeFighter);
    CHECK(world.unitChoice(0, sim::UnitChooser::School) == builder);
}

TEST_CASE("pendingWareDistribution: the last queued value shows before the tick, an invalid one is skipped",
          "[game][pending]") {
    sim::World world = makeWorld();
    REQUIRE(world.wareDistribution(0, 0, 0) == 3);

    world.enqueue(0, sim::SetWareDistribution{.ware = 0, .house = 0, .value = 1});
    world.enqueue(0, sim::SetWareDistribution{.ware = 0, .house = 0, .value = 4});
    world.enqueue(0,
                  sim::SetWareDistribution{.ware = 0, .house = 0, .value = 9}); // above the maximum: dropped
    world.enqueue(1, sim::SetWareDistribution{.ware = 0, .house = 0, .value = 0});
    CHECK(kr::game::pendingWareDistribution(world, world.pendingCommands(), 0, 0, 0) == 4);
    CHECK(kr::game::pendingWareDistribution(world, world.pendingCommands(), 1, 0, 0) == 0);
    CHECK(world.wareDistribution(0, 0, 0) == 3); // the sim has not run it yet

    world.tick();
    CHECK(world.wareDistribution(0, 0, 0) == 4);
    CHECK(world.wareDistribution(1, 0, 0) == 0);
}

TEST_CASE("housePanelModel: a queued ware block shows before the tick and a second click reads it",
          "[game][pending]") {
    sim::World world = makeWorld();
    const auto store = world.insertBuiltHouse(kStore, 0, 10, 8);
    REQUIRE_FALSE(store.empty());
    const data::LocalizedTexts texts(std::vector<data::TextLibrary>{data::parseLibx("31:Stone\n")});

    world.enqueue(0, sim::SetHouseAccept{.house = store, .ware = 3, .accept = false});
    auto model =
        kr::game::housePanelModel(world, world.pendingCommands(), store, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    REQUIRE(model->store.size() == 28);
    CHECK(model->store[3].notAccept);
    CHECK_FALSE(model->store[2].notAccept);
    CHECK_FALSE(world.houses().get(store)->notAccept[3]); // the sim has not run it yet

    // The click handler flips what the view shows: refused now, so the next command accepts again.
    const sim::House view = *kr::game::pendingHouse(world, world.pendingCommands(), store);
    world.enqueue(0, sim::SetHouseAccept{.house = store, .ware = 3, .accept = view.notAccept[3]});
    model =
        kr::game::housePanelModel(world, world.pendingCommands(), store, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    CHECK_FALSE(model->store[3].notAccept);
}

// IG1c: the placement query reads the queue, so a plan placed in the same pause or lockstep delay blocks a
// second one the way a real plan does.
TEST_CASE("PendingPlans: a queued house plan blocks a second plan on its tiles, a queued removal frees them",
          "[game][pending]") {
    sim::World world = makeWorld();
    const sim::PlaceHousePlan place{.type = kSmithy, .x = 8, .y = 8};
    const auto valid = [&world](const kr::game::PendingPlans& plans) {
        return sim::checkHousePlan(world, plans, 0, kSmithy, 8, 8).valid;
    };
    REQUIRE(valid(kr::game::PendingPlans(world, world.pendingCommands())));

    world.enqueue(0, place);
    const kr::game::PendingPlans queued(world, world.pendingCommands());
    CHECK_FALSE(valid(queued));
    REQUIRE(queued.addedHouses().size() == 1);
    CHECK(queued.addedHouses()[0].x == 8);
    CHECK(queued.plansAt({8, 8}).size() == 1);

    // The sim then agrees: the same command is rejected on the real plan, and the ghost is gone from the
    // view.
    world.tick();
    REQUIRE(world.housePlans().size() == 1);
    const kr::game::PendingPlans real(world, world.pendingCommands());
    CHECK_FALSE(valid(real));
    CHECK(real.addedHouses().empty());

    world.enqueue(0, sim::RemoveHousePlan{.tile = {8, 8}});
    const kr::game::PendingPlans removing(world, world.pendingCommands());
    CHECK(valid(removing));
    CHECK(removing.removedHouses().size() == 1);
    CHECK(removing.plansAt({8, 8}).empty());
}

TEST_CASE("PendingPlans: a queued place and remove cancel, a plan the sim would refuse leaves no ghost",
          "[game][pending]") {
    sim::World world = makeWorld();
    world.enqueue(0, sim::PlaceHousePlan{.type = kSmithy, .x = 8, .y = 8});
    world.enqueue(0, sim::PlaceHousePlan{.type = kSmithy, .x = 8, .y = 8}); // refused: the tile is planned
    world.enqueue(1, sim::RemoveHousePlan{.tile = {8, 8}}); // another hand's: nothing to remove
    CHECK(kr::game::PendingPlans(world, world.pendingCommands()).addedHouses().size() == 1);

    world.enqueue(0, sim::RemoveHousePlan{.tile = {8, 8}});
    const kr::game::PendingPlans plans(world, world.pendingCommands());
    CHECK(plans.addedHouses().empty());
    CHECK(plans.plansAt({8, 8}).empty());
}

// The views read the span they are given, not the world's queue: a command held outside the world (not yet
// sealed into a tick) still shows.
TEST_CASE("pending views: a command only in the extra queue span is folded", "[game][pending]") {
    sim::World world = makeWorld();
    const auto store = world.insertBuiltHouse(kStore, 0, 10, 8);
    REQUIRE_FALSE(store.empty());

    std::vector<sim::IssuedCommand> queue(world.pendingCommands().begin(), world.pendingCommands().end());
    queue.push_back({.hand = 0, .command = sim::SetHouseAccept{.house = store, .ware = 3, .accept = false}});
    queue.push_back({.hand = 0, .command = sim::PlaceHousePlan{.type = kSmithy, .x = 8, .y = 8}});

    CHECK(kr::game::pendingHouse(world, queue, store)->notAccept[3]);
    CHECK_FALSE(kr::game::pendingHouse(world, world.pendingCommands(), store)->notAccept[3]);

    const kr::game::PendingPlans plans(world, queue);
    CHECK(plans.addedHouses().size() == 1);
    CHECK(plans.plansAt({8, 8}).size() == 1);
    CHECK(kr::game::PendingPlans(world, world.pendingCommands()).addedHouses().empty());
}