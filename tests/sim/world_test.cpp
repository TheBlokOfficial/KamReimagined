#include <kr/core/state_hasher.hpp>
#include <kr/sim/terrain_generator.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

using kr::core::StateHasher;
using kr::sim::generateTerrain;
using kr::sim::Terrain;
using kr::sim::World;

namespace {

    constexpr std::uint64_t kSeed = 1; // a fixed match seed

    std::uint64_t worldHash(const World& world) {
        StateHasher hasher;
        world.hashState(hasher);
        return hasher.value();
    }

    // 8x6 tiles = 9x7 vertices, flat (height 0) Grass.
    World flatWorld() {
        return World(Terrain(8, 6), kSeed);
    }

}

TEST_CASE("World starts at tick 0 with no dirty terrain", "[sim][world]") {
    const World world = flatWorld();
    CHECK(world.tickCount() == 0);
    CHECK(world.lastTerrainDirty().empty());
}

TEST_CASE("World tick without commands advances the tick and reports nothing", "[sim][world]") {
    World world = flatWorld();
    world.tick();
    world.tick();
    CHECK(world.tickCount() == 2);
    CHECK(world.lastTerrainDirty().empty());
}

TEST_CASE("World hash covers tick and terrain", "[sim][world]") {
    const auto make = [] { return World(generateTerrain({.width = 16, .height = 16, .seed = 5}), kSeed); };
    World a = make();
    World b = make();
    CHECK(worldHash(a) == worldHash(b));

    a.tick();
    CHECK(worldHash(a) != worldHash(b));
    b.tick();
    CHECK(worldHash(a) == worldHash(b));

    a.terrainState().setHeight(8, 8, a.terrain().heightAt(8, 8) == 255 ? 254 : 255);
    a.tick();
    b.tick();
    CHECK(worldHash(a) != worldHash(b));
}
