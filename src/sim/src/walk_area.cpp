#include <kr/sim/walk_area.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>

namespace kr::sim {

    namespace {

        struct Step {
            std::int32_t dx;
            std::int32_t dy;
        };
        constexpr std::array<Step, 8> kSteps{
            {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}}};

        // Dial's buckets: a step costs at most 7, so pending costs span at most 8 consecutive values.
        constexpr std::size_t kBucketCount = kWalkAreaDiagonalCost + 1;
        constexpr std::uint32_t kUnreached = std::numeric_limits<std::uint32_t>::max();

    }

    std::vector<TilePos> walkAreaWithin(const PassabilityCache& passability, TilePos start,
                                        std::uint32_t maxCost) {
        std::vector<TilePos> area;
        const std::int32_t width = passability.width();
        const std::int32_t height = passability.height();
        if (start.x < 0 || start.y < 0 || start.x >= width || start.y >= height ||
            !passability.passable(start.x, start.y, Passability::Walk)) {
            return area;
        }

        // No path of cost <= maxCost leaves this window, so nothing larger is allocated.
        const auto reach = static_cast<std::int32_t>(
            std::min<std::int64_t>(maxCost / kWalkAreaStraightCost, std::int64_t{width} + height));
        const std::int32_t x0 = std::max(0, start.x - reach);
        const std::int32_t y0 = std::max(0, start.y - reach);
        const std::int32_t x1 = std::min(width, start.x + reach + 1);
        const std::int32_t y1 = std::min(height, start.y + reach + 1);
        const std::int32_t windowWidth = x1 - x0;
        const auto local = [&](std::int32_t x, std::int32_t y) {
            return static_cast<std::size_t>(y - y0) * static_cast<std::size_t>(windowWidth) +
                   static_cast<std::size_t>(x - x0);
        };

        std::vector<std::uint32_t> cost(
            static_cast<std::size_t>(windowWidth) * static_cast<std::size_t>(y1 - y0), kUnreached);
        std::array<std::vector<TilePos>, kBucketCount> buckets;
        cost[local(start.x, start.y)] = 0;
        buckets[0].push_back(start);
        std::size_t pending = 1;

        for (std::uint64_t at = 0; at <= maxCost && pending > 0; ++at) {
            std::vector<TilePos>& bucket = buckets[at % kBucketCount];
            // Steps cost 5 or 7, so nothing is pushed into the bucket being read.
            for (const TilePos from : bucket) {
                if (cost[local(from.x, from.y)] != at) {
                    continue; // a stale entry: the tile was reached cheaper later
                }
                for (const Step step : kSteps) {
                    const TilePos to{from.x + step.dx, from.y + step.dy};
                    if (to.x < x0 || to.y < y0 || to.x >= x1 || to.y >= y1 ||
                        !passability.passable(to.x, to.y, Passability::Walk)) {
                        continue;
                    }
                    const bool diagonal = step.dx != 0 && step.dy != 0;
                    if (diagonal && !passability.canStepDiagonal(from, to)) {
                        continue;
                    }
                    const std::uint64_t next =
                        at + (diagonal ? kWalkAreaDiagonalCost : kWalkAreaStraightCost);
                    std::uint32_t& known = cost[local(to.x, to.y)];
                    if (next > maxCost || next >= known) {
                        continue;
                    }
                    known = static_cast<std::uint32_t>(next);
                    buckets[next % kBucketCount].push_back(to);
                    ++pending;
                }
            }
            pending -= bucket.size();
            bucket.clear();
        }

        for (std::int32_t y = y0; y < y1; ++y) {
            for (std::int32_t x = x0; x < x1; ++x) {
                if (cost[local(x, y)] != kUnreached) {
                    area.push_back({x, y});
                }
            }
        }
        return area;
    }

}
