#include "archive_helpers.hpp"

#include <kr/data/combat_rules.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/combat_fight.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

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
    // champion, a melee type that hits every strike and is hardly ever hit, outlives two militia.
    World makeWorld() {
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
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        kr::data::UnitStats champion = militiaStats(10);
        champion.hitPoints = 30;
        champion.attack = 100;
        definitions.stats = {militiaStats(), champion};
        definitions.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}};
        definitions.combat.detect.enemyCheckEvery = 6;
        definitions.combat.melee = meleeRules();
        definitions.combat.fight.afterFightStay = 50;
        kr::data::UnitCombatTraits traits;
        traits.workCount.fill(12);
        traits.dieCount.fill(4);
        definitions.combatTraits = {traits, traits};
        return World(kr::sim::Terrain(16, 16), kSeed, {}, std::move(definitions), passabilityRules());
    }

    void placeMember(World& world, std::uint8_t owner, TilePos tile, UnitType type = kMilitia) {
        const std::array members{World::MemberPlacement{.type = type, .tile = tile, .condition = 100}};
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

// ADR-0011 pkt 1 and 11, deviation #22: the offenders and the grace of the prune are saved; a load rejects
// a duplicate offender.
TEST_CASE("Group offenders and pruneGrace survive a save; a duplicate is rejected", "[sim][combat][save]") {
    kr::sim::Group saved;
    saved.offenders = {EntityId<Unit>{.slot = 4, .generation = 2},
                       EntityId<Unit>{.slot = 3, .generation = 1}};
    saved.pruneGrace = true;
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
