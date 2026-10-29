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

    kr::sim::World makeWorld() {
        const auto types = kr::data::readUnitTypes(std::filesystem::path(KR_UNITS_ASSETS_DIR) / "units.json");
        REQUIRE(types.ok());
        const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
        REQUIRE(kinds.ok());
        kr::data::UnitDatFile dat;
        dat.records.resize(kr::data::kUnitDatRecordCount);
        kr::sim::UnitDefinitions definitions = kr::sim::makeUnitDefinitions(types.table, dat, {});
        definitions.houseMaxHealth = {400};
        kr::data::HouseTypeTable houses;
        kr::data::HousePlan plan{};
        plan[3][2] = kr::data::HousePlanTile::House;
        houses.types.push_back({.id = 0, .key = "sawmill", .scriptId = 0, .plan = plan});
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return kr::sim::World(kr::sim::Terrain(16, 16), 1, houses, std::move(definitions),
                              kr::sim::PassabilityRules(kinds.table, objects));
    }

}

TEST_CASE("housePanelModel: name, owner and the health left of the maximum", "[game][house]") {
    kr::sim::World world = makeWorld();
    const auto house = world.insertBuiltHouse(0, 1, 8, 8);
    REQUIRE_FALSE(house.empty());
    world.damageHouse(house, 100, 0);
    const kr::data::LocalizedTexts texts(
        std::vector<kr::data::TextLibrary>{kr::data::parseLibx("0:Sawmill\n272:You\n1217:Classic AI %d\n")});

    const auto model = kr::game::housePanelModel(world, house, 0, texts, std::nullopt);
    REQUIRE(model);
    CHECK(model->name == "Sawmill");
    CHECK(model->ownerName == "Classic AI 2");
    CHECK(model->healthCaption == "300/400");
    CHECK_THAT(model->health, Catch::Matchers::WithinAbs(0.75, 1e-6));

    world.destroyHouse(house, 0);
    world.tick();
    CHECK_FALSE(kr::game::housePanelModel(world, house, 0, texts, std::nullopt));
}