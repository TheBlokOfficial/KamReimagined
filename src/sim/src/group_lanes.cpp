#include <kr/sim/placement.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

// Lanes along the leader's route (ADR-0012 pkt 10, F6 in movement-recon/reports/exp-follow.md): each member's
// A* pays for leaving its lane, the leader's route moved by the member's offset at the order, so a group
// passes an obstacle wider than its formation on one side instead of splitting around it.

namespace kr::sim {

    namespace {

        // Calls visit for each tile of the group's lane route, its start first.
        template <class Visit> void forEachRouteTile(const Group& group, Visit&& visit) {
            TilePos tile = group.laneStart;
            visit(tile);
            for (const std::uint8_t code : group.laneRoute) {
                tile = neighbour(tile, static_cast<Direction>(code));
                visit(tile);
            }
        }

        // The rectangle around squares of tiles, clipped to the map.
        struct Bounds {
            TilePos min{std::numeric_limits<std::int32_t>::max(), std::numeric_limits<std::int32_t>::max()};
            TilePos max{std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::min()};

            void add(TilePos centre, std::int32_t radius) noexcept {
                min = {std::min(min.x, centre.x - radius), std::min(min.y, centre.y - radius)};
                max = {std::max(max.x, centre.x + radius), std::max(max.y, centre.y + radius)};
            }
        };

    }

    void World::planGroupLanes(Group& group, TilePos leaderTarget) {
        const Unit* leader = m_units.get(group.members.front());
        if (leader == nullptr) {
            return;
        }
        // The group has no lane route yet, so this is the leader's route without lanes.
        std::optional<std::vector<std::uint8_t>> route =
            planRoute(*leader, leader->next, {.target = leaderTarget, .distance100 = 0});
        if (!route || route->empty()) {
            return; // a turn on the spot or no route: no lanes
        }
        group.laneStart = leader->next;
        group.laneRoute = std::move(*route);
        group.laneOffsets.reserve(group.members.size());
        for (const EntityId<Unit> id : group.members) {
            const Unit* member = m_units.get(id);
            group.laneOffsets.push_back(
                member != nullptr ? TilePos{member->next.x - leader->next.x, member->next.y - leader->next.y}
                                  : TilePos{});
        }
    }

    // Free of the cost: the member's lane widened by laneWidth (Chebyshev), the leader's route as wide too
    // when the lane crosses a tile off the map or impassable for the member, the square of the formation
    // radius + 1 around the order tile and the reserved tiles (pkt 6).
    const LaneMask* World::laneMaskFor(const Unit& unit) {
        const Group* group = unit.group.empty() ? nullptr : m_groups.get(unit.group);
        if (group == nullptr || group->order != GroupOrder::WalkTo || group->laneRoute.empty()) {
            return nullptr;
        }
        std::size_t slot = 0;
        while (slot < group->members.size() && m_units.get(group->members[slot]) != &unit) {
            ++slot;
        }
        if (slot >= group->laneOffsets.size()) {
            return nullptr;
        }
        const TilePos offset = group->laneOffsets[slot];
        const std::int32_t width = groupRules().alternative.laneWidth;
        const Passability passability = passabilityOf(unit.type);
        std::int32_t radius = 0;
        for (std::size_t i = 0; i < group->members.size(); ++i) {
            const TilePos slotOffset =
                groupOffset(group->direction, static_cast<std::int32_t>(i), group->unitsPerRow);
            radius = std::max({radius, std::abs(slotOffset.x), std::abs(slotOffset.y)});
        }
        const std::int32_t zone = radius + 1;

        Bounds bounds;
        bounds.add(group->orderTile, zone);
        for (const SlotReservation& reservation : group->reservations) {
            bounds.add(reservation.tile, 0);
        }
        bool blocked = false;
        forEachRouteTile(*group, [&](TilePos tile) {
            const TilePos lane{tile.x + offset.x, tile.y + offset.y};
            blocked = blocked || !m_terrain.containsTile(lane.x, lane.y) ||
                      !m_passability.passable(lane.x, lane.y, passability);
            bounds.add(lane, width);
        });
        if (blocked) {
            forEachRouteTile(*group, [&](TilePos tile) { bounds.add(tile, width); });
        }
        const TilePos low{std::max(bounds.min.x, 0), std::max(bounds.min.y, 0)};
        const TilePos high{std::min(bounds.max.x, m_terrain.width() - 1),
                           std::min(bounds.max.y, m_terrain.height() - 1)};
        LaneMask& mask = m_laneMask;
        mask.origin = low;
        mask.width = std::max(high.x - low.x + 1, 0);
        mask.height = std::max(high.y - low.y + 1, 0);
        // Reuses the buffer: no allocation once it has grown to the largest rectangle.
        mask.free.assign(static_cast<std::size_t>(mask.width) * static_cast<std::size_t>(mask.height), 0);
        const auto mark = [&](TilePos centre, std::int32_t r) {
            for (std::int32_t y = std::max(centre.y - r, low.y); y <= std::min(centre.y + r, high.y); ++y) {
                for (std::int32_t x = std::max(centre.x - r, low.x); x <= std::min(centre.x + r, high.x);
                     ++x) {
                    mask.free[static_cast<std::size_t>(y - low.y) * static_cast<std::size_t>(mask.width) +
                              static_cast<std::size_t>(x - low.x)] = 1;
                }
            }
        };
        mark(group->orderTile, zone);
        for (const SlotReservation& reservation : group->reservations) {
            mark(reservation.tile, 0);
        }
        forEachRouteTile(*group, [&](TilePos tile) {
            mark({tile.x + offset.x, tile.y + offset.y}, width);
            if (blocked) {
                mark(tile, width);
            }
        });
        return &mask;
    }

}
