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

        // Empties `mask` and sizes it to the rectangle from low to high.
        void resetMask(TileMask& mask, TilePos low, TilePos high) {
            mask.origin = low;
            mask.width = std::max(high.x - low.x + 1, 0);
            mask.height = std::max(high.y - low.y + 1, 0);
            // Reuses the buffer: no allocation once it has grown to the largest rectangle.
            mask.tiles.assign(static_cast<std::size_t>(mask.width) * static_cast<std::size_t>(mask.height),
                              0);
        }

        // Adds the square of `radius` around `centre`, as far as it lies in the mask's rectangle.
        void markSquare(TileMask& mask, TilePos centre, std::int32_t radius) {
            const TilePos high{mask.origin.x + mask.width - 1, mask.origin.y + mask.height - 1};
            for (std::int32_t y = std::max(centre.y - radius, mask.origin.y);
                 y <= std::min(centre.y + radius, high.y); ++y) {
                for (std::int32_t x = std::max(centre.x - radius, mask.origin.x);
                     x <= std::min(centre.x + radius, high.x); ++x) {
                    mask.tiles[static_cast<std::size_t>(y - mask.origin.y) *
                                   static_cast<std::size_t>(mask.width) +
                               static_cast<std::size_t>(x - mask.origin.x)] = 1;
                }
            }
        }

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
    // radius + 1 around the order tile and the reserved tiles (pkt 6). Only the corridor test depends on the
    // member; the masks are the group's, built once for all members of the order (m_laneCache).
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
        bool corridor = false;
        forEachRouteTile(*group, [&](TilePos tile) {
            const TilePos lane{tile.x + offset.x, tile.y + offset.y};
            corridor = corridor || !m_terrain.containsTile(lane.x, lane.y) ||
                       !m_passability.passable(lane.x, lane.y, passability);
        });

        LaneCache& cache = m_laneCache;
        if (!cache.built || cache.laneStart != group->laneStart || cache.laneRoute != group->laneRoute ||
            cache.width != width || cache.orderTile != group->orderTile ||
            cache.direction != group->direction || cache.unitsPerRow != group->unitsPerRow ||
            cache.memberCount != group->members.size() || cache.reservations != group->reservations) {
            cache.built = true;
            cache.laneStart = group->laneStart;
            cache.laneRoute = group->laneRoute;
            cache.width = width;
            cache.orderTile = group->orderTile;
            cache.direction = group->direction;
            cache.unitsPerRow = group->unitsPerRow;
            cache.memberCount = group->members.size();
            cache.reservations = group->reservations;

            // Not clipped to the map: a member's lane is this route moved by its offset.
            Bounds route;
            forEachRouteTile(*group, [&](TilePos tile) { route.add(tile, width); });
            resetMask(cache.route, route.min, route.max);
            forEachRouteTile(*group, [&](TilePos tile) { markSquare(cache.route, tile, width); });

            std::int32_t radius = 0;
            for (std::size_t i = 0; i < group->members.size(); ++i) {
                const TilePos slotOffset =
                    groupOffset(group->direction, static_cast<std::int32_t>(i), group->unitsPerRow);
                radius = std::max({radius, std::abs(slotOffset.x), std::abs(slotOffset.y)});
            }
            const std::int32_t zone = radius + 1;
            Bounds fixed;
            fixed.add(group->orderTile, zone);
            for (const SlotReservation& reservation : group->reservations) {
                fixed.add(reservation.tile, 0);
            }
            resetMask(cache.fixed, {std::max(fixed.min.x, 0), std::max(fixed.min.y, 0)},
                      {std::min(fixed.max.x, m_terrain.width() - 1),
                       std::min(fixed.max.y, m_terrain.height() - 1)});
            markSquare(cache.fixed, group->orderTile, zone);
            for (const SlotReservation& reservation : group->reservations) {
                markSquare(cache.fixed, reservation.tile, 0);
            }
        }
        m_laneMask = {.route = &cache.route, .fixed = &cache.fixed, .offset = offset, .corridor = corridor};
        return &m_laneMask;
    }

}
