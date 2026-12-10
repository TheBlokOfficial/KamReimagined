#include <kr/sim/formation_assignment.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <tuple>

namespace kr::sim {

    namespace {

        struct Vector64 {
            std::int64_t x = 0;
            std::int64_t y = 0;
        };

        std::int64_t dot(TilePos p, Vector64 v) noexcept {
            return std::int64_t{p.x} * v.x + std::int64_t{p.y} * v.y;
        }

        std::int64_t cross(Vector64 p, Vector64 v) noexcept {
            return p.x * v.y - p.y * v.x;
        }

        Vector64 approachVector(std::span<const TilePos> members, TilePos orderTile, Direction facing,
                                bool afterDeath) noexcept {
            Vector64 v;
            if (!afterDeath) {
                for (std::size_t i = 1; i < members.size(); ++i) {
                    v.x += std::int64_t{orderTile.x} - members[i].x;
                    v.y += std::int64_t{orderTile.y} - members[i].y;
                }
            }
            if (v.x == 0 && v.y == 0) {
                const TilePos step = neighbour({}, facing);
                v = {step.x, step.y};
            }
            return v;
        }

    }

    std::vector<std::int32_t> assignMembersToSlots(std::span<const TilePos> members,
                                                   std::span<const TilePos> slots, TilePos orderTile,
                                                   Direction facing, bool afterDeath) {
        assert(members.size() == slots.size());
        const std::size_t count = members.size();
        std::vector<std::int32_t> result(count, 0);
        if (count <= 1) {
            return result;
        }
        const Vector64 v = approachVector(members, orderTile, facing, afterDeath);

        // Projection, not straight-line distance, orders the claims: the front of the group claims the front
        // slots, so a pure translation keeps every row intact.
        std::vector<std::size_t> order;
        order.reserve(count - 1);
        for (std::size_t i = 1; i < count; ++i) {
            order.push_back(i);
        }
        const auto claimKey = [&](std::size_t i) {
            const TilePos p = members[i];
            return std::tuple{-dot(p, v), cross({p.x, p.y}, v), i};
        };
        std::ranges::sort(order, [&](std::size_t a, std::size_t b) { return claimKey(a) < claimKey(b); });

        std::vector<bool> taken(count, false);
        for (const std::size_t member : order) {
            const TilePos p = members[member];
            std::size_t best = 0;
            std::int64_t bestDepth = 0;
            std::int64_t bestLateral = 0;
            for (std::size_t slot = 1; slot < count; ++slot) {
                if (taken[slot]) {
                    continue;
                }
                const std::int64_t depth = dot(slots[slot], v);
                const std::int64_t lateral = std::abs(
                    cross({std::int64_t{slots[slot].x} - p.x, std::int64_t{slots[slot].y} - p.y}, v));
                if (best == 0 || depth > bestDepth || (depth == bestDepth && lateral < bestLateral)) {
                    best = slot;
                    bestDepth = depth;
                    bestLateral = lateral;
                }
            }
            taken[best] = true;
            result[best] = static_cast<std::int32_t>(member);
        }
        return result;
    }

}
