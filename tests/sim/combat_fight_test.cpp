#include "archive_helpers.hpp"
#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/data/combat_rules.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/combat_fight.hpp>
#include <kr/sim/player_view.hpp>
#include <kr/sim/world.hpp>
#include <kr/sim/world_event.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::FightAction;
using kr::sim::MeleeStrike;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::World;
using kr::sim::test::hashOfState;
using kr::sim::test::loadState;
using kr::sim::test::saveState;

namespace {

    constexpr UnitType kMilitia{0};
    constexpr UnitType kChampion{1};
    constexpr UnitType kBowman{2};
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

    // The shipped combat.json melee section (combat.md §5) and Militia's unit.dat attack 35, defence 1.
    kr::data::MeleeRules meleeRules() {
        kr::data::MeleeRules melee;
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
        return melee;
    }

    kr::data::UnitStats militiaStats(std::int16_t defence = 1) {
        kr::data::UnitStats stats;
        stats.hitPoints = 3;
        stats.attack = 35;
        stats.defence = defence;
        return stats;
    }

    // Count(Work) 12 in every direction, as for every melee type in unit.dat (session 2026-10-24). The
    // champion, a melee type that hits every strike and is hardly ever hit, outlives two militia. With
    // `groupRules`, movement.json as shipped: groups check for a fight and members walk. The fog is
    // unstarted.
    World makeBareWorld(bool groupRules = false) {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.id = 0;
        type.key = "militia";
        type.kind = kr::data::UnitKind::Warrior;
        type.groupType = kr::data::UnitGroupType::Melee;
        definitions.types.types.push_back(type);
        type.id = 1;
        type.key = "champion";
        definitions.types.types.push_back(type);
        type.id = 2;
        type.key = "bowman";
        type.groupType = kr::data::UnitGroupType::Ranged;
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        kr::data::UnitStats champion = militiaStats(10);
        champion.hitPoints = 30;
        champion.attack = 100;
        definitions.stats = {militiaStats(), champion, militiaStats()};
        definitions.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}, {10, 14, 7, 9}};
        definitions.combat.detect.enemyCheckEvery = 6;
        definitions.combat.melee = meleeRules();
        definitions.combat.fight.afterFightStay = 50;
        // The shipped Bowman and arrow (combat.md E7, combat-projectiles.md §1): aim 6 + below(6), range
        // 4..10.99, speed 0.75 +- 0.05.
        definitions.combat.ranged.minRange100 = 400;
        definitions.combat.ranged.maxRange100 = 1099;
        definitions.combat.ranged.types = {{.unitType = 2, .aimMin = 6, .aimRandom = 6}};
        definitions.combat.projectiles.predictDiagonal100 = 100;
        definitions.combat.projectiles.types[0] = {.speed1e4 = 7500,
                                                   .speedJitter1e4 = 500,
                                                   .arcBase1e4 = 16000,
                                                   .arcRandom1e4 = 5000,
                                                   .jitter1e4 = 2600,
                                                   .houseJitter1e4 = 6000,
                                                   .predictJitter100 = 200};
        kr::data::UnitCombatTraits traits;
        traits.workCount.fill(12);
        traits.dieCount.fill(4);
        definitions.combatTraits = {traits, traits, traits};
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
        return World(kr::sim::Terrain(16, 16), kSeed, {}, std::move(definitions), passabilityRules());
    }

    World makeWorld(bool groupRules = false) {
        return withMapExplored(makeBareWorld(groupRules));
    }

    void placeMember(World& world, std::uint8_t owner, TilePos tile, UnitType type = kMilitia) {
        const std::array members{
            World::MemberPlacement{.type = type, .tile = tile, .condition = kFedCondition}};
        REQUIRE_FALSE(world.insertGroup(owner, Direction::S, 1, members).empty());
    }

    // Two pairs of enemies, one straight and one diagonal, left to fight it out.
    World battle() {
        World world = makeWorld();
        placeMember(world, 0, {5, 5});
        placeMember(world, 1, {6, 5});
        placeMember(world, 0, {5, 10});
        placeMember(world, 1, {6, 11});
        return world;
    }

    const FightAction* fightOf(const World& world, TilePos tile) {
        const Unit* unit = world.units().get(world.unitAt(tile));
        return unit == nullptr ? nullptr : std::get_if<FightAction>(&unit->action);
    }

    bool anyStrike(const World& world) {
        for (const auto& event : world.lastEvents()) {
            if (std::holds_alternative<MeleeStrike>(event)) {
                return true;
            }
        }
        return false;
    }

}

// Rules → Testy: the same seed gives the same fight, pauses, strikes and deaths included.
TEST_CASE("World with two melee fights is deterministic", "[sim][combat]") {
    World first = battle();
    World second = battle();
    bool struck = false;
    for (int i = 0; i < 300; ++i) {
        first.tick();
        second.tick();
        REQUIRE(hashOfState(first) == hashOfState(second));
        struck = struck || anyStrike(first);
    }
    CHECK(struck);
}

// Rules → Testy, ADR-0011 pkt 6: the same seed gives the same aim draws and shots of a ranged fight.
TEST_CASE("World with a ranged fight is deterministic", "[sim][combat]") {
    const auto archery = [] {
        World world = makeWorld();
        placeMember(world, 0, {7, 3}, kBowman);    // faces south, the group's direction
        placeMember(world, 1, {7, 10}, kChampion); // 7 tiles south: in range, out of melee reach
        return world;
    };
    World first = archery();
    World second = archery();
    bool aimed = false;
    bool shot = false;
    for (int i = 0; i < 120; ++i) {
        first.tick();
        second.tick();
        REQUIRE(hashOfState(first) == hashOfState(second));
        for (const auto& event : first.lastEvents()) {
            aimed = aimed || std::holds_alternative<kr::sim::RangedAim>(event);
        }
        shot = shot || first.projectiles().size() > 0;
    }
    CHECK(aimed);
    CHECK(shot);
}

// ADR-0011 pkt 1: a save in the middle of a fight pause runs on like the original.
TEST_CASE("World save during a melee fight continues like the original run", "[sim][combat]") {
    World original = battle();
    bool paused = false;
    for (int i = 0; i < 200 && !paused; ++i) {
        original.tick();
        const FightAction* fight = fightOf(original, {5, 5});
        paused = fight != nullptr && fight->delay == 0;
    }
    REQUIRE(paused);
    World loaded = makeWorld();
    REQUIRE(loadState(saveState(original), loaded) == kr::core::ReadError::None);
    REQUIRE(hashOfState(loaded) == hashOfState(original));
    for (int i = 0; i < 150; ++i) {
        original.tick();
        loaded.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(original));
    }
}

// ADR-0011 pkt 6: the tick of a shooter's last shot is on the unit, so it is saved, hashed and kept for the
// reload of its next fight.
TEST_CASE("World keeps a shooter's lastShotTick through a save", "[sim][combat][save]") {
    World original = makeWorld();
    placeMember(original, 0, {7, 3}, kBowman);
    placeMember(original, 1, {7, 10}, kChampion);
    const auto shotTick = [](const World& world) {
        const Unit* bowman = world.units().get(world.unitAt({7, 3}));
        return bowman == nullptr ? 0U : bowman->lastShotTick;
    };
    for (int i = 0; i < 120 && shotTick(original) == 0; ++i) {
        original.tick();
    }
    REQUIRE(shotTick(original) != 0);

    World loaded = makeWorld();
    REQUIRE(loadState(saveState(original), loaded) == kr::core::ReadError::None);
    CHECK(shotTick(loaded) == shotTick(original));
    CHECK(hashOfState(loaded) == hashOfState(original));
    for (int i = 0; i < 60; ++i) {
        original.tick();
        loaded.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(original));
    }

    Unit unit;
    Unit later = unit;
    later.lastShotTick = 1;
    CHECK(hashOfState(later) != hashOfState(unit));
}

// ADR-0011 pkt 5, combat-fight.md §9: the vertex a diagonal fighter holds is rebuilt from the save, so
// the loaded world blocks the other diagonal and runs on like the original.
TEST_CASE("World save during a diagonal melee fight restores the held vertex", "[sim][combat][save]") {
    World original = battle();
    bool holding = false;
    for (int i = 0; i < 60 && !holding; ++i) {
        original.tick();
        const FightAction* fight = fightOf(original, {5, 10});
        holding = fight != nullptr && fight->vertexKind != 0;
    }
    REQUIRE(holding);
    CHECK_FALSE(original.vertexOccupancy().canCross({6, 10}, {5, 11}));
    World loaded = makeWorld();
    REQUIRE(loadState(saveState(original), loaded) == kr::core::ReadError::None);
    REQUIRE(hashOfState(loaded) == hashOfState(original));
    CHECK(loaded.vertexOccupancy() == original.vertexOccupancy());
    CHECK_FALSE(loaded.vertexOccupancy().canCross({6, 10}, {5, 11}));
    for (int i = 0; i < 150; ++i) {
        original.tick();
        loaded.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(original));
    }
}

// Rules → Testy, combat.md E5 C17: a champion that kills one of two militia attacking it turns on the other
// within the same fight; the same seed gives the same run.
TEST_CASE("World melee fight changes its target deterministically", "[sim][combat]") {
    const auto skirmish = [] {
        World world = makeWorld();
        placeMember(world, 0, {5, 5}, UnitType{1});
        placeMember(world, 1, {6, 5});
        placeMember(world, 1, {5, 6});
        return world;
    };
    World first = skirmish();
    World second = skirmish();
    EntityId<Unit> opponent;
    bool switched = false;
    for (int i = 0; i < 400; ++i) {
        first.tick();
        second.tick();
        REQUIRE(hashOfState(first) == hashOfState(second));
        const FightAction* fight = fightOf(first, {5, 5});
        switched = switched || (fight != nullptr && !opponent.empty() && fight->opponent != opponent);
        opponent = fight != nullptr ? fight->opponent : EntityId<Unit>{};
    }
    CHECK(switched);
}

// ADR-0011 pkt 1: a load rejects a delay outside [-1, 15] and a vertex kind above 2.
TEST_CASE("FightAction load rejects a delay or vertex kind out of range", "[sim][combat][save]") {
    const auto loads = [](const FightAction& saved) {
        FightAction loaded;
        return loadState(saveState(saved), loaded);
    };
    CHECK(loads(FightAction{.delay = -1, .vertexKind = 2}) == kr::core::ReadError::None);
    CHECK(loads(FightAction{.delay = 15}) == kr::core::ReadError::None);
    CHECK(loads(FightAction{.delay = -2}) == kr::core::ReadError::InvalidValue);
    CHECK(loads(FightAction{.delay = 16}) == kr::core::ReadError::InvalidValue);
    CHECK(loads(FightAction{.vertexKind = 3}) == kr::core::ReadError::InvalidValue);
}

// ADR-0011 pkt 1 and 11: the offenders are saved; a load rejects a duplicate offender.
TEST_CASE("Group offenders survive a save; a duplicate is rejected", "[sim][combat][save]") {
    kr::sim::Group saved;
    saved.offenders = {EntityId<Unit>{.slot = 4, .generation = 2},
                       EntityId<Unit>{.slot = 3, .generation = 1}};
    kr::sim::Group loaded;
    REQUIRE(loadState(saveState(saved), loaded) == kr::core::ReadError::None);
    CHECK(loaded == saved);
    CHECK(hashOfState(loaded) == hashOfState(saved));

    saved.offenders.push_back(EntityId<Unit>{.slot = 4, .generation = 2});
    kr::sim::Group duplicate;
    CHECK(loadState(saveState(saved), duplicate) == kr::core::ReadError::InvalidValue);
}

// ADR-0011 pkt 11 (G §4.2): each side of a fight puts the enemy it picked on its group's offenders, and a
// save in the fight runs on like the original.
TEST_CASE("World groups in a melee fight note their offenders and keep them through a save",
          "[sim][combat][save]") {
    World original = battle();
    const auto offendersOf = [](const World& world, TilePos tile) {
        const Unit* unit = world.units().get(world.unitAt(tile));
        REQUIRE(unit != nullptr);
        return world.groups().get(unit->group)->offenders;
    };
    bool fighting = false;
    for (int i = 0; i < 60 && !fighting; ++i) {
        original.tick();
        fighting = fightOf(original, {5, 5}) != nullptr && fightOf(original, {6, 5}) != nullptr;
    }
    REQUIRE(fighting);
    CHECK(offendersOf(original, {5, 5}) == std::vector{original.unitAt({6, 5})});
    CHECK(offendersOf(original, {6, 5}) == std::vector{original.unitAt({5, 5})});
    World loaded = makeWorld();
    REQUIRE(loadState(saveState(original), loaded) == kr::core::ReadError::None);
    REQUIRE(hashOfState(loaded) == hashOfState(original));
    CHECK(offendersOf(loaded, {5, 5}) == offendersOf(original, {5, 5}));
    for (int i = 0; i < 150; ++i) {
        original.tick();
        loaded.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(original));
    }
}

// ADR-0011 pkt 11: a member's pending Fight, forced and attackingUnit are saved; a load rejects an unknown
// pending order and a Fight without a target.
TEST_CASE("MemberOrderTask fight fields survive a save; a bad pending order is rejected",
          "[sim][combat][save]") {
    kr::sim::MemberOrderTask saved;
    saved.pending = kr::sim::PendingOrder::Fight;
    saved.forced = false;
    saved.attackingUnit = EntityId<Unit>{.slot = 4, .generation = 2};
    kr::sim::MemberOrderTask loaded;
    REQUIRE(loadState(saveState(saved), loaded) == kr::core::ReadError::None);
    CHECK(loaded == saved);
    CHECK(hashOfState(loaded) == hashOfState(saved));

    auto unknown = saveState(saved);
    unknown.front() = std::byte{3}; // pending, the record's first byte, past Fight
    kr::sim::MemberOrderTask rejected;
    CHECK(loadState(unknown, rejected) == kr::core::ReadError::InvalidValue);
    saved.attackingUnit = {};
    CHECK(loadState(saveState(saved), rejected) == kr::core::ReadError::InvalidValue);
}

// ADR-0011 pkt 11 (G §4.5): the members of a group one of which is attacked walk to the offender and fight
// it; a save while a helper walks runs on like the original.
TEST_CASE("World group help walks to the offender and keeps it through a save", "[sim][combat][save]") {
    World original = makeWorld(true);
    placeMember(original, 1, {8, 5}, UnitType{1});
    const std::array members{
        World::MemberPlacement{.type = kMilitia, .tile = {7, 5}, .condition = kFedCondition},
        World::MemberPlacement{.type = kMilitia, .tile = {5, 9}, .condition = kFedCondition},
        World::MemberPlacement{.type = kMilitia, .tile = {4, 9}, .condition = kFedCondition}};
    REQUIRE_FALSE(original.insertGroup(0, Direction::S, 3, members).empty());
    const EntityId<Unit> champion = original.unitAt({8, 5});
    const EntityId<Unit> helper = original.unitAt({5, 9});
    const auto helping = [&](const World& world) {
        const Unit* unit = world.units().get(helper);
        const auto* order = std::get_if<kr::sim::MemberOrderTask>(&unit->task);
        return order != nullptr && order->attackingUnit == champion &&
               std::holds_alternative<kr::sim::WalkAction>(unit->action);
    };
    bool walking = false;
    for (int i = 0; i < 60 && !walking; ++i) {
        original.tick();
        walking = helping(original);
    }
    REQUIRE(walking);
    World loaded = makeWorld(true);
    REQUIRE(loadState(saveState(original), loaded) == kr::core::ReadError::None);
    REQUIRE(hashOfState(loaded) == hashOfState(original));
    bool fought = false;
    for (int i = 0; i < 200; ++i) {
        original.tick();
        loaded.tick();
        REQUIRE(hashOfState(loaded) == hashOfState(original));
        const Unit* unit = original.units().get(helper);
        fought = fought || (unit != nullptr && std::holds_alternative<FightAction>(unit->action));
    }
    CHECK(fought);
}

// combat.md E6 C22, C24, combat-fight.md §6: Militia against defence 1/2/3, face to face (x1), from the side
// (x3) and from behind (x5, both facing the same way).
TEST_CASE("meleeDamage multiplies a strike from behind by five", "[sim][combat]") {
    const kr::data::MeleeRules melee = meleeRules();
    struct Case {
        Direction attacker;
        Direction target;
        std::array<std::int32_t, 3> damage; // against defence 1, 2, 3
    };
    const std::array cases{
        Case{Direction::E, Direction::W, {35, 17, 11}},
        Case{Direction::E, Direction::N, {105, 52, 35}},
        Case{Direction::E, Direction::E, {175, 87, 58}},
        Case{Direction::NW, Direction::NW, {175, 87, 58}},
    };
    for (const Case& c : cases) {
        for (std::size_t defence = 1; defence <= 3; ++defence) {
            INFO("attacker " << int(c.attacker) << " target " << int(c.target) << " defence " << defence);
            CHECK(kr::sim::meleeDamage(militiaStats(), militiaStats(static_cast<std::int16_t>(defence)),
                                       false, c.attacker, c.target, melee) == c.damage[defence - 1]);
        }
    }
}

namespace {

    std::vector<kr::sim::UnitAttacked> attacksOf(const World& world) {
        std::vector<kr::sim::UnitAttacked> attacks;
        for (const auto& event : world.lastEvents()) {
            if (const auto* attacked = std::get_if<kr::sim::UnitAttacked>(&event)) {
                attacks.push_back(*attacked);
            }
        }
        return attacks;
    }

    std::vector<kr::sim::UnitAttacked> attacksSeenBy(const World& world, std::uint8_t hand) {
        std::vector<kr::sim::UnitAttacked> attacks;
        kr::sim::PlayerView(world, hand).forEachAttackOnOwn([&](const kr::sim::UnitAttacked& attacked) {
            attacks.push_back(attacked);
        });
        return attacks;
    }

}

// ADR-0030 S2 (s2-map.md section 2): UnitAttacked comes at HandAttacked's instants, once per melee step 1
// with its reciprocal for a warrior victim (KM_UnitActionFight.pas:281-285) and once per shot at launch
// (KM_Projectiles.pas:188); the hand's view drops the id of an attacker it does not see.
TEST_CASE("World raises one UnitAttacked per melee step 1 and per shot", "[sim][combat][ai]") {
    SECTION("melee: the primary and its reciprocal, the attacker seen") {
        World world = makeWorld();
        placeMember(world, 0, {5, 5});
        placeMember(world, 1, {6, 5});
        const EntityId<Unit> left = world.unitAt({5, 5});
        const EntityId<Unit> right = world.unitAt({6, 5});
        std::vector<kr::sim::UnitAttacked> attacks;
        for (int i = 0; i < 100 && attacks.empty(); ++i) {
            world.tick();
            attacks = attacksOf(world);
        }
        REQUIRE_FALSE(attacks.empty());
        std::size_t primaries = 0;
        for (const kr::sim::UnitAttacked& attack : attacks) {
            if (attack.reciprocal) {
                continue;
            }
            ++primaries;
            const bool leftStrikes = attack.attacker == left;
            CHECK(attack == kr::sim::UnitAttacked{.victim = leftStrikes ? right : left,
                                                  .attacker = leftStrikes ? left : right,
                                                  .victimHand = std::uint8_t(leftStrikes ? 1 : 0),
                                                  .attackerHand = std::uint8_t(leftStrikes ? 0 : 1),
                                                  .victimWarrior = true,
                                                  .attackerWarrior = true});
            kr::sim::UnitAttacked reciprocal = attack;
            std::swap(reciprocal.victim, reciprocal.attacker);
            std::swap(reciprocal.victimHand, reciprocal.attackerHand);
            reciprocal.reciprocal = true;
            CHECK(std::ranges::count(attacks, reciprocal) == 1);
            CHECK(std::ranges::count(attacks, attack) == 1);
        }
        CHECK(attacks.size() == 2 * primaries);
        std::vector<kr::sim::UnitAttacked> own;
        for (const kr::sim::UnitAttacked& attack : attacks) {
            if (attack.victimHand == 1) {
                own.push_back(attack);
            }
        }
        CHECK(attacksSeenBy(world, 1) == own);
    }

    SECTION("arrow: one event at launch, an attacker in the fog hidden from the victim's hand") {
        World world = makeBareWorld();
        world.startFog(kr::sim::FogMode::Classic);
        world.exploreFogAll(0); // the shooter's hand sees the target, the target's hand sees nothing
        placeMember(world, 0, {7, 3}, kBowman);
        placeMember(world, 1, {7, 10}, kChampion);
        const EntityId<Unit> bowman = world.unitAt({7, 3});
        const EntityId<Unit> champion = world.unitAt({7, 10});
        bool fired = false;
        for (int i = 0; i < 120 && !fired; ++i) {
            world.tick();
            for (const auto& event : world.lastEvents()) {
                fired = fired || std::holds_alternative<kr::sim::ProjectileFired>(event);
            }
        }
        REQUIRE(fired);
        const kr::sim::UnitAttacked shot{.victim = champion,
                                         .attacker = bowman,
                                         .victimHand = 1,
                                         .attackerHand = 0,
                                         .victimWarrior = true,
                                         .attackerWarrior = true};
        CHECK(attacksOf(world) == std::vector{shot});
        REQUIRE_FALSE(kr::sim::PlayerView(world, 1).knowsUnit(bowman));
        kr::sim::UnitAttacked hidden = shot;
        hidden.attacker = {};
        CHECK(attacksSeenBy(world, 1) == std::vector{hidden});
        CHECK(attacksSeenBy(world, 0).empty());
    }
}
