#include "fog_setup.hpp"

#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/game/group_attack.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>
#include <optional>
#include <variant>
#include <vector>

using namespace kr::game;
using kr::sim::Direction;
using kr::sim::TilePos;

namespace {

    constexpr kr::sim::UnitType kMilitia{14}; // an id of assets_src/units/units.json
    constexpr kr::sim::UnitType kSerf{0};
    constexpr TilePos kHouseTile{8, 9};

    // Type 0: a wall of three tiles, x-2..x on row y of its position (x, y).
    kr::data::HouseTypeTable wallType() {
        kr::data::HouseTypeTable table;
        kr::data::HousePlan plan{};
        for (std::size_t column = 0; column < 3; ++column) {
            plan[3][column] = kr::data::HousePlanTile::House;
        }
        table.types.push_back(
            {.id = 0, .key = "wall", .scriptId = 0, .plan = plan, .mine = kr::data::MineKind::None});
        return table;
    }

    kr::sim::World makeWorld() {
        const auto types = kr::data::readUnitTypes(std::filesystem::path(KR_UNITS_ASSETS_DIR) / "units.json");
        REQUIRE(types.ok());
        const auto kinds = kr::data::readTerrainKinds(KR_TERRAIN_KINDS_PATH);
        REQUIRE(kinds.ok());
        kr::data::UnitDatFile dat;
        dat.records.resize(kr::data::kUnitDatRecordCount);
        for (kr::data::UnitDatRecord& record : dat.records) {
            record.stats.hitPoints = 5;
            record.stats.sight = 1; // the fog cases need a disc that covers a neighbouring tile
        }
        const std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
        return withMapExplored(kr::sim::World(kr::sim::Terrain(16, 16), 1, wallType(),
                                              kr::sim::makeUnitDefinitions(types.table, dat, {}),
                                              kr::sim::PassabilityRules(kinds.table, objects)));
    }

    // Hand 0's group is selected; hand 1 has a serf and a house, hand 0 a serf and a house of its own.
    struct Scene {
        kr::sim::World world = makeWorld();
        std::optional<GroupSelection> selection;
        kr::sim::EntityId<kr::sim::Unit> enemyUnit;
        kr::sim::EntityId<kr::sim::Unit> ownUnit;
        kr::sim::EntityId<kr::sim::House> enemyHouse;
        kr::sim::EntityId<kr::sim::House> ownHouse;

        Scene() {
            const std::vector<kr::sim::World::MemberPlacement> members{
                {.type = kMilitia, .tile = {2, 2}, .condition = 100}};
            const auto group = world.insertGroup(0, Direction::N, 1, members);
            REQUIRE_FALSE(group.empty());
            selection = GroupSelection{group, world.groups().get(group)->members[0]};
            enemyUnit = world.insertUnit(kSerf, 1, {6, 6}, Direction::S, 100);
            ownUnit = world.insertUnit(kSerf, 0, {4, 4}, Direction::S, 100);
            enemyHouse = world.insertBuiltHouse(0, 1, 9, 9);
            ownHouse = world.insertBuiltHouse(0, 0, 9, 3);
            REQUIRE_FALSE(enemyHouse.empty());
            REQUIRE_FALSE(ownHouse.empty());
        }

        [[nodiscard]] std::optional<kr::sim::Command> at(kr::sim::EntityId<kr::sim::Unit> unit,
                                                         TilePos tile) const {
            return attackTargetAt(world, 0, selection, unit, tile);
        }
    };

}

// ADR-0011 pkt 15, ADR-0010 pkt 8, 11: the right button over an enemy orders the attack; the same answer
// shows the Attack cursor.
TEST_CASE("attackTargetAt: an enemy unit under the pointer is attacked", "[game][ui]") {
    const Scene scene;
    const auto command = scene.at(scene.enemyUnit, {6, 6});
    REQUIRE(command.has_value());
    const auto* attack = std::get_if<kr::sim::OrderGroupAttackUnit>(&*command);
    REQUIRE(attack != nullptr);
    CHECK(attack->group == scene.selection->group);
    CHECK(attack->target == scene.enemyUnit);
}

TEST_CASE("attackTargetAt: an enemy house on the tile is attacked", "[game][ui]") {
    const Scene scene;
    const auto command = scene.at({}, kHouseTile);
    REQUIRE(command.has_value());
    const auto* attack = std::get_if<kr::sim::OrderGroupAttackHouse>(&*command);
    REQUIRE(attack != nullptr);
    CHECK(attack->group == scene.selection->group);
    CHECK(attack->house == scene.enemyHouse);
}

TEST_CASE("attackTargetAt: a unit comes before the house behind it", "[game][ui]") {
    const Scene scene;
    const auto command = scene.at(scene.enemyUnit, kHouseTile);
    REQUIRE(command.has_value());
    CHECK(std::holds_alternative<kr::sim::OrderGroupAttackUnit>(*command));
}

TEST_CASE("attackTargetAt: an own unit or house, or an empty tile, gives nothing", "[game][ui]") {
    const Scene scene;
    CHECK_FALSE(scene.at(scene.ownUnit, {4, 4}).has_value());
    CHECK_FALSE(scene.at({}, {8, 3}).has_value());
    CHECK_FALSE(scene.at({}, {12, 12}).has_value());
}

TEST_CASE("attackTargetAt: an ally is no target", "[game][ui]") {
    Scene scene;
    scene.world.setAlliance(0, 1, kr::sim::Alliance::Ally);
    CHECK_FALSE(scene.at(scene.enemyUnit, {6, 6}).has_value());
    CHECK_FALSE(scene.at({}, kHouseTile).has_value());
}

// The owner's deviation from Remake: a click on never-explored ground orders nothing, an enemy there
// included, as a walk there is refused.
TEST_CASE("attackTargetAt: nothing on a tile the hand has not explored", "[game][ui]") {
    Scene scene;
    scene.world.startFog(kr::sim::FogMode::Classic);
    REQUIRE_FALSE(scene.world.fog().isExplored(0, kHouseTile));
    REQUIRE_FALSE(scene.world.fog().isExplored(0, {6, 6}));
    CHECK_FALSE(scene.at({}, kHouseTile).has_value());
    CHECK_FALSE(scene.at(scene.enemyUnit, {6, 6}).has_value());
}

// A grey enemy house (explored, out of sight, remembered) takes the click as an attack on its record,
// never as a walk to it. Hand 0 sees it only through hand 2's warrior; once hand 2 stops sharing, the
// tile is grey and the record stays.
TEST_CASE("attackTargetAt: an enemy house in grey is attacked through its record", "[game][ui]") {
    Scene scene;
    const std::vector<kr::sim::World::MemberPlacement> members{
        {.type = kMilitia, .tile = {7, 8}, .condition = 100}};
    REQUIRE_FALSE(scene.world.insertGroup(2, Direction::N, 1, members).empty());
    scene.world.setAlliance(2, 0, kr::sim::Alliance::Ally);
    scene.world.startFog(kr::sim::FogMode::Dynamic);
    REQUIRE(scene.world.fog().isVisible(0, kHouseTile));
    scene.world.setAlliance(2, 0, kr::sim::Alliance::Enemy);
    REQUIRE(scene.world.fog().isExplored(0, kHouseTile));
    REQUIRE_FALSE(scene.world.fog().isVisible(0, kHouseTile));
    REQUIRE(scene.world.fog().seenHouseAt(0, kHouseTile, scene.world.houseTypes()) != nullptr);

    const auto command = scene.at({}, kHouseTile);
    REQUIRE(command.has_value());
    const auto* attack = std::get_if<kr::sim::OrderGroupAttackHouse>(&*command);
    REQUIRE(attack != nullptr);
    CHECK(attack->house == scene.enemyHouse);
}

TEST_CASE("attackTargetAt: nothing without a selected group of the hand", "[game][ui]") {
    Scene scene;
    CHECK_FALSE(attackTargetAt(scene.world, 0, std::nullopt, scene.enemyUnit, {6, 6}).has_value());
    CHECK_FALSE(attackTargetAt(scene.world, 1, scene.selection, scene.enemyUnit, {6, 6}).has_value());
}
