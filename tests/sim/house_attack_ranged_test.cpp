// A ranged group's attack on a house (ADR-0011 pkt 13, combat.md E14 tests C64, C65, C67; research
// combat-house-attack.md §2.2).

#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/data/combat_rules.hpp>
#include <kr/data/house_types.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/command.hpp>
#include <kr/sim/house_cells.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::MemberOrder;
using kr::sim::MemberOrderTask;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr UnitType kMilitia{0};
    constexpr UnitType kBowman{1};
    constexpr UnitType kRogue{2};
    constexpr std::uint64_t kSeed = 7; // a fixed match seed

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

    // A 3 x 3 house of hand 1 at (12, 12): cells x 10..12, y 10..12. Militia, Bowman and Rogue with the
    // shipped combat.json values (combat.md E7, E14); the shooters outlive any melee strike, so a fight
    // next to them cannot end the attack by a death. movement.json as shipped: groups take orders.
    World makeWorld() {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.kind = kr::data::UnitKind::Warrior;
        type.id = 0;
        type.key = "militia";
        type.groupType = kr::data::UnitGroupType::Melee;
        definitions.types.types.push_back(type);
        type.groupType = kr::data::UnitGroupType::Ranged;
        type.id = 1;
        type.key = "bowman";
        definitions.types.types.push_back(type);
        type.id = 2;
        type.key = "rogue";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        kr::data::UnitStats militia;
        militia.hitPoints = 3;
        militia.attack = 35;
        militia.defence = 1;
        kr::data::UnitStats shooter = militia;
        shooter.hitPoints = 1000;
        definitions.stats = {militia, shooter, shooter};
        definitions.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}, {10, 14, 7, 9}};
        definitions.combat.detect.enemyCheckEvery = 6;
        kr::data::MeleeRules& melee = definitions.combat.melee;
        melee.strikeStep = 5;
        melee.pauseSteps = {0, 3, 6};
        melee.pauseRandom = 2;
        melee.hitRoll = 101;
        melee.damagePerHit = 1;
        melee.directionMultipliers = {1, 2, 3, 4, 5};
        melee.searchRange100 = 100;
        melee.diagonalSearchRange100 = 142;
        melee.keepRange100 = 142;
        melee.minRange100 = 50;
        melee.stormSearchRange100 = 142;
        definitions.combat.fight.afterFightStay = 50;
        definitions.combat.ranged.minRange100 = 400;
        definitions.combat.ranged.maxRange100 = 1099;
        definitions.combat.ranged.types = {
            {.unitType = 1, .aimMin = 6, .aimRandom = 6, .projectile = kr::data::ProjectileKind::Arrow},
            {.unitType = 2,
             .aimMin = 0,
             .aimRandom = 4,
             .firingStep = 15,
             .aimSoundStep = 2,
             .projectile = kr::data::ProjectileKind::SlingRock}};
        definitions.combat.houseAttack.rangedTooCloseStay = 20;
        definitions.combat.projectiles.predictDiagonal100 = 100;
        for (const std::size_t kind : {std::size_t{0}, std::size_t{2}}) {
            definitions.combat.projectiles.types[kind] = {.speed1e4 = 7500,
                                                          .speedJitter1e4 = 500,
                                                          .arcBase1e4 = 16000,
                                                          .arcRandom1e4 = 5000,
                                                          .jitter1e4 = 2600,
                                                          .houseJitter1e4 = 6000,
                                                          .predictJitter100 = 200};
        }
        kr::data::UnitCombatTraits traits;
        traits.workCount.fill(12);
        traits.dieCount.fill(4);
        definitions.combatTraits = {traits, traits, traits};
        const auto movement =
            kr::data::readMovementRules(std::string(KR_UNITS_ASSETS_DIR) + "/movement.json");
        REQUIRE(movement.ok());
        definitions.pathCost = movement.rules.pathCost;
        definitions.walk = movement.rules.walk;
        definitions.group = movement.rules.group;
        definitions.interaction = movement.rules.interaction;
        definitions.outOfTheWay = movement.rules.outOfTheWay;
        definitions.jam = movement.rules.jam;

        kr::data::HousePlan plan{};
        for (std::size_t row = 1; row < 4; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                plan[row][column] = kr::data::HousePlanTile::House;
            }
        }
        kr::data::HouseTypeTable houses;
        houses.types.push_back({.id = 0, .key = "house", .plan = plan});
        World world(kr::sim::Terrain(24, 24), kSeed, std::move(houses), std::move(definitions),
                    passabilityRules());
        REQUIRE_FALSE(world.insertBuiltHouse(0, 1, 12, 12).empty());
        return withMapExplored(std::move(world));
    }

    EntityId<kr::sim::Group> placeMember(World& world, std::uint8_t owner, TilePos tile, UnitType type) {
        const std::array members{
            World::MemberPlacement{.type = type, .tile = tile, .condition = kFedCondition}};
        const EntityId<kr::sim::Group> group = world.insertGroup(owner, Direction::S, 1, members);
        REQUIRE_FALSE(group.empty());
        return group;
    }

    EntityId<kr::sim::House> theHouse(const World& world) {
        return world.houseAt({11, 11});
    }

    void orderAttack(World& world, EntityId<kr::sim::Group> group) {
        kr::sim::OrderGroupAttackHouse order;
        order.group = group;
        order.house = theHouse(world);
        world.enqueue(0, order);
    }

    const Unit& unitAt(const World& world, EntityId<kr::sim::Group> group) {
        const Unit* unit = world.units().get(world.groups().get(group)->members.front());
        REQUIRE(unit != nullptr);
        return *unit;
    }

    const MemberOrderTask* attackOf(const Unit& unit) {
        const auto* order = std::get_if<MemberOrderTask>(&unit.task);
        return order != nullptr && order->current == MemberOrder::AttackHouse ? order : nullptr;
    }

    std::int64_t distance2ToHouse(const World& world, TilePos tile) {
        const kr::sim::House& house = *world.houses().get(theHouse(world));
        return kr::sim::nearestCellDistance2(
            tile, kr::sim::houseCells(world.houseTypes().types[house.type].plan, {house.x, house.y}));
    }

    // Ticks until the shooter's phase 1 has aimed; returns the tick and the aim's stay, max(D, 1).
    std::pair<std::uint32_t, std::uint16_t> aimOf(World& world, EntityId<kr::sim::Group> group) {
        for (int i = 0; i < 400; ++i) {
            world.tick();
            const MemberOrderTask* order = attackOf(unitAt(world, group));
            if (order != nullptr && order->houseAttackPhase == 2 &&
                order->houseAttackTick == world.tickCount()) {
                const auto& stay = std::get<kr::sim::StayAction>(unitAt(world, group).action);
                return {world.tickCount(), stay.ticksLeft};
            }
        }
        FAIL("the shooter never aimed at the house");
        return {};
    }

    std::uint32_t firstShotOf(World& world, EntityId<kr::sim::Group> group) {
        for (int i = 0; i < 100 && unitAt(world, group).lastShotTick == 0; ++i) {
            world.tick();
        }
        return unitAt(world, group).lastShotTick;
    }

}

// C64 (combat.md E14, combat-house-attack.md §2.2 table "Wystrzał po wejściu w fazę 1"): a bowman fires
// D + 1 ticks after phase 1 with D = 6..11, so 7..12; a rogue max(D, 1) + 15 with D = 0..3.
TEST_CASE("A ranged group in range of an enemy house shoots D + 1 ticks after it aims (C64)",
          "[sim][combat][house]") {
    World world = makeWorld();
    const EntityId<kr::sim::Group> bowman = placeMember(world, 0, {12, 3}, kBowman); // 7 tiles: in the band
    orderAttack(world, bowman);
    World rogueWorld = makeWorld();
    const EntityId<kr::sim::Group> rogue = placeMember(rogueWorld, 0, {9, 4}, kRogue); // 6 tiles
    orderAttack(rogueWorld, rogue);

    const auto [bowmanAim, bowmanDelay] = aimOf(world, bowman);
    CHECK(bowmanDelay >= 6);
    CHECK(bowmanDelay <= 11);
    const std::uint32_t bowmanShot = firstShotOf(world, bowman);
    REQUIRE(bowmanShot != 0);
    CHECK(bowmanShot - bowmanAim == bowmanDelay + 1U);
    CHECK(attackOf(unitAt(world, bowman)) != nullptr);

    const auto [rogueAim, rogueDelay] = aimOf(rogueWorld, rogue);
    CHECK(rogueDelay >= 1);
    CHECK(rogueDelay <= 3);
    const std::uint32_t rogueShot = firstShotOf(rogueWorld, rogue);
    REQUIRE(rogueShot != 0);
    CHECK(rogueShot - rogueAim == rogueDelay + 15U);
}

// C65 (combat-house-attack.md §2.2): a shooter 3 tiles from the house, under the band's 4 tiles, stays
// 20 ticks and ends its attack as in KaM Remake; nothing gives it again, so it never walks or shoots.
TEST_CASE("A shooter too close to the house stays and ends its attack (C65)", "[sim][combat][house]") {
    World world = makeWorld();
    const EntityId<kr::sim::Group> bowman = placeMember(world, 0, {12, 7}, kBowman);
    REQUIRE(distance2ToHouse(world, {12, 7}) == 9);
    orderAttack(world, bowman);

    bool walked = false;
    for (int i = 0; i < 400; ++i) {
        world.tick();
        walked = walked || std::holds_alternative<kr::sim::WalkAction>(unitAt(world, bowman).action);
    }
    const Unit& unit = unitAt(world, bowman);
    CHECK_FALSE(walked);
    CHECK(unit.lastShotTick == 0);
    CHECK(unit.tile == TilePos{12, 7});
    CHECK(attackOf(unit) == nullptr);
    CHECK(world.houses().get(theHouse(world))->damage == 0);
}

// C67 (combat.md E14 "Przerwanie": shooters ignore enemies): a warrior fighting the bowman and another in
// its shooting range keep it from neither its house attack nor its shots.
TEST_CASE("Bowmen attacking a house shoot on with enemies next to them (C67)", "[sim][combat][house]") {
    World world = makeWorld();
    const EntityId<kr::sim::Group> bowman = placeMember(world, 0, {12, 3}, kBowman);
    orderAttack(world, bowman);
    static_cast<void>(aimOf(world, bowman));
    const EntityId<kr::sim::Group> next = placeMember(world, 1, {13, 3}, kMilitia);
    placeMember(world, 1, {5, 3}, kMilitia); // 7 tiles west: in range of a shot

    std::uint32_t shots = 0;
    std::uint32_t lastShot = unitAt(world, bowman).lastShotTick;
    bool attacked = false;
    for (int i = 0; i < 300; ++i) {
        world.tick();
        const Unit& unit = unitAt(world, bowman);
        REQUIRE(attackOf(unit) != nullptr);
        REQUIRE_FALSE(std::holds_alternative<kr::sim::FightAction>(unit.action));
        if (unit.lastShotTick != lastShot) {
            lastShot = unit.lastShotTick;
            ++shots;
        }
        attacked = attacked || std::holds_alternative<kr::sim::FightAction>(unitAt(world, next).action);
    }
    CHECK(attacked);
    CHECK(shots >= 3);
}
