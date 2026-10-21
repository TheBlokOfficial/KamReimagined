#include <kr/core/state_hasher.hpp>
#include <kr/sim/terrain_generator.hpp>
#include <kr/sim/world.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

using kr::core::StateHasher;
using kr::sim::AdjustVertexHeight;
using kr::sim::generateTerrain;
using kr::sim::SetVertexHeight;
using kr::sim::SetVertexKind;
using kr::sim::Terrain;
using kr::sim::TerrainDirty;
using kr::sim::TerrainDirtyMask;
using kr::sim::TerrainKind;
using kr::sim::VertexRect;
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

TEST_CASE("Commands apply only on the next tick", "[sim][world]") {
    World world = flatWorld();
    world.enqueue(SetVertexHeight{.x = 3, .y = 2, .height = 40});
    CHECK(world.terrain().heightAt(3, 2) == 0);

    world.tick();
    CHECK(world.terrain().heightAt(3, 2) == 40);
    CHECK(world.lastTerrainDirty() == TerrainDirty{.rect = {3, 2, 4, 3}, .mask = TerrainDirtyMask::Height});

    world.tick(); // the queue was drained, so the next tick is clean
    CHECK(world.lastTerrainDirty().empty());
}

TEST_CASE("SetVertexKind changes the kind and marks Kind", "[sim][world]") {
    World world = flatWorld();
    world.enqueue(SetVertexKind{.x = 8, .y = 6, .kind = TerrainKind::Stone});
    world.tick();
    CHECK(world.terrain().kindAt(8, 6) == TerrainKind::Stone);
    CHECK(world.lastTerrainDirty() == TerrainDirty{.rect = {8, 6, 9, 7}, .mask = TerrainDirtyMask::Kind});
}

TEST_CASE("AdjustVertexHeight adds the delta and clamps to 0..255", "[sim][world]") {
    World world = flatWorld();
    world.enqueue(AdjustVertexHeight{.x = 1, .y = 1, .delta = 30});
    world.enqueue(AdjustVertexHeight{.x = 1, .y = 1, .delta = 25});
    world.enqueue(AdjustVertexHeight{.x = 2, .y = 1, .delta = 1000});
    world.enqueue(AdjustVertexHeight{.x = 3, .y = 1, .delta = -5});
    world.enqueue(AdjustVertexHeight{.x = 4, .y = 1, .delta = INT32_MAX});
    world.tick();
    CHECK(world.terrain().heightAt(1, 1) == 55);
    CHECK(world.terrain().heightAt(2, 1) == 255);
    CHECK(world.terrain().heightAt(3, 1) == 0); // clamped at 0: unchanged, so not dirty
    CHECK(world.terrain().heightAt(4, 1) == 255);
    CHECK(world.lastTerrainDirty() == TerrainDirty{.rect = {1, 1, 5, 2}, .mask = TerrainDirtyMask::Height});

    world.enqueue(AdjustVertexHeight{.x = 2, .y = 1, .delta = INT32_MIN});
    world.tick();
    CHECK(world.terrain().heightAt(2, 1) == 0);
}

TEST_CASE("Commands apply in enqueue order", "[sim][world]") {
    World world = flatWorld();
    world.enqueue(SetVertexHeight{.x = 0, .y = 0, .height = 10});
    world.enqueue(AdjustVertexHeight{.x = 0, .y = 0, .delta = 5});
    world.enqueue(SetVertexHeight{.x = 0, .y = 0, .height = 70});
    world.enqueue(AdjustVertexHeight{.x = 0, .y = 0, .delta = -20});
    world.tick();
    CHECK(world.terrain().heightAt(0, 0) == 50);
}

TEST_CASE("Several commands in one tick merge into one dirty rect and mask", "[sim][world]") {
    World world = flatWorld();
    world.enqueue(SetVertexHeight{.x = 2, .y = 5, .height = 10});
    world.enqueue(SetVertexKind{.x = 6, .y = 1, .kind = TerrainKind::Sand});
    world.enqueue(AdjustVertexHeight{.x = 4, .y = 3, .delta = 7});
    world.tick();
    CHECK(world.lastTerrainDirty() ==
          TerrainDirty{.rect = {2, 1, 7, 6}, .mask = TerrainDirtyMask::Height | TerrainDirtyMask::Kind});
}

TEST_CASE("Out-of-range commands are ignored", "[sim][world]") {
    World world = flatWorld();
    const std::uint64_t before = worldHash(world);
    world.enqueue(SetVertexHeight{.x = -1, .y = 0, .height = 10});
    world.enqueue(SetVertexHeight{.x = 9, .y = 0, .height = 10}); // vertices are 0..8
    world.enqueue(SetVertexHeight{.x = 0, .y = 7, .height = 10}); // vertices are 0..6
    world.enqueue(AdjustVertexHeight{.x = 0, .y = -1, .delta = 5});
    world.enqueue(AdjustVertexHeight{.x = INT32_MAX, .y = INT32_MIN, .delta = 5});
    world.enqueue(SetVertexKind{.x = 100, .y = 0, .kind = TerrainKind::Stone});
    world.enqueue(SetVertexKind{.x = 0, .y = 0, .kind = static_cast<TerrainKind>(30)});
    world.tick();
    CHECK(world.lastTerrainDirty().empty());

    // Only the tick counter differs from a world that ticked without commands.
    World reference = flatWorld();
    reference.tick();
    CHECK(worldHash(world) == worldHash(reference));
    CHECK(worldHash(world) != before);
}

TEST_CASE("Writes that change nothing are not dirty", "[sim][world]") {
    World world = flatWorld();
    world.enqueue(SetVertexHeight{.x = 1, .y = 1, .height = 0});
    world.enqueue(SetVertexKind{.x = 1, .y = 1, .kind = TerrainKind::Grass});
    world.enqueue(AdjustVertexHeight{.x = 1, .y = 1, .delta = 0});
    world.tick();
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

    a.enqueue(AdjustVertexHeight{.x = 8, .y = 8, .delta = a.terrain().heightAt(8, 8) == 255 ? -1 : 1});
    a.tick();
    b.tick();
    CHECK(worldHash(a) != worldHash(b));
}
