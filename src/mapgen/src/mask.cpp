#include "work.hpp"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace kr::mapgen {

    void stampSegment(VertexMask& mask, Point a, Point b, std::int32_t radius, std::uint8_t value) {
        const std::int64_t dx = b.x - a.x;
        const std::int64_t dy = b.y - a.y;
        const std::int64_t length2 = dx * dx + dy * dy;
        const std::int64_t radius2 = std::int64_t{radius} * radius;
        const std::int32_t x0 = std::max((std::min(a.x, b.x) - radius) / kSub, 0);
        const std::int32_t y0 = std::max((std::min(a.y, b.y) - radius) / kSub, 0);
        const std::int32_t x1 = std::min((std::max(a.x, b.x) + radius) / kSub + 1, mask.side - 1);
        const std::int32_t y1 = std::min((std::max(a.y, b.y) + radius) / kSub + 1, mask.side - 1);
        for (std::int32_t y = y0; y <= y1; ++y) {
            for (std::int32_t x = x0; x <= x1; ++x) {
                const std::int64_t px = std::int64_t{x} * kSub - a.x;
                const std::int64_t py = std::int64_t{y} * kSub - a.y;
                const std::int64_t along =
                    length2 == 0 ? 0 : std::clamp(px * dx + py * dy, std::int64_t{0}, length2);
                const std::int64_t ox = length2 == 0 ? px : px - dx * along / length2;
                const std::int64_t oy = length2 == 0 ? py : py - dy * along / length2;
                if (ox * ox + oy * oy <= radius2) {
                    mask.at(x, y) = value;
                }
            }
        }
    }

    void stampPath(VertexMask& mask, std::span<const Point> path, std::int32_t radius, std::uint8_t value) {
        if (path.size() == 1) {
            stampSegment(mask, path.front(), path.front(), radius, value);
        }
        for (std::size_t i = 1; i < path.size(); ++i) {
            stampSegment(mask, path[i - 1], path[i], radius, value);
        }
    }

}

namespace kr::mapgen::detail {

    // The ragged fringe of a river drops single vertices off its bank, and openings and crossings cut
    // others loose, which would be drawn as dark holes in the ground.
    void drainSpecks(VertexMask& barrier) {
        constexpr std::size_t kLeastWater = 3;
        constexpr std::array<std::array<std::int32_t, 2>, 4> kBeside{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
        VertexMask seen(barrier.side);
        std::vector<std::pair<std::int32_t, std::int32_t>> body;
        for (std::int32_t y = 0; y < barrier.side; ++y) {
            for (std::int32_t x = 0; x < barrier.side; ++x) {
                if (barrier.at(x, y) != kWater || seen.at(x, y) != 0) {
                    continue;
                }
                body.assign(1, {x, y});
                seen.at(x, y) = 1;
                for (std::size_t next = 0; next < body.size(); ++next) {
                    for (const auto& [dx, dy] : kBeside) {
                        const std::int32_t nx = body[next].first + dx;
                        const std::int32_t ny = body[next].second + dy;
                        if (barrier.contains(nx, ny) && barrier.at(nx, ny) == kWater &&
                            seen.at(nx, ny) == 0) {
                            seen.at(nx, ny) = 1;
                            body.emplace_back(nx, ny);
                        }
                    }
                }
                if (body.size() < kLeastWater) {
                    for (const auto& [wx, wy] : body) {
                        barrier.at(wx, wy) = kNoBarrier;
                    }
                }
            }
        }
    }

}
