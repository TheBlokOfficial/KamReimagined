#include "game_packs.hpp"

#include <kr/mapgen/generate.hpp>
#include <kr/mapgen/sketch.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace kr;
using namespace kr::mapgen;

// No grid may be fixed to the map. The density of a mask, taken over many seeds at the same columns (and
// rows) and stripped of its slow trend, is folded onto every period from 4 tiles to a quarter of the measured
// window. A lattice leaves some phase of its period fuller than the rest. How far the fullest phase may
// stand out by chance is found by shifting every map by its own random offset and folding again.
namespace {

    constexpr std::int32_t kSeeds = 300;
    constexpr std::int32_t kShuffles = 200;
    constexpr std::array<std::int32_t, 3> kSizes{128, 192, 256};

    // One map's marked tiles per column and per row, counted over the middle of the other axis.
    using Profile = std::array<std::vector<std::int32_t>, 2>;
    using Masks = std::vector<Profile>; // by mask

    std::int32_t marginOf(std::int32_t size) {
        return size / 8;
    }

    template <typename Marked> Profile profile(std::int32_t size, const Marked& marked) {
        Profile result{std::vector<std::int32_t>(static_cast<std::size_t>(size)),
                       std::vector<std::int32_t>(static_cast<std::size_t>(size))};
        const std::int32_t margin = marginOf(size);
        for (std::int32_t y = 0; y < size; ++y) {
            for (std::int32_t x = 0; x < size; ++x) {
                if (!marked(x, y)) {
                    continue;
                }
                if (y >= margin && y < size - margin) {
                    ++result[0][static_cast<std::size_t>(x)];
                }
                if (x >= margin && x < size - margin) {
                    ++result[1][static_cast<std::size_t>(y)];
                }
            }
        }
        return result;
    }

    // Calls `make` for every seed on all cores.
    std::vector<Masks> overSeeds(const std::function<Masks(std::uint64_t)>& make) {
        std::vector<Masks> result(kSeeds);
        std::atomic<std::int32_t> next{0};
        std::vector<std::thread> workers;
        for (std::uint32_t w = 0; w < std::max(std::thread::hardware_concurrency(), 1U); ++w) {
            workers.emplace_back([&] {
                for (std::int32_t seed = next++; seed < kSeeds; seed = next++) {
                    result[static_cast<std::size_t>(seed)] = make(static_cast<std::uint64_t>(seed) + 1);
                }
            });
        }
        for (std::thread& worker : workers) {
            worker.join();
        }
        return result;
    }

    struct Verdict {
        double observed = 0; // the farthest any phase of any fold stands out, in units of its usual value
        double limit = 0;    // the 99th percentile of the same under random shifts
        std::string worst;   // mask, axis and period of the observed value
    };

    Verdict fold(std::int32_t size, const std::vector<Masks>& maps) {
        const std::int32_t first = marginOf(size);
        const std::int32_t window = size - 2 * first;
        std::mt19937 random(1);
        std::vector<std::array<std::int32_t, 2>> offsets(maps.size() * kShuffles);
        for (auto& offset : offsets) {
            offset = {static_cast<std::int32_t>(random() % 100'000),
                      static_cast<std::int32_t>(random() % 100'000)};
        }
        std::vector<double> shuffled(kShuffles, 0);
        Verdict verdict;
        for (std::size_t mask = 0; mask < maps.front().size(); ++mask) {
            for (std::size_t axis = 0; axis < 2; ++axis) {
                for (std::int32_t period = 4; period <= window / 4; ++period) {
                    const auto p = static_cast<std::size_t>(period);
                    std::vector<double> sums(maps.size() * p, 0);
                    std::vector<double> counts(p, 0);
                    for (std::int32_t x = first; x < first + window; ++x) {
                        counts[static_cast<std::size_t>(x % period)] += static_cast<double>(maps.size());
                    }
                    for (std::size_t m = 0; m < maps.size(); ++m) {
                        const std::vector<std::int32_t>& d = maps[m][mask][axis];
                        for (std::int32_t x = first; x < first + window; ++x) {
                            // A centred mean over one whole period holds no part of that period, so taking
                            // it away removes the trend and leaves the lattice.
                            const std::int32_t half = period / 2;
                            double trend = 0;
                            for (std::int32_t k = -half; k <= half; ++k) {
                                const double weight = period % 2 == 0 && std::abs(k) == half ? 0.5 : 1.0;
                                trend += weight * d[static_cast<std::size_t>(std::clamp(x + k, 0, size - 1))];
                            }
                            sums[m * p + static_cast<std::size_t>(x % period)] +=
                                d[static_cast<std::size_t>(x)] - trend / period;
                        }
                    }
                    std::vector<double> folded(p);
                    const auto deviation = [&](std::int32_t shuffle) {
                        std::ranges::fill(folded, 0.0);
                        for (std::size_t m = 0; m < maps.size(); ++m) {
                            const auto shift = static_cast<std::size_t>(
                                shuffle < 0
                                    ? 0
                                    : offsets[static_cast<std::size_t>(shuffle) * maps.size() + m][axis] %
                                          period);
                            for (std::size_t r = 0; r < p; ++r) {
                                folded[(r + shift) % p] += sums[m * p + r];
                            }
                        }
                        double farthest = 0;
                        for (std::size_t r = 0; r < p; ++r) {
                            farthest = std::max(farthest, std::abs(folded[r]) / counts[r]);
                        }
                        return farthest;
                    };
                    std::vector<double> chance(kShuffles);
                    double usual = 0;
                    for (std::int32_t s = 0; s < kShuffles; ++s) {
                        chance[static_cast<std::size_t>(s)] = deviation(s);
                        usual += chance[static_cast<std::size_t>(s)] / kShuffles;
                    }
                    if (usual <= 0) {
                        continue;
                    }
                    for (std::size_t s = 0; s < kShuffles; ++s) {
                        shuffled[s] = std::max(shuffled[s], chance[s] / usual);
                    }
                    const double here = deviation(-1) / usual;
                    if (here > verdict.observed) {
                        verdict.observed = here;
                        verdict.worst = "mask " + std::to_string(mask) + (axis == 0 ? " columns" : " rows") +
                                        " period " + std::to_string(period);
                    }
                }
            }
        }
        std::ranges::sort(shuffled);
        verdict.limit = shuffled[kShuffles * 99 / 100];
        return verdict;
    }

    // High stone and rough ground, as a pass would cut them out of the fields.
    Masks sketchMasks(const Sketch& sketch) {
        const auto side = static_cast<std::size_t>(sketch.width) + 1;
        const auto above = [&](const std::vector<std::uint8_t>& field) {
            return profile(sketch.width, [&](std::int32_t x, std::int32_t y) {
                return field[static_cast<std::size_t>(y) * side + static_cast<std::size_t>(x)] > 150;
            });
        };
        return {above(sketch.stone), above(sketch.rough)};
    }

    // Places on a square lattice with outlines left straight: what the test has to see.
    Sketch squareSketch(std::uint64_t seed, std::int32_t size) {
        constexpr std::int32_t kCell = 24;
        std::mt19937 random(static_cast<std::uint32_t>(seed));
        Sketch sketch{.width = size, .height = size, .spacing = kCell};
        for (std::int32_t y = -kCell / 2; y <= size + kCell; y += kCell) {
            for (std::int32_t x = -kCell / 2; x <= size + kCell; x += kCell) {
                const auto stone = static_cast<std::int32_t>(random() % 256);
                const auto rough = static_cast<std::int32_t>(random() % 256);
                sketch.places.push_back({.centre = {x * kSub, y * kSub}, .stone = stone, .rough = rough});
            }
        }
        blendSketch(sketch, seed, 0, 0);
        return sketch;
    }

}

TEST_CASE("No grid shows in the sketch or in finished maps", "[mapgen][slow]") {
    if (content::testing::gamePackDir().empty()) {
        SKIP("game data packs are not built");
    }
    const std::filesystem::path packs = content::testing::gamePackDir();
    const auto sim = content::loadSimData(KR_GAME_DATA_DIR, packs);
    REQUIRE(sim.ok());
    const auto imported = content::loadImportData(KR_GAME_DATA_DIR, packs, *sim.data);
    REQUIRE(imported.ok());
    const auto numbers = loadGeneratorNumbers(KR_GAME_DATA_DIR);
    REQUIRE(numbers.ok());
    const GeneratorRules rules{.sim = *sim.data, .import = *imported.data, .numbers = numbers.numbers};

    for (const std::int32_t size : kSizes) {
        CAPTURE(size);
        const Verdict square =
            fold(size, overSeeds([&](std::uint64_t seed) { return sketchMasks(squareSketch(seed, size)); }));
        const Verdict sketch = fold(size, overSeeds([&](std::uint64_t seed) {
                                        Sketch drawn = drawSketch(seed, 0, size, size);
                                        blendSketch(drawn, seed, 0);
                                        return sketchMasks(drawn);
                                    }));
        const Verdict finished =
            fold(size, overSeeds([&](std::uint64_t seed) {
                     const std::int32_t players = size == 128 ? 2 : (size == 192 ? 4 : 8);
                     const GenerateResult result =
                         generate({.seed = seed, .players = players, .teams = 2, .size = size}, rules);
                     const sim::Terrain& terrain = result.map->map.terrain;
                     const auto kinds = [&](auto&& wanted) {
                         return profile(size, [&](std::int32_t x, std::int32_t y) {
                             return wanted(terrain.kindAt(x, y));
                         });
                     };
                     using enum sim::TerrainKind;
                     return Masks{kinds([](sim::TerrainKind k) {
                                      return k == Stone || k == IronMount || k == GoldMount || k == Iron ||
                                             k == Gold;
                                  }),
                                  kinds([](sim::TerrainKind k) { return k == Water; }),
                                  profile(size,
                                          [&](std::int32_t x, std::int32_t y) {
                                              return terrain.objectAt(x, y) != sim::Terrain::kNoObject;
                                          }),
                                  kinds([](sim::TerrainKind k) { return k == Dirt || k == GrassDirt; })};
                 }));
        WARN("size " << size << ": square grid " << square.observed << " over " << square.limit << " ("
                     << square.worst << "), sketch " << sketch.observed << " over " << sketch.limit << " ("
                     << sketch.worst << "), finished maps " << finished.observed << " over " << finished.limit
                     << " (" << finished.worst << ")");
        CHECK(square.observed > square.limit);
        CHECK(sketch.observed <= sketch.limit);
        CHECK(finished.observed <= finished.limit);
    }
}
