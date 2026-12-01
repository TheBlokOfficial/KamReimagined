#include <kr/data/house_types.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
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
        std::vector<data::HouseEconomy> economy(2);
        economy[kSmithy].worker = 2;
        economy[kSmithy].outputs = {0, 1};
        const std::array<data::MapElement, data::kMapElementCount> objects{};
        return sim::World(sim::Terrain(16, 16), 2, houses, std::move(definitions),
                          sim::PassabilityRules(kinds.table, objects), {}, std::move(economy));
    }

    data::WareTable makeWares() {
        data::WareTable table;
        for (std::uint8_t id = 0; id < 28; ++id) {
            table.types.push_back({.id = id, .key = "w", .nameText = 30, .icon = 351});
        }
        return table;
    }

}

// Drift guard: the view folds the queue by its own copy of the sim's rules, so a rule changed in World::apply
// without it shows a wrong panel for one tick. Both must end on the same values.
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

    const sim::House smithyView = *kr::game::pendingHouse(world, smithy);
    const sim::House storeView = *kr::game::pendingHouse(world, store);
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

TEST_CASE("housePanelModel: a queued ware block shows before the tick and a second click reads it",
          "[game][pending]") {
    sim::World world = makeWorld();
    const auto store = world.insertBuiltHouse(kStore, 0, 10, 8);
    REQUIRE_FALSE(store.empty());
    const data::LocalizedTexts texts(std::vector<data::TextLibrary>{data::parseLibx("31:Stone\n")});

    world.enqueue(0, sim::SetHouseAccept{.house = store, .ware = 3, .accept = false});
    auto model = kr::game::housePanelModel(world, store, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    REQUIRE(model->store.size() == 28);
    CHECK(model->store[3].notAccept);
    CHECK_FALSE(model->store[2].notAccept);
    CHECK_FALSE(world.houses().get(store)->notAccept[3]); // the sim has not run it yet

    // The click handler flips what the view shows: refused now, so the next command accepts again.
    const sim::House view = *kr::game::pendingHouse(world, store);
    world.enqueue(0, sim::SetHouseAccept{.house = store, .ware = 3, .accept = view.notAccept[3]});
    model = kr::game::housePanelModel(world, store, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    CHECK_FALSE(model->store[3].notAccept);
}
