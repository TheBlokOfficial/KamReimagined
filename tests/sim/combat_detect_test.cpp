#include <kr/core/random.hpp>
#include <kr/data/combat_rules.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/data/unit_types.hpp>
#include <kr/sim/combat_detect.hpp>
#include <kr/sim/rng_domain.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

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

    World makeWorld(Terrain terrain = Terrain(24, 24)) {
        kr::sim::UnitDefinitions definitions;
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
        definitions.stats.resize(3);
        return World(std::move(terrain), kSeed, {}, std::move(definitions), passabilityRules());
    }

    // The shipped combat.json ranges (combat.md §4 S3, E4): melee 1 / 1.42 from 0.5, ranged 4..10.99.
    kr::data::CombatRules rules() {
        kr::data::CombatRules combat;
        combat.melee.searchRange100 = 100;
        combat.melee.diagonalSearchRange100 = 142;
        combat.melee.keepRange100 = 142;
        combat.melee.minRange100 = 50;
        combat.melee.stormSearchRange100 = 142;
        combat.ranged.minRange100 = 400;
        combat.ranged.maxRange100 = 1099;
        return combat;
    }

    kr::core::RandomStream stream(std::uint32_t nonce) {
        return kr::core::RandomStream({.seed = kSeed,
                                       .domain = static_cast<std::uint16_t>(kr::sim::RngDomain::Combat),
                                       .nonce = nonce});
    }

    EntityId<Unit> place(World& world, UnitType type, std::uint8_t owner, TilePos tile,
                         Direction direction = Direction::S) {
        const EntityId<Unit> id = world.insertUnit(type, owner, tile, direction, 100);
        REQUIRE_FALSE(id.empty());
        return id;
    }

    std::optional<EntityId<Unit>> find(const World& world, EntityId<Unit> seeker, std::uint32_t nonce = 0) {
        auto rng = stream(nonce);
        return findEnemy(world, seeker, rules(), rng);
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
    CHECK_FALSE(findEnemy(world, seeker, rules(), rng).has_value());
    CHECK(rng.nextU32() == first);

    const EntityId<Unit> enemy = place(world, kSerf, 1, {4, 5});
    rng = stream(7);
    CHECK(findEnemy(world, seeker, rules(), rng) == enemy);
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
