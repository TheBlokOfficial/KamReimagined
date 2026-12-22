#include <kr/data/deposit_table.hpp>
#include <kr/map_stats/measure.hpp>
#include <kr/sim/placement.hpp>

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <optional>
#include <queue>
#include <utility>

namespace kr::map_stats {

    namespace {

        // Houses need gentler ground than walking does (KaM Remake's limits are 18 and 25 height units).
        constexpr std::int32_t kHouseSlopeLimit = 18;
        constexpr std::int32_t kDiagonalStep = 14;
        constexpr std::int32_t kStartSearch = 441; // spiral candidates of radius 10

        std::size_t cellIndex(std::int32_t x, std::int32_t y, std::int32_t width) {
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                   static_cast<std::size_t>(x);
        }

        // Smallest distance of a tile on or next to a marked one.
        std::int32_t nearest(const std::vector<std::int32_t>& distances, std::int32_t width,
                             std::int32_t height, const std::vector<std::uint8_t>& mask) {
            std::int32_t best = kUnreachable;
            for (std::int32_t y = 0; y < height; ++y) {
                for (std::int32_t x = 0; x < width; ++x) {
                    const std::int32_t distance = distances[cellIndex(x, y, width)];
                    if (distance == kUnreachable || (best != kUnreachable && distance >= best)) {
                        continue;
                    }
                    for (std::int32_t dy = -1; dy <= 1; ++dy) {
                        for (std::int32_t dx = -1; dx <= 1; ++dx) {
                            const std::int32_t nx = x + dx;
                            const std::int32_t ny = y + dy;
                            if (nx >= 0 && ny >= 0 && nx < width && ny < height &&
                                mask[cellIndex(nx, ny, width)] != 0) {
                                best = distance;
                            }
                        }
                    }
                }
            }
            return best;
        }

        void measureVertices(const MapInput& input, MapStats& stats) {
            const sim::Terrain& terrain = input.terrain;
            const auto isWater = [&](std::size_t kind) {
                return kind < input.kinds.kinds.size() && input.kinds.kinds[kind].water;
            };
            const auto heightOf = [&](std::int32_t x, std::int32_t y) {
                return sim::remakeHeightOf(terrain.heightAt(x, y));
            };
            const auto pair = [&](std::int32_t ax, std::int32_t ay, std::int32_t bx, std::int32_t by) {
                const auto a = static_cast<std::size_t>(terrain.kindAt(ax, ay));
                const auto b = static_cast<std::size_t>(terrain.kindAt(bx, by));
                const std::int32_t ha = heightOf(ax, ay);
                const std::int32_t hb = heightOf(bx, by);
                const auto diff = static_cast<std::size_t>(std::abs(ha - hb));
                ++stats.slopes[diff];
                if (a == b) {
                    ++stats.kindSlopes[a][diff];
                }
                if (isWater(a) != isWater(b)) {
                    ++stats.shoreLandHeights[static_cast<std::size_t>(isWater(a) ? hb : ha)];
                    ++stats.shoreWaterHeights[static_cast<std::size_t>(isWater(a) ? ha : hb)];
                    ++stats.shoreDiffs[diff];
                }
            };
            for (std::int32_t y = 0; y < terrain.vertexHeight(); ++y) {
                for (std::int32_t x = 0; x < terrain.vertexWidth(); ++x) {
                    ++stats.kindVertices[static_cast<std::size_t>(terrain.kindAt(x, y))];
                    if (x + 1 < terrain.vertexWidth()) {
                        pair(x, y, x + 1, y);
                    }
                    if (y + 1 < terrain.vertexHeight()) {
                        pair(x, y, x, y + 1);
                    }
                }
            }
        }

    }

    Adjacency kindAdjacency(const sim::Terrain& terrain) {
        Adjacency counts{};
        const auto touch = [&](sim::TerrainKind first, sim::TerrainKind second) {
            const auto a = static_cast<std::size_t>(first);
            const auto b = static_cast<std::size_t>(second);
            ++counts[a][b];
            if (a != b) {
                ++counts[b][a];
            }
        };
        for (std::int32_t y = 0; y < terrain.vertexHeight(); ++y) {
            for (std::int32_t x = 0; x < terrain.vertexWidth(); ++x) {
                if (x + 1 < terrain.vertexWidth()) {
                    touch(terrain.kindAt(x, y), terrain.kindAt(x + 1, y));
                }
                if (y + 1 < terrain.vertexHeight()) {
                    touch(terrain.kindAt(x, y), terrain.kindAt(x, y + 1));
                }
            }
        }
        return counts;
    }

    std::vector<std::int32_t> walkDistances(const sim::PassabilityCache& cache, sim::TilePos from) {
        const std::int32_t width = cache.width();
        const std::int32_t height = cache.height();
        std::vector<std::int32_t> distances(
            static_cast<std::size_t>(width) * static_cast<std::size_t>(height), kUnreachable);
        const auto walkable = [&](std::int32_t x, std::int32_t y) {
            return x >= 0 && y >= 0 && x < width && y < height &&
                   cache.passable(x, y, sim::Passability::Walk);
        };
        if (!walkable(from.x, from.y)) {
            return distances;
        }
        using Entry = std::pair<std::int32_t, std::size_t>; // distance, tile index
        std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
        distances[cellIndex(from.x, from.y, width)] = 0;
        open.emplace(0, cellIndex(from.x, from.y, width));
        while (!open.empty()) {
            const auto [distance, tile] = open.top();
            open.pop();
            if (distance > distances[tile]) {
                continue;
            }
            const sim::TilePos at{static_cast<std::int32_t>(tile % static_cast<std::size_t>(width)),
                                  static_cast<std::int32_t>(tile / static_cast<std::size_t>(width))};
            for (std::int32_t dy = -1; dy <= 1; ++dy) {
                for (std::int32_t dx = -1; dx <= 1; ++dx) {
                    const sim::TilePos to{at.x + dx, at.y + dy};
                    if ((dx == 0 && dy == 0) || !walkable(to.x, to.y) || !cache.canStepDiagonal(at, to)) {
                        continue;
                    }
                    const std::int32_t next = distance + (dx != 0 && dy != 0 ? kDiagonalStep : kStep);
                    const std::size_t index = cellIndex(to.x, to.y, width);
                    if (distances[index] == kUnreachable || next < distances[index]) {
                        distances[index] = next;
                        open.emplace(next, index);
                    }
                }
            }
        }
        return distances;
    }

    std::vector<std::uint32_t> patchSizes(std::int32_t width, std::int32_t height,
                                          std::span<const std::uint8_t> mask, std::int32_t reach) {
        std::vector<std::uint32_t> sizes;
        std::vector<std::uint8_t> seen(mask.size(), 0);
        std::vector<std::size_t> stack;
        for (std::size_t first = 0; first < mask.size(); ++first) {
            if (mask[first] == 0 || seen[first] != 0) {
                continue;
            }
            std::uint32_t size = 0;
            seen[first] = 1;
            stack.push_back(first);
            while (!stack.empty()) {
                const std::size_t tile = stack.back();
                stack.pop_back();
                ++size;
                const auto x = static_cast<std::int32_t>(tile % static_cast<std::size_t>(width));
                const auto y = static_cast<std::int32_t>(tile / static_cast<std::size_t>(width));
                for (std::int32_t ny = std::max(y - reach, 0); ny <= std::min(y + reach, height - 1); ++ny) {
                    for (std::int32_t nx = std::max(x - reach, 0); nx <= std::min(x + reach, width - 1);
                         ++nx) {
                        const std::size_t next = cellIndex(nx, ny, width);
                        if (mask[next] != 0 && seen[next] == 0) {
                            seen[next] = 1;
                            stack.push_back(next);
                        }
                    }
                }
            }
            sizes.push_back(size);
        }
        return sizes;
    }

    MapStats measureMap(const MapInput& input) {
        const sim::Terrain& terrain = input.terrain;
        const std::int32_t width = terrain.width();
        const std::int32_t height = terrain.height();
        MapStats stats;
        stats.width = width;
        stats.height = height;
        stats.adjacency = kindAdjacency(terrain);
        measureVertices(input, stats);

        sim::PassabilityCache cache;
        cache.rebuild(terrain, input.rules);

        const std::size_t tiles = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
        std::vector<std::uint8_t> buildable(tiles, 0);
        std::vector<std::uint8_t> water(tiles, 0);
        std::vector<std::uint8_t> trees(tiles, 0);
        std::array<std::vector<std::uint8_t>, kResources> deposits;
        deposits.fill(std::vector<std::uint8_t>(tiles, 0));
        for (std::int32_t y = 0; y < height; ++y) {
            for (std::int32_t x = 0; x < width; ++x) {
                const std::size_t tile = cellIndex(x, y, width);
                const sim::TileSurroundings ground =
                    sim::tileSurroundings(terrain, x, y, sim::HeightScale::Terrain);
                const bool clear =
                    ground.object == sim::Terrain::kNoObject || input.rules.canBeRemoved(ground.object);
                buildable[tile] =
                    clear && sim::tileRoadable(ground, input.rules) &&
                            sim::slopeBelow(ground.cornerHeights, ground.heightScale, kHouseSlopeLimit)
                        ? 1
                        : 0;
                water[tile] = cache.passable(x, y, sim::Passability::Fish) ? 1 : 0;
                trees[tile] = input.trees.startAge(ground.object) != 0 ? 1 : 0;
                if (const std::optional<data::Deposit> deposit = sim::decodeDeposit(ground.deposit);
                    deposit && !deposit->exhausted) {
                    deposits[static_cast<std::size_t>(deposit->resource)][tile] = 1;
                }
                stats.walkableTiles += cache.passable(x, y, sim::Passability::Walk) ? 1U : 0U;
                stats.buildableTiles += buildable[tile];
                stats.waterTiles += water[tile];
                stats.treeTiles += trees[tile];
            }
        }
        // Forests are planted with gaps, so trees one free tile apart still make one forest.
        stats.forestPatches = patchSizes(width, height, trees, 2);
        for (std::size_t resource = 0; resource < kResources; ++resource) {
            stats.depositPatches[resource] = patchSizes(width, height, deposits[resource]);
        }

        for (const sim::TilePos wanted : input.starts) {
            const std::optional<sim::TilePos> place = sim::findPlace(
                wanted, width, height,
                [&](sim::TilePos tile) { return cache.passable(tile.x, tile.y, sim::Passability::Walk); },
                kStartSearch);
            StartStats start;
            start.tile = place.value_or(wanted);
            stats.starts.push_back(std::move(start));
        }
        for (StartStats& start : stats.starts) {
            const std::vector<std::int32_t> distances = walkDistances(cache, start.tile);
            for (std::size_t tile = 0; tile < tiles; ++tile) {
                for (std::size_t radius = 0; radius < kRadii.size(); ++radius) {
                    if (buildable[tile] != 0 && distances[tile] != kUnreachable &&
                        distances[tile] <= kRadii[radius] * kStep) {
                        ++start.buildableWithin[radius];
                    }
                }
            }
            for (std::size_t resource = 0; resource < kResources; ++resource) {
                start.toDeposit[resource] = nearest(distances, width, height, deposits[resource]);
            }
            start.toWater = nearest(distances, width, height, water);
            for (const StartStats& other : stats.starts) {
                const bool onMap = terrain.containsTile(other.tile.x, other.tile.y);
                start.toStarts.push_back(onMap ? distances[cellIndex(other.tile.x, other.tile.y, width)]
                                               : kUnreachable);
            }
        }
        return stats;
    }

}
