#include "archive_helpers.hpp"
#include "fog_setup.hpp"
#include "unit_condition.hpp"

#include <kr/core/random.hpp>
#include <kr/data/combat_rules.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/movement_rules.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/combat_detect.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using kr::sim::Direction;
using kr::sim::EntityId;
using kr::sim::findEnemy;
using kr::sim::Terrain;
using kr::sim::TilePos;
using kr::sim::Unit;
using kr::sim::UnitType;
using kr::sim::World;

namespace {

    constexpr UnitType kMilitia{0};
    constexpr UnitType kArcher{1};
    constexpr UnitType kSerf{2};
    constexpr std::uint64_t kSeed = 3;           // a fixed match seed
    constexpr std::uint8_t kDiagonalObject = 20; // blocks diagonal steps across its tile's top-left vertex

    const kr::sim::PassabilityRules& passabilityRules() {
        static const kr::sim::PassabilityRules rules = [] {
            const auto kinds =
                kr::data::readTerrainKinds(std::string(KR_TERRAIN_ASSETS_DIR) + "/terrain_kinds.json");
            REQUIRE(kinds.ok());
            std::array<kr::data::MapElement, kr::data::kMapElementCount> objects{};
            objects[kDiagonalObject].diagonalBlocked = true;
            return kr::sim::PassabilityRules(kinds.table, objects);
        }();
        return rules;
    }

    const kr::data::MovementRules& shippedMovement() {
        static const kr::data::MovementRules rules = [] {
            const auto movement =
                kr::data::readMovementRules(std::string(KR_UNITS_ASSETS_DIR) + "/movement.json");
            REQUIRE(movement.ok());
            return movement.rules;
        }();
        return rules;
    }

    // The shipped combat.json ranges (combat.md §4 S3, E4): melee 1 / 1.42 from 0.5, ranged 4..10.99; a
    // check every 6 ticks.
    kr::data::CombatRules rules() {
        kr::data::CombatRules combat;
        combat.detect.enemyCheckEvery = 6;
        combat.melee.searchRange100 = 100;
        combat.melee.diagonalSearchRange100 = 142;
        combat.melee.keepRange100 = 142;
        combat.melee.minRange100 = 50;
        combat.melee.stormSearchRange100 = 142;
        combat.ranged.minRange100 = 400;
        combat.ranged.maxRange100 = 1099;
        return combat;
    }

    World makeWorld(Terrain terrain = Terrain(24, 24)) {
        kr::sim::UnitDefinitions definitions;
        definitions.combat = rules();
        definitions.stepTicks = {{10, 14, 7, 9}, {10, 14, 7, 9}, {10, 14, 7, 9}};
        definitions.interaction = shippedMovement().interaction;
        definitions.outOfTheWay = shippedMovement().outOfTheWay;
        definitions.jam = shippedMovement().jam;
        const auto addType = [&definitions](const char* key, kr::data::UnitKind kind,
                                            std::optional<kr::data::UnitGroupType> groupType) {
            kr::data::UnitTypeDefinition type;
            type.id = static_cast<std::uint8_t>(definitions.types.types.size());
            type.key = key;
            type.kind = kind;
            type.groupType = groupType;
            definitions.types.types.push_back(type);
        };
        addType("militia", kr::data::UnitKind::Warrior, kr::data::UnitGroupType::Melee);
        addType("bowman", kr::data::UnitKind::Warrior, kr::data::UnitGroupType::Ranged);
        addType("serf", kr::data::UnitKind::Citizen, std::nullopt);
        definitions.types.render.stillFrames = {10, 11, 12, 13, 14, 15, 16, 17};
        definitions.types.rules.decayPeriod = 10; // units.json: 1 point per 10 ticks
        definitions.stats.resize(3);
        return withMapExplored(
            World(std::move(terrain), kSeed, {}, std::move(definitions), passabilityRules()));
    }

    kr::core::RandomStream stream(std::uint32_t nonce) {
        return kr::core::RandomStream({.seed = kSeed,
                                       .domain = static_cast<std::uint16_t>(kr::sim::RngDomain::Combat),
                                       .nonce = nonce});
    }

    EntityId<Unit> place(World& world, UnitType type, std::uint8_t owner, TilePos tile,
                         Direction direction = Direction::S) {
        const EntityId<Unit> id = world.insertUnit(type, owner, tile, direction, kFedCondition);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    std::optional<EntityId<Unit>> find(const World& world, EntityId<Unit> seeker, std::uint32_t nonce = 0) {
        auto rng = stream(nonce);
        return findEnemy(world, seeker, rng);
    }

    // A one-member group of `type`: only units in a group look for enemies.
    EntityId<Unit> placeMember(World& world, UnitType type, std::uint8_t owner, TilePos tile) {
        const std::array members{
            World::MemberPlacement{.type = type, .tile = tile, .condition = kFedCondition}};
        const EntityId<kr::sim::Group> group = world.insertGroup(owner, Direction::S, 1, members);
        REQUIRE_FALSE(group.empty());
        return world.unitAt(tile);
    }

}

// combat.md E4 C10: the archer's sector and its 4..10.99 range, towards the target's tile.
TEST_CASE("An archer finds enemies only inside its sector and range", "[sim][combat]") {
    struct Case {
        Direction facing;
        TilePos offset;
        bool found;
    };
    const std::array cases{
        Case{Direction::E, {4, 0}, true},   Case{Direction::E, {3, 0}, false},
        Case{Direction::E, {10, 4}, true}, // 116 <= 120.78
        Case{Direction::E, {11, 0}, false}, Case{Direction::E, {10, 5}, false},
        Case{Direction::E, {8, 8}, false},  Case{Direction::E, {5, 5}, true},
        Case{Direction::E, {5, 6}, false},  Case{Direction::NE, {5, 0}, false},
    };
    for (const Case& c : cases) {
        INFO("facing " << int(c.facing) << " offset " << c.offset.x << "," << c.offset.y);
        World world = makeWorld();
        const TilePos from{5, 10};
        const EntityId<Unit> archer = place(world, kArcher, 0, from, c.facing);
        const EntityId<Unit> enemy = place(world, kMilitia, 1, {from.x + c.offset.x, from.y + c.offset.y});
        const auto found = find(world, archer);
        CHECK(found.has_value() == c.found);
        if (found.has_value()) {
            CHECK(*found == enemy);
        }
    }
}

// combat.md E4 C11: a warrior in range is always chosen over a civilian, whatever the draw.
TEST_CASE("A warrior in range is chosen before a civilian", "[sim][combat]") {
    World world = makeWorld();
    const EntityId<Unit> seeker = place(world, kMilitia, 0, {5, 5});
    place(world, kSerf, 1, {5, 6});
    const EntityId<Unit> warrior = place(world, kMilitia, 1, {6, 5});
    for (std::uint32_t nonce = 0; nonce < 64; ++nonce) {
        INFO("nonce " << nonce);
        CHECK(find(world, seeker, nonce) == warrior);
    }
}

// combat.md E4 C12: no candidate draws nothing, a single one still draws below(1).
TEST_CASE("findEnemy draws once per choice and never without candidates", "[sim][combat]") {
    World world = makeWorld();
    const EntityId<Unit> seeker = place(world, kMilitia, 0, {5, 5});
    place(world, kMilitia, 0, {6, 5}); // an ally is no candidate
    auto fresh = stream(7);
    const std::uint32_t first = fresh.nextU32();
    const std::uint32_t second = fresh.nextU32();

    auto rng = stream(7);
    CHECK_FALSE(findEnemy(world, seeker, rng).has_value());
    CHECK(rng.nextU32() == first);

    const EntityId<Unit> enemy = place(world, kSerf, 1, {4, 5});
    rng = stream(7);
    CHECK(findEnemy(world, seeker, rng) == enemy);
    CHECK(rng.nextU32() == second);
}

// combat.md E4 C15, S14: an object blocking the diagonal blocks the fight across it, not a straight one.
TEST_CASE("No fight across a diagonal blocked by a tree", "[sim][combat]") {
    {
        World world = makeWorld();
        const EntityId<Unit> seeker = place(world, kMilitia, 0, {2, 5});
        const EntityId<Unit> enemy = place(world, kMilitia, 1, {3, 6});
        CHECK(find(world, seeker) == enemy);
    }
    Terrain terrain(24, 24);
    terrain.setTileObject(3, 6, kDiagonalObject); // blocks (2, 5) -> (3, 6)
    World world = makeWorld(std::move(terrain));
    const EntityId<Unit> seeker = place(world, kMilitia, 0, {2, 5});
    place(world, kMilitia, 1, {3, 6});
    CHECK_FALSE(find(world, seeker).has_value());
    const EntityId<Unit> straight = place(world, kMilitia, 1, {2, 6});
    CHECK(find(world, seeker) == straight);
}

// ADR-0011 pkt 4 (Q2, combat.md E4 C13): slot s is checked in ticks 6 - s and 12 - s of the first 12.
TEST_CASE("A standing unit's enemy check falls on (tick + slot) mod 6", "[sim][combat]") {
    for (std::uint32_t slot = 0; slot < 8; ++slot) {
        const EntityId<Unit> id{.slot = slot, .generation = 1};
        const std::uint32_t first = 6 - slot % 6;
        for (std::uint32_t tick = 1; tick <= 12; ++tick) {
            INFO("slot " << slot << " tick " << tick);
            CHECK(kr::sim::enemyCheckDue(tick, id, 6) == (tick == first || tick == first + 6));
        }
    }
    CHECK_FALSE(kr::sim::enemyCheckDue(6, {}, 0)); // no combat data, no check
}

// combat.md E4 (enemyBlocksPush): an idle enemy warrior that sees the walker is not pushed; an ally is.
TEST_CASE("A walker does not push an enemy warrior that sees it", "[sim][combat]") {
    for (const bool enemies : {true, false}) {
        INFO("enemies " << enemies);
        World world = makeWorld();
        if (!enemies) {
            world.setAlliance(0, 1, kr::sim::Alliance::Ally);
            world.setAlliance(1, 0, kr::sim::Alliance::Ally);
        }
        const EntityId<Unit> walker = placeMember(world, kMilitia, 0, {2, 5});
        const EntityId<Unit> blocker = placeMember(world, kMilitia, 1, {3, 5});
        const std::array toEast{Direction::E, Direction::E};
        REQUIRE(world.walkUnit(walker, toEast));
        world.tick(); // the walker's wait count reaches the push threshold, 1
        world.tick();
        const Unit* unit = world.units().get(blocker);
        REQUIRE(unit != nullptr);
        CHECK(std::holds_alternative<kr::sim::WalkAction>(unit->action) == !enemies);
    }
}

// ADR-0011 pkt 2: the same seed and commands with two hostile groups in range give the same state.
TEST_CASE("Enemy checks between hostile groups are deterministic", "[sim][combat]") {
    const auto run = [](bool enemies) {
        World world = makeWorld();
        if (!enemies) {
            world.setAlliance(0, 1, kr::sim::Alliance::Ally);
            world.setAlliance(1, 0, kr::sim::Alliance::Ally);
        }
        const std::array marching{World::MemberPlacement{kMilitia, {2, 4}, 100},
                                  World::MemberPlacement{kMilitia, {2, 5}, 100},
                                  World::MemberPlacement{kMilitia, {2, 6}, 100}};
        const std::array standing{World::MemberPlacement{kMilitia, {7, 5}, 100},
                                  World::MemberPlacement{kMilitia, {9, 3}, 100},
                                  World::MemberPlacement{kArcher, {12, 7}, 100}};
        REQUIRE_FALSE(world.insertGroup(0, Direction::E, 3, marching).empty());
        REQUIRE_FALSE(world.insertGroup(1, Direction::W, 3, standing).empty());
        const std::vector<Direction> route(12, Direction::E);
        for (const World::MemberPlacement& member : marching) {
            REQUIRE(world.walkUnit(world.unitAt(member.tile), route));
        }
        for (int tick = 0; tick < 200; ++tick) {
            world.tick();
        }
        return kr::sim::test::hashOfState(world);
    };
    const std::uint64_t hash = run(true);
    CHECK(run(true) == hash);
    CHECK(run(false) != hash); // the checks took effect: the walkers held on their nodes
}
