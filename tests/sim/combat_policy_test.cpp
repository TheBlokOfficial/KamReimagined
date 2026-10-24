#include <kr/sim/combat_policy.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

using kr::sim::Alliance;
using kr::sim::isEnemy;
using kr::sim::kMaxPlayers;
using kr::sim::kNatureOwner;
using kr::sim::Terrain;
using kr::sim::World;

namespace {

    constexpr std::uint64_t kSeed = 5; // a fixed match seed

    World makeWorld() {
        return World(Terrain(4, 4), kSeed);
    }

}

// combat-alliances.md §2, §5: without SET_ALLIANCE every two different hands are enemies, a hand its own
// ally.
TEST_CASE("Different hands start as enemies, each hand its own ally", "[sim][combat]") {
    World world = makeWorld();
    for (std::uint8_t hand = 0; hand < kMaxPlayers; ++hand) {
        for (std::uint8_t other = 0; other < kMaxPlayers; ++other) {
            INFO(int{hand} << " -> " << int{other});
            CHECK(isEnemy(world, hand, other) == (hand != other));
        }
    }
    world.setAlliance(3, 3, Alliance::Enemy);
    CHECK_FALSE(isEnemy(world, 3, 3));
}

// combat-alliances.md §3, TCK20: hand 0 sees 1 as an enemy while 1 sees 0 as an ally.
TEST_CASE("An alliance is one-sided: each hand reads its own row", "[sim][combat]") {
    World world = makeWorld();
    world.setAlliance(1, 0, Alliance::Ally);
    CHECK(isEnemy(world, 0, 1));
    CHECK_FALSE(isEnemy(world, 1, 0));
    world.setAlliance(1, 0, Alliance::Enemy);
    CHECK(isEnemy(world, 1, 0));
}

// Out-of-range hands are ignored, so a stray command cannot corrupt a row.
TEST_CASE("setAlliance ignores hands outside the player range", "[sim][combat]") {
    World world = makeWorld();
    world.setAlliance(27, 0, Alliance::Ally);
    world.setAlliance(0, 27, Alliance::Ally);
    world.setAlliance(255, 0, Alliance::Ally);
    CHECK(isEnemy(world, 0, 1));
    CHECK(world.alliance(0, 27) == Alliance::Ally);
}

// combat-alliances.md §4: animals are friendly both ways, whatever the hands think of each other.
TEST_CASE("Animals are never enemies and have none", "[sim][combat]") {
    const World world = makeWorld();
    for (std::uint8_t hand = 0; hand < kMaxPlayers; ++hand) {
        INFO(int{hand});
        CHECK_FALSE(isEnemy(world, hand, kNatureOwner));
        CHECK_FALSE(isEnemy(world, kNatureOwner, hand));
    }
    CHECK_FALSE(isEnemy(world, kNatureOwner, kNatureOwner));
}
