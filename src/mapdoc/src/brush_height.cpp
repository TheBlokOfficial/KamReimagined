#include "brush_height.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <utility>

namespace kr::mapdoc {

    namespace {

        // Heights move in steps of this many milliseconds, whatever the length of the samples.
        constexpr std::int32_t kTickMs = 10;
        constexpr std::int32_t kWeightOne = 1 << 16;
        // Progress is weight * units per second * milliseconds; this much of it is one height unit.
        constexpr std::int64_t kUnitProgress = std::int64_t{kWeightOne} * 1000;
        constexpr std::int32_t kMaxHeight = sim::Terrain::kMaxHeight;

        struct Dab {
            sim::TilePos at;
            std::uint32_t index = 0;
            std::int32_t weight = kWeightOne; // Q16, the share of the full speed
        };

        // The largest value in 0..limit that `fits`, which holds up to some value and not above it.
        template <class Predicate> std::uint64_t largest(std::uint64_t limit, Predicate&& fits) {
            std::uint64_t low = 0;
            while (low < limit) {
                const std::uint64_t middle = (low + limit + 1) / 2;
                if (fits(middle)) {
                    low = middle;
                } else {
                    limit = middle - 1;
                }
            }
            return low;
        }

        // `value` (Q30, at most 1) to the power `exponent`.
        std::uint64_t power(std::uint64_t value, std::int32_t exponent) {
            std::uint64_t result = std::uint64_t{1} << 30;
            for (std::int32_t i = 0; i < exponent; ++i) {
                result = (result * value) >> 30;
            }
            return result;
        }

        // The weight of a vertex (dx, dy) from the centre: (1 - d / (radius + 1)) ^ ((slope + 1) / 6), with
        // d the distance in the brush's shape. In integers, so that every build paints the same heights.
        std::int32_t weightAt(BrushArea area, std::int32_t radius, std::int32_t slope, std::int32_t dx,
                              std::int32_t dy) {
            const std::int64_t reach = std::int64_t{radius + 1} << 16;
            std::int64_t distance = std::int64_t{std::max(std::abs(dx), std::abs(dy))} << 16;
            if (area.shape == Shape::Circle) {
                const std::uint64_t square = static_cast<std::uint64_t>(dx * dx + dy * dy) << 32;
                distance =
                    static_cast<std::int64_t>(largest(static_cast<std::uint64_t>(reach),
                                                      [square](std::uint64_t d) { return d * d <= square; }));
            }
            const auto linear = static_cast<std::uint64_t>((reach - distance) / (radius + 1)) << 14;
            const std::uint64_t sixthRoot = largest(
                std::uint64_t{1} << 30, [linear](std::uint64_t root) { return power(root, 6) <= linear; });
            return static_cast<std::int32_t>(power(sixthRoot, slope + 1) >> 14);
        }

        bool underHouse(const sim::Terrain& terrain, const sim::World& display, sim::TilePos vertex) {
            for (std::int32_t y = vertex.y - 1; y <= vertex.y; ++y) {
                for (std::int32_t x = vertex.x - 1; x <= vertex.x; ++x) {
                    if (terrain.containsTile(x, y) && !display.houseAt({x, y}).empty()) {
                        return true;
                    }
                }
            }
            return false;
        }

        // The mean height of the neighbours of `vertex` on the map: the four beside it and the two along
        // the diagonal that splits a tile's mesh, rounded to the nearest unit.
        std::int32_t neighbourMean(const sim::Terrain& terrain, sim::TilePos vertex) {
            static constexpr std::array<sim::TilePos, 6> kOffsets{
                {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, 1}}};
            std::int32_t sum = 0;
            std::int32_t count = 0;
            for (const sim::TilePos offset : kOffsets) {
                const std::int32_t x = vertex.x + offset.x;
                const std::int32_t y = vertex.y + offset.y;
                if (x >= 0 && x <= terrain.width() && y >= 0 && y <= terrain.height()) {
                    sum += terrain.heightAt(x, y);
                    ++count;
                }
            }
            return (2 * sum + count) / (2 * count);
        }

        // Moves every vertex one tick's worth up (`direction` 1) or down (-1).
        void raiseTick(Stroke& stroke, const std::vector<Dab>& dabs, std::int32_t speed,
                       std::int32_t direction) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            for (const Dab& dab : dabs) {
                std::int64_t& progress = stroke.heightProgress().fraction[dab.index];
                progress += std::int64_t{direction} * dab.weight * speed * kTickMs;
                const auto steps = static_cast<std::int32_t>(progress / kUnitProgress);
                if (steps == 0) {
                    continue;
                }
                progress -= steps * kUnitProgress;
                const std::int32_t height = terrain.heightAt(dab.at.x, dab.at.y) + steps;
                if (height <= 0 || height >= kMaxHeight) {
                    progress = 0;
                }
                stroke.setHeight(dab.at.x, dab.at.y,
                                 static_cast<std::uint8_t>(std::clamp(height, 0, kMaxHeight)));
            }
        }

        // Moves every vertex one tick's worth towards its entry in `targets`, never past it.
        void approachTick(Stroke& stroke, const std::vector<Dab>& dabs,
                          const std::vector<std::int32_t>& targets, std::int32_t speed) {
            const sim::Terrain& terrain = stroke.data().map.terrain;
            for (std::size_t i = 0; i < dabs.size(); ++i) {
                const Dab& dab = dabs[i];
                const std::int32_t height = terrain.heightAt(dab.at.x, dab.at.y);
                const std::int32_t distance = std::abs(targets[i] - height);
                std::int64_t& progress = stroke.heightProgress().fraction[dab.index];
                if (distance == 0) {
                    progress = 0;
                    continue;
                }
                progress += std::int64_t{dab.weight} * speed * kTickMs;
                auto steps = static_cast<std::int32_t>(progress / kUnitProgress);
                progress -= steps * kUnitProgress;
                if (steps >= distance) {
                    steps = distance;
                    progress = 0;
                }
                stroke.setHeight(
                    dab.at.x, dab.at.y,
                    static_cast<std::uint8_t>(targets[i] > height ? height + steps : height - steps));
            }
        }

    }

    std::vector<sim::TilePos> brushHeightVertices(const sim::TerrainView& terrain, BrushArea area,
                                                  sim::TilePos centre) {
        const std::int32_t r = std::clamp(area.radius, 0, kMaxBrushRadius);
        std::vector<sim::TilePos> vertices;
        for (std::int32_t dy = -r; dy <= r; ++dy) {
            for (std::int32_t dx = -r; dx <= r; ++dx) {
                const std::int32_t x = centre.x + dx;
                const std::int32_t y = centre.y + dy;
                // r * r + r rounds the circle to the vertices within half a tile of its radius.
                if ((area.shape == Shape::Circle && dx * dx + dy * dy > r * r + r) || x < 0 || y < 0 ||
                    x > terrain.width || y > terrain.height) {
                    continue;
                }
                vertices.push_back({x, y});
            }
        }
        return vertices;
    }

    void paintHeight(Stroke& stroke, const sim::World& display, const HeightBrush& brush, BrushArea area,
                     sim::TilePos centre, std::int32_t elapsedMs, bool erase) {
        const sim::Terrain& terrain = stroke.data().map.terrain;
        HeightProgress& progress = stroke.heightProgress();
        if (brush.mode == HeightMode::Flatten && !progress.flattenTo) {
            progress.flattenTo = terrain.heightAt(std::clamp(centre.x, 0, terrain.width()),
                                                  std::clamp(centre.y, 0, terrain.height()));
        }

        const std::int32_t radius = std::clamp(area.radius, 0, kMaxBrushRadius);
        const std::int32_t slope = std::clamp(brush.slope, kMinHeightSlope, kMaxHeightSlope);
        std::vector<Dab> dabs;
        for (const sim::TilePos vertex : brushHeightVertices(terrain.view(), area, centre)) {
            if (underHouse(terrain, display, vertex)) {
                continue;
            }
            if (brush.mode == HeightMode::Constant) {
                stroke.setHeight(vertex.x, vertex.y, brush.level);
                continue;
            }
            dabs.push_back(
                {.at = vertex,
                 .index = static_cast<std::uint32_t>(terrain.vertexIndex(vertex.x, vertex.y)),
                 .weight = weightAt(area, radius, slope, vertex.x - centre.x, vertex.y - centre.y)});
        }
        if (brush.mode == HeightMode::Constant) {
            return;
        }

        progress.pendingMs += std::max(elapsedMs, 0);
        const std::int32_t ticks = progress.pendingMs / kTickMs;
        progress.pendingMs %= kTickMs;
        const std::int32_t speed = std::clamp(brush.unitsPerSecond, kMinHeightSpeed, kMaxHeightSpeed);
        std::vector<std::int32_t> targets(dabs.size(), progress.flattenTo.value_or(0));
        for (std::int32_t tick = 0; tick < ticks; ++tick) {
            switch (brush.mode) {
            case HeightMode::Raise:
            case HeightMode::Lower:
                raiseTick(stroke, dabs, speed, (brush.mode == HeightMode::Raise) != erase ? 1 : -1);
                break;
            case HeightMode::Smooth:
                // All targets before the first write, so that the order of the vertices does not matter.
                for (std::size_t i = 0; i < dabs.size(); ++i) {
                    targets[i] = neighbourMean(terrain, dabs[i].at);
                }
                approachTick(stroke, dabs, targets, speed);
                break;
            case HeightMode::Flatten:
                approachTick(stroke, dabs, targets, speed);
                break;
            case HeightMode::Constant:
                break;
            }
        }
    }

}
