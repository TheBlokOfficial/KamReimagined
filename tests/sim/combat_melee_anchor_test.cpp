// Anchor tests from ADR-0011 point 18 not covered by the implementation slices: enemy detection and the melee
// cycle (combat.md E4-E6, anchors C9, C11, C13, C16, C18, C19, C22-C26).
#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/core/random.hpp>
#include <kr/data/combat_rules.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_dat.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/combat_fight.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <variant>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::FightAction;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::World;

namespace {

    struct Spec {
        std::int16_t attack = 35;
        std::int16_t defence = 1;
        std::int16_t hp = 30000; // enough to outlive any run here unless a case wants a death
    };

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

    kr::data::MeleeRules meleeRules() {
        kr::data::MeleeRules melee; // combat.md §5 as shipped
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

    kr::data::UnitStats statsOf(std::int16_t attack, std::int16_t defence, std::int16_t horse = 0,
                                std::int16_t hp = 3) {
        kr::data::UnitStats stats;
        stats.hitPoints = hp;
        stats.attack = attack;
        stats.attackHorse = horse;
        stats.defence = defence;
        return stats;
    }

    // Two melee types (0 and 1), Count(Work) 12 in every direction as in unit.dat.
    World makeWorld(std::uint64_t seed, Spec a = {}, Spec b = {}, bool movement = false) {
        kr::sim::UnitDefinitions definitions;
        kr::data::UnitTypeDefinition type;
        type.kind = kr::data::UnitKind::Warrior;
        type.groupType = kr::data::UnitGroupType::Melee;
        type.key = "a";
        definitions.types.types.push_back(type);
        type.id = 1;
        type.key = "b";
        definitions.types.types.push_back(type);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod =
            255; // the duels run up to 150 000 ticks; at 10 the fighters would starve
        definitions.stats = {statsOf(a.attack, a.defence, 0, a.hp), statsOf(b.attack, b.defence, 0, b.hp)};
        definitions.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}};
        definitions.combat.detect.enemyCheckEvery = 6;
        definitions.combat.melee = meleeRules();
        definitions.combat.fight.afterFightStay = 50;
        kr::data::UnitCombatTraits traits;
        traits.workCount.fill(12);
        traits.dieCount.fill(4);
        definitions.combatTraits = {traits, traits};
        if (movement) {
            static const auto shipped =
                kr::data::readMovementRules(std::string(KR_UNITS_ASSETS_DIR) + "/movement.json");
            REQUIRE(shipped.ok());
            definitions.pathCost = shipped.rules.pathCost;
            definitions.walk = shipped.rules.walk;
            definitions.group = shipped.rules.group;
            definitions.interaction = shipped.rules.interaction;
            definitions.outOfTheWay = shipped.rules.outOfTheWay;
            definitions.jam = shipped.rules.jam;
        }
        return withMapExplored(
            World(kr::sim::Terrain(16, 16), seed, {}, std::move(definitions), passabilityRules()));
    }

    EntityId<Unit> member(World& world, std::uint8_t owner, TilePos tile, std::uint8_t type = 0) {
        const std::array members{World::MemberPlacement{
            .type = kr::sim::UnitType{type}, .tile = tile, .condition = kFedCondition}};
        REQUIRE_FALSE(world.insertGroup(owner, Direction::S, 1, members).empty());
        return world.unitAt(tile);
    }

    const FightAction* fightOf(const World& world, EntityId<Unit> id) {
        const Unit* unit = world.units().get(id);
        return unit == nullptr ? nullptr : std::get_if<FightAction>(&unit->action);
    }

    // Strikes of the pair at (5,5) and (6,5) over a long fight: a tick-wise tally of the hit rate and of the
    // ticks between two strikes of the same unit.
    struct Duel {
        int strikes = 0;
        int hits = 0;
        std::array<int, 20> gaps{};
    };

    Duel duel(Spec spec, int wanted) {
        World world = makeWorld(11, spec, spec);
        const std::array ids{member(world, 0, {5, 5}), member(world, 1, {6, 5}, 1)};
        std::array<int, 2> last{-1, -1};
        Duel result;
        for (int tick = 0; tick < 200000 && result.strikes < wanted; ++tick) {
            world.tick();
            for (const auto& event : world.lastEvents()) {
                const auto* strike = std::get_if<kr::sim::MeleeStrike>(&event);
                if (strike == nullptr) {
                    continue;
                }
                const std::size_t who = strike->attacker == ids[0] ? 0 : 1;
                ++result.strikes;
                result.hits += strike->hit ? 1 : 0;
                if (last[who] >= 0 && tick - last[who] < 20) {
                    ++result.gaps[static_cast<std::size_t>(tick - last[who])];
                }
                last[who] = tick;
            }
        }
        return result;
    }

}

// C22-C24a, C26: the integer damage formula, the mounted bonus, the direction multiplier and defence 0.
TEST_CASE("meleeDamage follows the unit.dat numbers", "[sim][combat]") {
    const auto melee = meleeRules();
    const auto damage = [&melee](kr::data::UnitStats attacker, std::int16_t defence, bool mounted = false,
                                 Direction a = Direction::E, Direction t = Direction::W) {
        return kr::sim::meleeDamage(attacker, statsOf(0, defence), mounted, a, t, melee);
    };
    for (const auto& [attack, d1, d2, d3] : {std::array<int, 4>{55, 55, 27, 18},
                                             {75, 75, 37, 25},
                                             {25, 25, 12, 8}}) { // C22 SwordFighter, Barbarian, Lance
        CHECK(damage(statsOf(static_cast<std::int16_t>(attack), 0), 1) == d1);
        CHECK(damage(statsOf(static_cast<std::int16_t>(attack), 0), 2) == d2);
        CHECK(damage(statsOf(static_cast<std::int16_t>(attack), 0), 3) == d3);
    }
    const auto pikeman = statsOf(35, 0, 80);
    CHECK(damage(pikeman, 1, true) == 115); // C23 against Vagabond, Scout, Knight
    CHECK(damage(pikeman, 2, true) == 57);
    CHECK(damage(pikeman, 3, true) == 38);
    CHECK(damage(statsOf(25, 0, 60), 3, true) == 28); // LanceCarrier
    CHECK(damage(statsOf(25, 0, 50), 3, true) == 25); // Rebel
    CHECK(damage(pikeman, 3, false) == 11);           // no bonus against a foot target, and none for a
                                                      // mounted attacker
    const auto militia = statsOf(35, 0);
    using D = Direction;
    CHECK(damage(militia, 1, false, D::N, D::S) == 35);  // C24a m = 0
    CHECK(damage(militia, 1, false, D::N, D::N) == 175); // m = 4
    CHECK(damage(militia, 1, false, D::N, D::E) == 105); // m = 2
    CHECK(damage(militia, 1, false, D::NW, D::SE) == 35);
    CHECK(damage(militia, 1, false, D::N, D::NW) == 140); // m = 3
    CHECK(damage(militia, 0) == damage(militia, 1));      // C26 defence 0 counts as 1
}

// C9: melee search reaches the straight and diagonal neighbours, not two tiles away; a walker is found only
// once its PositionF is within 1.0 of the seeker's tile (next is straight).
TEST_CASE("Melee detection reach follows PositionF", "[sim][combat]") {
    const auto find = [](const World& world, EntityId<Unit> seeker) {
        auto rng = kr::core::RandomStream(
            {.seed = 11, .domain = static_cast<std::uint16_t>(kr::sim::RngDomain::Combat), .nonce = 0});
        return kr::sim::findEnemy(world, seeker, rng).has_value();
    };
    for (const auto& [x, y, found] : {std::array<int, 3>{6, 5, 1}, {6, 6, 1}, {7, 5, 0}}) {
        World world = makeWorld(11);
        const EntityId<Unit> seeker =
            world.insertUnit(kr::sim::UnitType{0}, 0, {5, 5}, Direction::S, kFedCondition);
        world.insertUnit(kr::sim::UnitType{0}, 1, {x, y}, Direction::S, kFedCondition);
        CHECK(find(world, seeker) == (found == 1));
    }
    World world = makeWorld(11);
    const EntityId<Unit> seeker =
        world.insertUnit(kr::sim::UnitType{0}, 0, {5, 5}, Direction::S, kFedCondition);
    const EntityId<Unit> walker =
        world.insertUnit(kr::sim::UnitType{0}, 1, {2, 5}, Direction::E, kFedCondition);
    REQUIRE(world.walkUnit(walker, std::array{Direction::E, Direction::E}));
    int seen = 0;
    for (int i = 0; i < 60; ++i) {
        world.tick();
        const bool near = kr::sim::positionF(*world.units().get(walker)).x >= kr::core::Fixed::fromInt(4);
        CHECK(find(world, seeker) == near);
        seen += near ? 1 : 0;
    }
    CHECK(seen > 0);
}

// C11: two warriors in range are each chosen half of the time (10 000 seeds, +-2 %).
TEST_CASE("Two warriors in range are chosen evenly", "[sim][combat]") {
    World world = makeWorld(11);
    const EntityId<Unit> seeker =
        world.insertUnit(kr::sim::UnitType{0}, 0, {5, 5}, Direction::S, kFedCondition);
    const EntityId<Unit> west =
        world.insertUnit(kr::sim::UnitType{0}, 1, {4, 5}, Direction::S, kFedCondition);
    world.insertUnit(kr::sim::UnitType{0}, 1, {6, 5}, Direction::S, kFedCondition);
    int chosenWest = 0;
    for (std::uint32_t nonce = 0; nonce < 10000; ++nonce) {
        auto rng = kr::core::RandomStream(
            {.seed = 11, .domain = static_cast<std::uint16_t>(kr::sim::RngDomain::Combat), .nonce = nonce});
        chosenWest += kr::sim::findEnemy(world, seeker, rng) == west ? 1 : 0;
    }
    CHECK(std::abs(chosenWest - 5000) <= 200);
}

// C13: an enemy next to a standing warrior is answered within 6 ticks whatever the unit slots, by both
// sides at once; a marching warrior fights in the tick it arrives on the node next to the enemy.
TEST_CASE("Standing and marching warriors react to a neighbouring enemy in time", "[sim][combat]") {
    for (int fillers = 0; fillers < 6; ++fillers) {
        World world = makeWorld(11);
        for (int i = 0; i < fillers; ++i) {
            member(world, 2, {12, 2 * i + 1});
        }
        const EntityId<Unit> a = member(world, 0, {5, 5});
        const EntityId<Unit> b = member(world, 1, {6, 5}, 1);
        int reaction = 0;
        while (reaction < 12 && fightOf(world, a) == nullptr && fightOf(world, b) == nullptr) {
            world.tick();
            ++reaction;
        }
        INFO("fillers " << fillers);
        CHECK(reaction <= 6);
        CHECK(fightOf(world, a) != nullptr);
        CHECK(fightOf(world, b) != nullptr);
    }
    World world = makeWorld(11, {}, {}, true);
    const EntityId<Unit> walker = member(world, 0, {2, 5});
    member(world, 1, {6, 5}, 1);
    REQUIRE(world.walkUnit(walker, std::array{Direction::E, Direction::E, Direction::E}));
    TilePos before{};
    for (int i = 0; i < 150 && fightOf(world, walker) == nullptr; ++i) {
        before = world.units().get(walker)->tile;
        world.tick();
    }
    REQUIRE(fightOf(world, walker) != nullptr);
    CHECK(world.units().get(walker)->tile == TilePos{5, 5});
    CHECK(before == TilePos{4, 5});
}

// C16: the first strike falls 5, 6 or 7 ticks into the fight with 1/4, 1/2, 1/4 (10 000 seeds, +-2 %).
TEST_CASE("The first melee strike comes after 5 to 7 ticks", "[sim][combat][slow]") {
    std::array<int, 12> offsets{};
    for (std::uint64_t seed = 0; seed < 10000; ++seed) {
        World world = makeWorld(seed);
        const EntityId<Unit> a = member(world, 0, {5, 5});
        member(world, 1, {6, 5}, 1);
        int start = -1;
        for (int tick = 0; tick < 40; ++tick) {
            world.tick();
            start = start < 0 && fightOf(world, a) != nullptr ? tick : start;
            bool struck = false;
            for (const auto& event : world.lastEvents()) {
                const auto* strike = std::get_if<kr::sim::MeleeStrike>(&event);
                struck = struck || (strike != nullptr && strike->attacker == a);
            }
            if (struck) {
                // Step 0 runs in the tick after the one that creates the Fight, so that is the cycle's first.
                ++offsets[static_cast<std::size_t>(tick - start - 1)];
                break;
            }
        }
    }
    CHECK(std::abs(offsets[5] - 2500) <= 200);
    CHECK(std::abs(offsets[6] - 5000) <= 200);
    CHECK(std::abs(offsets[7] - 2500) <= 200);
}

// C16, C25: a long fight at full health. A cycle is 12 to 15 ticks (three pauses of 0 or 1, binomial); the
// hit rate is (D + 1) / 101 for D = 35, 1/101 for D = 0, and always for D >= 100.
TEST_CASE("Melee strikes keep the cycle length and the hit rate", "[sim][combat]") {
    const Duel normal = duel({.attack = 35}, 10000);
    CHECK(std::abs(normal.hits - 3600) <= 150); // 36/101 of 10 000, +-1.5 %
    constexpr std::array<int, 4> expected{1, 3, 3, 1};
    int cycles = 0;
    for (int gap = 12; gap < 16; ++gap) {
        cycles += normal.gaps[static_cast<std::size_t>(gap)];
    }
    CHECK(cycles > 9000); // no other cycle length
    for (std::size_t i = 0; i < 4; ++i) {
        CHECK(std::abs(normal.gaps[12 + i] * 8.0 / cycles - expected[i]) <= 0.16);
    }
    const Duel never = duel({.attack = 0}, 10000);
    CHECK(never.hits >= 50);
    CHECK(never.hits <= 150);
    const Duel always = duel({.attack = 100}, 2000);
    CHECK(always.hits == always.strikes);
}

// C18: a fighter turns only on step 0 of the cycle, so a turn leaves animStep at 0 or 1. C19: the fight that
// has killed its target ends with Stay(50) in the last direction.
TEST_CASE("A melee fighter turns on step 0 and stays afterwards", "[sim][combat]") {
    World world =
        makeWorld(11, {.attack = 100, .defence = 10, .hp = 30}, {.attack = 35, .defence = 1, .hp = 3});
    const EntityId<Unit> champion = member(world, 0, {5, 5});
    member(world, 1, {6, 5}, 1);
    member(world, 1, {5, 6}, 1);
    int turns = 0;
    bool ended = false;
    Direction last = Direction::S;
    for (int i = 0; i < 600 && !ended; ++i) {
        const Direction before = world.units().get(champion)->direction;
        const bool wasFighting = fightOf(world, champion) != nullptr;
        world.tick();
        const Unit& unit = *world.units().get(champion);
        if (wasFighting && fightOf(world, champion) != nullptr && unit.direction != before) {
            ++turns;
            CHECK(unit.animStep % 12 <= 1); // the cycle is 12 steps, animStep keeps counting
        }
        if (wasFighting && fightOf(world, champion) == nullptr) {
            const auto* stay = std::get_if<kr::sim::StayAction>(&unit.action);
            ended = true;
            last = before;
            REQUIRE(stay != nullptr);
            CHECK(stay->ticksLeft >= 49);
            CHECK(stay->ticksLeft <= 50);
        }
    }
    CHECK(turns >= 1);
    CHECK(ended);
    CHECK(world.units().get(champion)->direction == last);
}
