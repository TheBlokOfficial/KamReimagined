// The house page's model (docs/research/kam-remake/combat-ui-hp-owner.md 2-3): the name by script id, the
// owner's name and the health left as a fraction and as "cur/max".

#include <kr/data/house_types.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/localized_texts.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/house_panel.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <filesystem>
#include <utility>
#include <vector>

namespace {

    constexpr std::uint8_t kTrunk = 0;
    constexpr std::uint8_t kTimber = 2;

    kr::sim::World makeWorld() {
        const auto types = kr::data::readUnitTypes(std::filesystem::path(KR_UNITS_ASSETS_DIR) / "units.json");
        REQUIRE(types.ok());
        const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
        REQUIRE(kinds.ok());
        kr::data::UnitDatFile dat;
        dat.records.resize(kr::data::kUnitDatRecordCount);
        kr::sim::UnitDefinitions definitions = kr::sim::makeUnitDefinitions(types.table, dat, {});
        definitions.houseMaxHealth = {400, 400, 400, 400, 400};
        kr::data::HouseTypeTable houses;
        kr::data::HousePlan plan{};
        plan[3][2] = kr::data::HousePlanTile::House;
        houses.types.push_back({.id = 0, .key = "sawmill", .scriptId = 0, .plan = plan});
        houses.types.push_back(
            {.id = 1, .key = "store", .scriptId = 11, .plan = plan, .accepts = kr::data::HouseAccepts::Any});
        houses.types.push_back(
            {.id = 2, .key = "smithy", .scriptId = 0, .plan = plan, .orders = true}); // outputs in slots 0, 1
        houses.types.push_back({.id = 3,
                                .key = "barracks",
                                .scriptId = 0,
                                .plan = plan,
                                .accepts = kr::data::HouseAccepts::Arms,
                                .equips = {"militia"}});
        houses.types.push_back({.id = 4, .key = "marketplace", .scriptId = 0, .plan = plan, .market = true});
        std::vector<kr::data::HouseEconomy> economy(5);
        economy[3].resident = 13; // the recruit: the barracks has no worker post
        economy[2].resProduction = 1;
        economy[2].outputs = {kTrunk, kTimber};
        economy[2].recipes = {{{kTimber, 2}}, {{3, 1}, {4, 1}}};
        economy[0].worker = 2; // a unit type id
        economy[0].resProduction = 2;
        economy[0].cost = {.wood = 3, .stone = 2};
        economy[0].inputs = {kTrunk};
        economy[0].outputs = {kTimber};
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return kr::sim::World(kr::sim::Terrain(16, 16), 1, houses, std::move(definitions),
                              kr::sim::PassabilityRules(kinds.table, objects), {}, std::move(economy));
    }

    kr::data::WareTable makeWares() {
        kr::data::WareTable table;
        for (std::uint8_t id = 0; id < 28; ++id) {
            table.types.push_back({.id = id,
                                   .key = "w",
                                   .nameText = static_cast<std::uint16_t>(30 + id),
                                   .icon = static_cast<std::uint16_t>(351 + id)});
        }
        return table;
    }

    kr::sim::House& mutableHouse(kr::sim::World& world, kr::sim::EntityId<kr::sim::House> id) {
        return const_cast<kr::sim::House&>(*world.houses().get(id));
    }

}

TEST_CASE("housePanelModel: name, owner and the health left of the maximum", "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(0, 1, 8, 8);
    REQUIRE_FALSE(house.empty());
    world.damageHouse(house, 100, 0);
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("0:Sawmill\n272:You\n1217:Classic AI %d\n")});

    const auto model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    CHECK(model->name == "Sawmill");
    CHECK(model->ownerName == "Classic AI 2");
    CHECK(model->healthCaption == "300/400");
    // A foreign complete house keeps its buttons, dimmed.
    CHECK(model->repair);
    CHECK_FALSE(model->repairEnabled);
    CHECK(model->delivery);
    CHECK_FALSE(model->deliveryEnabled);
    CHECK_THAT(model->health, Catch::Matchers::WithinAbs(0.75, 1e-6));

    world.destroyHouse(house, 0);
    world.tick();
    CHECK_FALSE(kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt,
                                          makeWares()));
}
TEST_CASE("housePanelModel: a sawmill's worker and ware rows", "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(0, 0, 8, 8);
    REQUIRE_FALSE(house.empty());
    kr::sim::House& sawmill = mutableHouse(world, house);
    sawmill.wareIn[0] = 3;
    sawmill.wareOut[0] = 7; // more than the 5 icons a row can show
    const kr::data::LocalizedTexts texts(std::vector<kr::data::TextLibrary>{
        kr::data::parseLibx("30:Trunk\n32:Timber\n137:Needs:\n140:Delivers\n")});

    auto model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    CHECK(model->workerIcon == 141 + 2);
    CHECK_FALSE(model->hasWorker);
    REQUIRE(model->lines.size() == 4);
    CHECK(model->lines[0].caption);
    CHECK(model->lines[0].text == "Needs:");
    CHECK(model->lines[1].text == "Trunk");
    CHECK(model->lines[1].icon == 351);
    CHECK(model->lines[1].count == 3);
    CHECK(model->lines[2].text == "Delivers(x2):");
    CHECK(model->lines[3].icon == 351 + 2);
    CHECK(model->lines[3].count == 7);
    CHECK(model->store.empty());

    sawmill.worker = kr::sim::EntityId<kr::sim::Unit>{1, 1};
    model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares());
    CHECK(model->hasWorker);
}

TEST_CASE("housePanelModel: a barracks shows its recruit in the top slot and on the recruit cell",
          "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(3, 0, 8, 8);
    REQUIRE_FALSE(house.empty());
    const kr::data::LocalizedTexts texts(std::vector<kr::data::TextLibrary>{kr::data::parseLibx("")});

    const auto model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    CHECK(model->workerIcon == 141 + 13);
    CHECK_FALSE(model->closedForWorker);
    REQUIRE(model->barracks);
    CHECK(model->barracks->recruitIcon == 141 + 13);
    CHECK(model->barracks->recruitCounter == "-");
}

TEST_CASE("housePanelModel: the exhaustion label follows the house's reason", "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(0, 0, 8, 8);
    REQUIRE_FALSE(house.empty());
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("178:No trees\n355:Too far\n")});

    CHECK(
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares())
            ->exhaustedText.empty());
    mutableHouse(world, house).exhausted = kr::sim::HouseExhaustion::NoTrees;
    CHECK(
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares())
            ->exhaustedText == "No trees");
    mutableHouse(world, house).exhausted = kr::sim::HouseExhaustion::FishTooFar;
    CHECK(
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares())
            ->exhaustedText == "Too far");
}

TEST_CASE("housePanelModel: an order house of the local hand shows order rows, a foreign one not",
          "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(2, 0, 8, 8);
    REQUIRE_FALSE(house.empty());
    kr::sim::House& smithy = mutableHouse(world, house);
    smithy.order = {5, 40, 0, 0};
    smithy.wareOut[1] = 2;
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("30:Trunk\n32:Timber\n140:Delivers\n")});

    auto model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    CHECK(model->lines.size() == 1); // only the caption: the rows are the order rows
    CHECK(model->orderLine == 1);
    CHECK(model->orders[0].visible);
    CHECK(model->orders[0].order == 5);
    CHECK(model->orders[1].order == 40);
    CHECK(model->orders[1].count == 2);
    CHECK(model->orders[1].title == "Timber");
    CHECK_FALSE(model->orders[2].visible);

    model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 1, texts, std::nullopt, makeWares());
    REQUIRE(model);
    CHECK(model->lines.size() == 3);
    CHECK_FALSE(model->orders[0].visible);
    CHECK(model->costsCaption.empty());
    CHECK_FALSE(model->costs[0].visible);
}

TEST_CASE("housePanelModel: the cost rows expand a recipe by count, only for the local hand",
          "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(2, 0, 8, 8);
    REQUIRE_FALSE(house.empty());
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("32:Timber\n154:Cost:\n")});

    auto model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    CHECK(model->costsCaption == "Cost:");
    CHECK(model->costs[0].icons == std::array<std::int32_t, 2>{351 + kTimber, 351 + kTimber}); // count 2
    CHECK(model->costs[1].icons == std::array<std::int32_t, 2>{351 + 3, 351 + 4});
    CHECK_FALSE(model->costs[2].visible); // no recipe

    model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 1, texts, std::nullopt, makeWares());
    REQUIRE(model);
    CHECK(model->costsCaption.empty());
    CHECK_FALSE(model->costs[0].visible);
}

TEST_CASE("housePanelModel: a store shows 28 counters", "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(1, 0, 8, 8);
    REQUIRE_FALSE(house.empty());
    kr::sim::House& store = mutableHouse(world, house);
    store.stock[1] = 9999;
    store.stock[3] = 10123;
    store.stock[27] = 65000;
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("31:Stone\n")});

    const auto model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    REQUIRE(model->store.size() == 28);
    CHECK(model->store[0].counter == "-");
    CHECK(model->store[0].hint.empty());
    CHECK(model->store[1].counter == "9999");
    CHECK(model->store[1].hint == "9999 Stone");
    CHECK(model->store[1].icon == 352);
    CHECK(model->store[3].counter == "10k");
    CHECK(model->store[27].counter == "65k");
    CHECK(model->lines.empty());
}

TEST_CASE("housePanelModel: the market's cells use the K form, its slots the full number", "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(4, 0, 8, 8);
    REQUIRE_FALSE(house.empty());
    kr::sim::House& market = mutableHouse(world, house);
    market.stock[1] = 1200;
    market.marketFrom = 1;
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("31:Stone\n")});

    const auto model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    REQUIRE(model->market.has_value());
    CHECK(model->market->cells[1].counter == "1k");
    CHECK(model->market->fromCounter == "1200");
    CHECK(model->market->toCounter == "-"); // no ware chosen
}

TEST_CASE("siteDelivered: wood phase, stone phase and a fenced site", "[game][house]") {
    using kr::sim::BuildState;
    const kr::data::HouseBuildCost cost{.wood = 3, .stone = 2};
    kr::sim::House site;
    site.buildState = BuildState::Fenced;
    site.wareIn[0] = 2;
    site.wareIn[1] = 1;
    auto delivered = kr::game::siteDelivered(site, cost);
    CHECK(delivered.wood == 2);
    CHECK(delivered.stone == 1);

    site.buildState = BuildState::Wood; // 55: one ware built in and a second one's band started
    site.progress = 55;
    delivered = kr::game::siteDelivered(site, cost);
    CHECK(delivered.wood == 4);
    CHECK(delivered.stone == 1);

    site.buildState = BuildState::Stone; // the wood cost is just built in
    site.progress = 150;
    site.wareIn[1] = 2;
    delivered = kr::game::siteDelivered(site, cost);
    CHECK(delivered.wood == 3);
    CHECK(delivered.stone == 2);

    site.progress = 175; // a stone band started: its ware has left wareIn
    site.wareIn[1] = 1;
    delivered = kr::game::siteDelivered(site, cost);
    CHECK(delivered.wood == 3);
    CHECK(delivered.stone == 2);
}

TEST_CASE("housePanelModel: a construction site gets the site page only", "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(0, 0, 8, 8);
    REQUIRE_FALSE(house.empty());
    kr::sim::House& site = mutableHouse(world, house);
    site.buildState = kr::sim::BuildState::Wood;
    site.progress = 100;
    site.wareIn[0] = 1;
    const kr::data::LocalizedTexts texts(std::vector<kr::data::TextLibrary>{
        kr::data::parseLibx("137:Needs:\n141:House under construction\n")});

    const auto model =
        kr::game::housePanelModel(world, world.pendingCommands(), house, 0, texts, std::nullopt, makeWares());
    REQUIRE(model);
    REQUIRE(model->site);
    CHECK(model->site->label == "House under construction");
    CHECK(model->site->wood == "3/3");
    CHECK(model->site->stone == "0/2");
    CHECK(model->healthCaption == "100/400");
    CHECK(model->lines.empty());
    CHECK(model->store.empty());
}