#include <kr/core/state_hasher.hpp>
#include <kr/sim/terrain_generator.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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

    // Vertices whose renderer light numerator H - (H_south + H_west) / 2 is at least 8.5 height units (5 on
    // Remake's 0..100 scale) in magnitude, i.e. visibly lit or shaded. Compared doubled to stay in integers.
    std::size_t countVisiblySloped(const Terrain& terrain) {
        std::size_t count = 0;
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 1; x <= terrain.width(); ++x) {
                const std::int32_t doubled =
                    2 * terrain.heightAt(x, y) - terrain.heightAt(x, y + 1) - terrain.heightAt(x - 1, y);
                count += (doubled >= 17 || doubled <= -17) ? 1U : 0U;
            }
        }
        return count;
    }

    // Shape of a generated landscape, in percent of the vertices or tiles.
    struct ReliefStats {
        int maxHeight = 0;
        std::size_t highPercent = 0;     // vertices above 128
        std::size_t lowPercent = 0;      // vertices below 80: plains for building
        std::size_t hills = 0;           // separate high areas (4-connected, height > 128, >= 12 vertices)
        std::size_t walkablePercent = 0; // all-Grass tiles whose corner heights spread less than 43
    };

    // Remake's walkable slope limit of 25 on 0..100 heights, scaled by 17 / 10.
    constexpr int kWalkableSpread = 43;
    constexpr int kHillLevel = 128;
    constexpr std::size_t kMinHillVertices = 12;

    std::size_t countHills(const Terrain& terrain) {
        const std::int32_t vw = terrain.width() + 1;
        const std::int32_t vh = terrain.height() + 1;
        std::vector<bool> seen(static_cast<std::size_t>(vw) * static_cast<std::size_t>(vh), false);
        std::size_t hills = 0;
        for (std::int32_t start = 0; start < vw * vh; ++start) {
            if (seen[static_cast<std::size_t>(start)] ||
                terrain.heightAt(start % vw, start / vw) <= kHillLevel) {
                continue;
            }
            std::vector<std::int32_t> stack{start};
            seen[static_cast<std::size_t>(start)] = true;
            std::size_t size = 0;
            while (!stack.empty()) {
                const std::int32_t at = stack.back();
                stack.pop_back();
                ++size;
                const std::int32_t x = at % vw;
                const std::int32_t y = at / vw;
                for (const auto& [dx, dy] :
                     {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                    const std::int32_t nx = x + dx;
                    const std::int32_t ny = y + dy;
                    const std::int32_t next = ny * vw + nx;
                    if (nx < 0 || ny < 0 || nx >= vw || ny >= vh || seen[static_cast<std::size_t>(next)] ||
                        terrain.heightAt(nx, ny) <= kHillLevel) {
                        continue;
                    }
                    seen[static_cast<std::size_t>(next)] = true;
                    stack.push_back(next);
                }
            }
            hills += size >= kMinHillVertices ? 1U : 0U;
        }
        return hills;
    }

    ReliefStats reliefStats(const Terrain& terrain) {
        ReliefStats stats;
        std::size_t high = 0;
        std::size_t low = 0;
        for (const std::uint8_t h : terrain.heights()) {
            stats.maxHeight = std::max(stats.maxHeight, int{h});
            high += h > kHillLevel ? 1U : 0U;
            low += h < 80 ? 1U : 0U;
        }
        const std::size_t vertices = terrain.heights().size();
        stats.highPercent = high * 100 / vertices;
        stats.lowPercent = low * 100 / vertices;
        stats.hills = countHills(terrain);

        std::size_t grassTiles = 0;
        std::size_t walkable = 0;
        for (std::int32_t y = 0; y < terrain.height(); ++y) {
            for (std::int32_t x = 0; x < terrain.width(); ++x) {
                const std::array<std::pair<std::int32_t, std::int32_t>, 4> corners{
                    std::pair{x, y}, std::pair{x + 1, y}, std::pair{x, y + 1}, std::pair{x + 1, y + 1}};
                bool grass = true;
                int lo = 255;
                int hi = 0;
                for (const auto& [cx, cy] : corners) {
                    grass = grass && terrain.kindAt(cx, cy) == TerrainKind::Grass;
                    lo = std::min(lo, int{terrain.heightAt(cx, cy)});
                    hi = std::max(hi, int{terrain.heightAt(cx, cy)});
                }
                if (grass) {
                    ++grassTiles;
                    walkable += hi - lo < kWalkableSpread ? 1U : 0U;
                }
            }
        }
        stats.walkablePercent = grassTiles == 0 ? 0 : walkable * 100 / grassTiles;
        return stats;
    }

    // Coarse top-down map: one character per 2x4 vertices, '#' for Stone, otherwise a height band.
    std::string asciiPreview(const Terrain& terrain) {
        constexpr std::string_view kBands = " .:-=+*%@&";
        std::string out;
        for (std::int32_t y = 0; y <= terrain.height(); y += 4) {
            for (std::int32_t x = 0; x <= terrain.width(); x += 2) {
                out += terrain.kindAt(x, y) == TerrainKind::Stone
                           ? '#'
                           : kBands[static_cast<std::size_t>(terrain.heightAt(x, y) * 10 / 256)];
            }
            out += '\n';
        }
        return out;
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
    CHECK(terrainHash(terrain) == 0x7EAF'84E1'AB03'2358ULL); // hash layout with ground and target
}

TEST_CASE("generateTerrain gives different terrain for different seeds", "[sim][terrain]") {
    const Terrain a = generateTerrain({.width = 32, .height = 32, .seed = 1});
    const Terrain b = generateTerrain({.width = 32, .height = 32, .seed = 2});
    CHECK(terrainHash(a) != terrainHash(b));
}

TEST_CASE("generateTerrain varies the heights", "[sim][terrain]") {
    for (const std::uint64_t seed : {0ULL, 1ULL, 7ULL, 0xFFFFFFFFFFFFFFFFULL}) {
        const Terrain terrain = generateTerrain({.width = 64, .height = 48, .seed = seed});
        const auto [lo, hi] = std::ranges::minmax(terrain.heights());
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

TEST_CASE("generateTerrain 128x128 has KaM-like relief and stone areas", "[sim][terrain]") {
    for (const std::uint64_t seed : {1ULL, 20261018ULL, 0xDEADBEEFULL}) {
        CAPTURE(seed);
        const Terrain terrain = generateTerrain({.width = 128, .height = 128, .seed = seed});
        const std::size_t total = terrain.kinds().size();

        const std::size_t stone = countKind(terrain, TerrainKind::Stone);
        CHECK(stone * 100 >= total * 5);
        CHECK(stone * 100 <= total * 20);

        const auto [lo, hi] = std::ranges::minmax(terrain.heights());
        CHECK(hi - lo >= 100);

        CHECK(countVisiblySloped(terrain) * 100 >= total * 5);
    }
}

TEST_CASE("generateTerrain default map is hilly with plains to build on", "[sim][terrain]") {
    // The game's default world: 128x128, seed 1 (game::kDefaultMapSeed).
    const Terrain terrain = generateTerrain({.width = 128, .height = 128, .seed = 1});
    const ReliefStats stats = reliefStats(terrain);
    CHECK(stats.maxHeight >= 230);
    CHECK(stats.highPercent >= 15);
    CHECK(stats.lowPercent >= 30);
    CHECK(stats.hills >= 3);
    CHECK(stats.walkablePercent >= 85);
}

TEST_CASE("generateTerrain ASCII preview", "[.preview]") {
    // Hidden: run `kr_sim_tests "[.preview]"` to eyeball the landscape shape after tuning the generator.
    for (const std::uint64_t seed : {1ULL, 2ULL, 3ULL, 4ULL, 5ULL, 20261018ULL, 0xDEADBEEFULL}) {
        const Terrain terrain = generateTerrain({.width = 128, .height = 128, .seed = seed});
        const std::size_t total = terrain.kinds().size();
        const auto [lo, hi] = std::ranges::minmax(terrain.heights());
        if (seed == 1ULL) {
            std::cout << asciiPreview(terrain);
        }
        const ReliefStats stats = reliefStats(terrain);
        std::cout << "seed " << seed << ": stone % " << countKind(terrain, TerrainKind::Stone) * 100 / total
                  << ", sloped % " << countVisiblySloped(terrain) * 100 / total << ", heights " << int{lo}
                  << ".." << int{hi} << ", >128 % " << stats.highPercent << ", <80 % " << stats.lowPercent
                  << ", hills " << stats.hills << ", walkable grass % " << stats.walkablePercent << '\n';
    }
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
