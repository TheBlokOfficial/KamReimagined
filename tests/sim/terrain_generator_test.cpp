#include <kr/core/state_hasher.hpp>
#include <kr/sim/terrain_generator.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>

using kr::core::StateHasher;
using kr::sim::generateTerrain;
using kr::sim::Terrain;
using kr::sim::TerrainGenParams;
using kr::sim::TerrainKind;

namespace {

    std::uint64_t terrainHash(const Terrain& terrain) {
        StateHasher hasher;
        terrain.hashState(hasher);
        return hasher.value();
    }

    std::size_t countKind(const Terrain& terrain, TerrainKind kind) {
        const auto raw = static_cast<std::uint8_t>(kind);
        return static_cast<std::size_t>(std::count(terrain.kinds().begin(), terrain.kinds().end(), raw));
    }

}

TEST_CASE("generateTerrain sizes the vertex grid from the tile size", "[sim][terrain]") {
    const Terrain terrain = generateTerrain({.width = 20, .height = 12, .seed = 1});
    CHECK(terrain.width() == 20);
    CHECK(terrain.height() == 12);
    CHECK(terrain.heights().size() == std::size_t{21 * 13});
    CHECK(terrain.kinds().size() == std::size_t{21 * 13});
    CHECK(terrain.view().vertexIndex(20, 12) == std::size_t{21 * 13 - 1});
}

TEST_CASE("generateTerrain is deterministic for the same seed", "[sim][terrain]") {
    const TerrainGenParams params{.width = 32, .height = 24, .seed = 0xC0FFEEULL};
    const Terrain a = generateTerrain(params);
    const Terrain b = generateTerrain(params);
    CHECK(std::ranges::equal(a.heights(), b.heights()));
    CHECK(std::ranges::equal(a.kinds(), b.kinds()));
    CHECK(terrainHash(a) == terrainHash(b));
}

TEST_CASE("generateTerrain output is pinned for a small seed", "[sim][terrain]") {
    // Golden value: any change to the generator, the RNG or the hash layout changes it. Update it only on
    // purpose.
    const Terrain terrain = generateTerrain({.width = 16, .height = 16, .seed = 42});
    CHECK(terrainHash(terrain) == 0x3CA6087D21DE9CBBULL);
}

TEST_CASE("generateTerrain gives different terrain for different seeds", "[sim][terrain]") {
    const Terrain a = generateTerrain({.width = 32, .height = 32, .seed = 1});
    const Terrain b = generateTerrain({.width = 32, .height = 32, .seed = 2});
    CHECK(terrainHash(a) != terrainHash(b));
}

TEST_CASE("generateTerrain keeps heights in 0..100", "[sim][terrain]") {
    for (const std::uint64_t seed : {0ULL, 1ULL, 7ULL, 0xFFFFFFFFFFFFFFFFULL}) {
        const Terrain terrain = generateTerrain({.width = 64, .height = 48, .seed = seed});
        const auto [lo, hi] = std::ranges::minmax(terrain.heights());
        CHECK(hi <= Terrain::kMaxHeight);
        CHECK(hi > lo); // hills, not a flat plane
    }
}

TEST_CASE("generateTerrain 128x128 is deterministic and mostly grass with some stone", "[sim][terrain]") {
    const TerrainGenParams params{.width = 128, .height = 128, .seed = 20261018ULL};
    const Terrain a = generateTerrain(params);
    const Terrain b = generateTerrain(params);
    CHECK(terrainHash(a) == terrainHash(b));

    const std::size_t total = a.kinds().size();
    const std::size_t grass = countKind(a, TerrainKind::Grass);
    const std::size_t stone = countKind(a, TerrainKind::Stone);
    CHECK(grass + stone == total);
    CHECK(grass * 2 > total);
    CHECK(stone > 0);
}

TEST_CASE("generateTerrain extends the same landscape on a larger map", "[sim][terrain]") {
    const Terrain small = generateTerrain({.width = 16, .height = 16, .seed = 9});
    const Terrain large = generateTerrain({.width = 40, .height = 24, .seed = 9});
    bool same = true;
    for (std::int32_t y = 0; y <= small.height(); ++y) {
        for (std::int32_t x = 0; x <= small.width(); ++x) {
            same = same && small.heightAt(x, y) == large.heightAt(x, y) &&
                   small.kindAt(x, y) == large.kindAt(x, y);
        }
    }
    CHECK(same);
}
