// Anchor tests from ADR-0011 point 18 not covered by the implementation slices: HP and regeneration (E10),
// death (E11) and the group in a fight (E12).
#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/data/combat_rules.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/group_combat.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::FightAction;
using kr::sim::Group;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitDied;
using kr::sim::UnitRemoved;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr UnitType kMilitia{0};
    constexpr UnitType kChampion{1};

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

    // Militia (3 HP, attack 35, defence 1) and champion (30 HP, attack 100, defence 10), the fight rules of
    // combat.md Â§5. `pace` is hitPoints.restorePace; `groupRules` loads movement.json so that groups walk.
    World makeWorld(std::uint16_t pace, bool groupRules = false) {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.kind = kr::data::UnitKind::Warrior;
        type.groupType = kr::data::UnitGroupType::Melee;
        type.key = "militia";
        definitions.types.types.push_back(type);
        type.id = 1;
        type.key = "champion";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        kr::data::UnitStats militia;
        militia.hitPoints = 3;
        militia.attack = 35;
        militia.defence = 1;
        kr::data::UnitStats champion = militia;
        champion.hitPoints = 30;
        champion.attack = 100;
        champion.defence = 10;
        definitions.stats = {militia, champion};
        definitions.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}};
        definitions.combat.hitPoints.restorePace = pace;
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
        kr::data::UnitCombatTraits traits;
        traits.workCount.fill(12);
        traits.dieCount.fill(4);
        definitions.combatTraits = {traits, traits};
        if (groupRules) {
            const auto movement =
                kr::data::readMovementRules(std::string(KR_UNITS_ASSETS_DIR) + "/movement.json");
            REQUIRE(movement.ok());
            definitions.pathCost = movement.rules.pathCost;
            definitions.walk = movement.rules.walk;
            definitions.group = movement.rules.group;
            definitions.interaction = movement.rules.interaction;
            definitions.outOfTheWay = movement.rules.outOfTheWay;
            definitions.jam = movement.rules.jam;
        }
        return withMapExplored(
            World(kr::sim::Terrain(16, 16), 7, {}, std::move(definitions), passabilityRules()));
    }

    EntityId<Group> placeGroup(World& world, std::uint8_t owner, UnitType type, std::uint8_t perRow,
                               const std::vector<TilePos>& tiles) {
        std::vector<World::MemberPlacement> members;
        for (const TilePos tile : tiles) {
            members.push_back({.type = type, .tile = tile, .condition = kFedCondition});
        }
        const EntityId<Group> id = world.insertGroup(owner, Direction::S, perRow, members);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    std::int16_t hitPointsOf(const World& world, EntityId<Unit> id) {
        return world.units().get(id)->hitPoints;
    }

    void tick(World& world, int count) {
        for (int i = 0; i < count; ++i) {
            world.tick();
        }
    }

}

// C44, F Â§7: a hit at full HP starts the phase; +1 HP at T+100 (a choice from 99-100) and T+200.
TEST_CASE("Regeneration gives one HP per restorePace ticks from the hit at full HP", "[sim][combat]") {
    World world = makeWorld(100);
    const EntityId<Unit> id = world.insertUnit(kMilitia, 0, {5, 5}, Direction::S, kFedCondition);
    tick(world, 5);
    world.hit(id, 2, 1);
    tick(world, 99);
    CHECK(hitPointsOf(world, id) == 1);
    tick(world, 2);
    CHECK(hitPointsOf(world, id) == 2);
    tick(world, 98);
    CHECK(hitPointsOf(world, id) == 2);
    tick(world, 2);
    CHECK(hitPointsOf(world, id) == 3);
}

// C45: a hit below full HP does not move the phase.
TEST_CASE("A hit below full HP does not move the regeneration phase", "[sim][combat]") {
    World world = makeWorld(100);
    const EntityId<Unit> id = world.insertUnit(kMilitia, 0, {5, 5}, Direction::S, kFedCondition);
    world.hit(id, 1, 1);
    tick(world, 50);
    world.hit(id, 1, 1);
    tick(world, 49);
    CHECK(hitPointsOf(world, id) == 1);
    tick(world, 2);
    CHECK(hitPointsOf(world, id) == 2); // not 1: the phase did not restart at the second hit
}

// E10: restorePace 0 switches regeneration off; C46: a corpse keeps 0 HP although its pace falls within its
// dying time.
TEST_CASE("Regeneration is off at pace 0 and never revives a corpse", "[sim][combat]") {
    World off = makeWorld(0);
    const EntityId<Unit> hurt = off.insertUnit(kMilitia, 0, {5, 5}, Direction::S, kFedCondition);
    off.hit(hurt, 2, 1);
    tick(off, 300);
    CHECK(hitPointsOf(off, hurt) == 1);

    World world = makeWorld(2);
    const EntityId<Unit> corpse = world.insertUnit(kMilitia, 0, {5, 5}, Direction::S, kFedCondition);
    world.tick();
    world.hit(corpse, 3, 1);
    int ticks = 0;
    while (world.units().get(corpse) != nullptr && ticks++ < 20) {
        CHECK(hitPointsOf(world, corpse) == 0);
        world.tick();
    }
    CHECK(world.units().get(corpse) == nullptr);
}

// C48: members leave the group in the tick of the kill and the row width follows; C49: the last one ends it.
TEST_CASE("A group shrinks with each death, its row width is cut and the last death ends it",
          "[sim][combat][group]") {
    World world = makeWorld(10);
    const EntityId<Group> id = placeGroup(world, 0, kMilitia, 4, {{3, 3}, {4, 3}, {5, 3}, {6, 3}});
    const std::vector<EntityId<Unit>> members = world.groups().get(id)->members;
    world.kill(members[3], 1);
    world.kill(members[1], 1);
    CHECK(world.groups().get(id)->members.size() == 2);
    CHECK(world.groups().get(id)->unitsPerRow == 2);
    world.kill(members[0], 1);
    world.kill(members[2], 1);
    world.tick();
    CHECK(world.groups().get(id) == nullptr);
}

// C47, C50 in both slot layouts of killer and victim: the corpse holds its tile until Count(Die) = 4 ticks
// after the kill, and the killer has left the fight with it by the next tick.
TEST_CASE("A corpse killed in a fight is removed Count(Die) ticks after the kill in any slot order",
          "[sim][combat]") {
    const bool championFirst = GENERATE(true, false);
    World world = makeWorld(0);
    if (championFirst) {
        placeGroup(world, 1, kChampion, 1, {{6, 5}});
    }
    const EntityId<Group> victimGroup = placeGroup(world, 0, kMilitia, 1, {{5, 5}});
    if (!championFirst) {
        placeGroup(world, 1, kChampion, 1, {{6, 5}});
    }
    const EntityId<Unit> victim = world.groups().get(victimGroup)->members[0];
    const EntityId<Unit> killer = world.unitAt({6, 5});
    TilePos tile{};
    int ticks = 0;
    bool died = false;
    while (!died && ticks++ < 600) {
        world.tick();
        for (const auto& event : world.lastEvents()) {
            const auto* death = std::get_if<UnitDied>(&event);
            if (death != nullptr && death->unit == victim) {
                died = true;
                tile = death->tile;
            }
        }
    }
    REQUIRE(died);
    world.tick();
    const Unit* fighter = world.units().get(killer);
    REQUIRE(fighter != nullptr);
    const auto* fight = std::get_if<FightAction>(&fighter->action);
    CHECK((fight == nullptr || fight->opponent != victim));
    for (int i = 2; i < 4; ++i) {
        world.tick();
        REQUIRE(world.unitAt(tile) == victim);
    }
    world.tick();
    CHECK(world.unitAt(tile).empty());
    bool removed = false;
    for (const auto& event : world.lastEvents()) {
        removed = removed || std::holds_alternative<UnitRemoved>(event);
    }
    CHECK(removed);
}

// C52, C57: when one member of a melee group is attacked the others get the attacker as their target at a
// check, within 5 ticks of the fight, and no check runs before bornTick + 5.
TEST_CASE("A group helps a member under attack at its next check", "[sim][combat][group]") {
    World world = makeWorld(10, true);
    placeGroup(world, 1, kChampion, 1, {{8, 5}});
    const EntityId<Group> id = placeGroup(world, 0, kMilitia, 3, {{7, 5}, {5, 9}, {4, 9}});
    const Group& group = *world.groups().get(id);
    const EntityId<Unit> attacker = world.unitAt({8, 5});
    const auto helping = [&](EntityId<Unit> helper) {
        const Unit* unit = world.units().get(helper);
        const auto* order = unit == nullptr ? nullptr : std::get_if<kr::sim::MemberOrderTask>(&unit->task);
        return order != nullptr && order->attackingUnit == attacker;
    };
    const EntityId<Unit> first = group.members[1];
    const EntityId<Unit> second = group.members[2];
    std::uint32_t fightFrom = 0;
    std::uint32_t helpedAt = 0;
    for (int i = 0; i < 60 && helpedAt == 0; ++i) {
        world.tick();
        if (fightFrom == 0 && kr::sim::groupInFight(world, group)) {
            fightFrom = world.tickCount();
        }
        if (helping(first) && helping(second)) {
            helpedAt = world.tickCount();
        }
    }
    REQUIRE(fightFrom != 0);
    REQUIRE(helpedAt != 0);
    CHECK(helpedAt >= group.bornTick + 5);
    CHECK(helpedAt <= fightFrom + 5);
}

// C53, S12: the dying attacker leaves the offenders at the next check and the group resumes its march.
TEST_CASE("A group resumes its interrupted march when its only attacker dies", "[sim][combat][group]") {
    World world = makeWorld(10, true);
    const EntityId<Group> id = placeGroup(world, 0, kMilitia, 3, {{3, 5}, {4, 5}, {5, 5}});
    placeGroup(world, 1, kChampion, 1, {{8, 6}});
    const EntityId<Unit> attacker = world.unitAt({8, 6});
    const TilePos target{13, 5};
    REQUIRE(world.orderGroupWalk(id, target, Direction::E, kr::sim::OrderSource::Player));
    for (int i = 0; i < 150 && !kr::sim::groupInFight(world, *world.groups().get(id)); ++i) {
        world.tick();
    }
    REQUIRE(kr::sim::groupInFight(world, *world.groups().get(id)));
    world.kill(attacker, 0);
    tick(world, 5);
    CHECK(world.groups().get(id)->offenders.empty());
    tick(world, 250);
    const Group& group = *world.groups().get(id);
    REQUIRE_FALSE(group.members.empty());
    const TilePos leader = world.units().get(group.members[0])->logicalTile();
    CHECK(std::abs(leader.x - target.x) <= 2);
    CHECK(std::abs(leader.y - target.y) <= 2);
}
