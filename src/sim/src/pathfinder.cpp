#include <kr/sim/pathfinder.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <variant>

namespace kr::sim {

    namespace {

        constexpr std::uint8_t kGoalTile = kDirectionCount; // the route ends on this tile
        constexpr std::uint8_t kClosed = 0x80;
        constexpr std::uint8_t kNextMask = 0x7F;

        // KaM Remake's loop order (y outer, x inner).
        constexpr std::array<Direction, kDirectionCount> kNeighbourOrder{
            Direction::NW, Direction::N,  Direction::NE, Direction::W,
            Direction::E,  Direction::SW, Direction::S,  Direction::SE};

        [[nodiscard]] constexpr Direction opposite(Direction direction) noexcept {
            return static_cast<Direction>((static_cast<std::int32_t>(direction) + kDirectionCount / 2) %
                                          kDirectionCount);
        }

        struct Grid {
            std::int32_t width;
            std::int32_t height;

            [[nodiscard]] bool contains(TilePos tile) const noexcept {
                return tile.x >= 0 && tile.y >= 0 && tile.x < width && tile.y < height;
            }
            [[nodiscard]] std::uint32_t index(TilePos tile) const noexcept {
                return static_cast<std::uint32_t>(tile.y) * static_cast<std::uint32_t>(width) +
                       static_cast<std::uint32_t>(tile.x);
            }
            [[nodiscard]] TilePos tile(std::uint32_t index) const noexcept {
                const auto w = static_cast<std::uint32_t>(width);
                return {static_cast<std::int32_t>(index % w), static_cast<std::int32_t>(index / w)};
            }
        };

        // Octile distance in path costs: 10 max + 4 min with the Remake's costs. Exact on open ground and
        // consistent, so the first time a node is taken from the heap its cost is final.
        [[nodiscard]] std::int64_t estimate(const data::PathCostRules& costs, TilePos a, TilePos b) noexcept {
            const std::int64_t dx = a.x > b.x ? a.x - b.x : b.x - a.x;
            const std::int64_t dy = a.y > b.y ? a.y - b.y : b.y - a.y;
            return costs.straight * std::max(dx, dy) + (costs.diagonal - costs.straight) * std::min(dx, dy);
        }

        // KaM Remake PathfindingShouldAvoid: a walking unit will have moved on, a standing one will not. A
        // group member with an order still to take counts as walking, as it is about to (the Remake's warrior
        // override, fNextOrder <> woNone), unless its row still waits to depart (ADR-0012 pkt 9), as it then
        // stands. In avoid mode a busy one adds its own penalty on top, as in the Remake's MovementCost.
        [[nodiscard]] std::int64_t unitPenalty(const PathView& view, TilePos tile,
                                               bool avoidLocked) noexcept {
            const std::uint32_t occupant = view.occupancy.occupantAt(tile);
            if (occupant == 0) {
                return 0;
            }
            const Unit* unit = view.units.get(view.units.idAt(occupant - 1));
            if (unit == nullptr) {
                return 0;
            }
            const auto* order = std::get_if<MemberOrderTask>(&unit->task);
            const bool moving =
                std::holds_alternative<WalkAction>(unit->action) ||
                (order != nullptr && order->pending != PendingOrder::None && order->departTick <= view.tick);
            const std::int64_t standing = moving ? 0 : view.costs.unit;
            return standing + (avoidLocked && unit->isBusy() ? view.costs.locked : 0);
        }

    }

    bool Pathfinder::takenAfter(const OpenNode& a, const OpenNode& b) noexcept {
        // Lower f first; at equal f the node nearer the start, so the search dives instead of widening; then
        // the later push. Every key differs in seq, so the order never depends on the heap's layout.
        if (a.f != b.f) {
            return a.f > b.f;
        }
        if (a.h != b.h) {
            return a.h > b.h;
        }
        return a.seq < b.seq;
    }

    void Pathfinder::startSearch(std::size_t tiles) {
        if (m_stamp.size() != tiles) {
            m_stamp.assign(tiles, 0);
            m_cost.assign(tiles, 0);
            m_next.assign(tiles, 0);
            m_generation = 0;
        }
        if (++m_generation == 0) {
            std::fill(m_stamp.begin(), m_stamp.end(), 0);
            m_generation = 1;
        }
        m_open.clear();
        m_seq = 0;
        m_expanded = 0;
    }

    void Pathfinder::push(std::uint32_t tile, std::int64_t g, std::int64_t h, std::uint8_t next) {
        m_stamp[tile] = m_generation;
        m_cost[tile] = g;
        m_next[tile] = next;
        m_open.push_back({.f = g + h, .h = h, .seq = m_seq++, .tile = tile, .g = g});
        std::push_heap(m_open.begin(), m_open.end(), takenAfter);
    }

    // The search runs from the goal tiles back to the start. The "nearer the start first" rule then puts the
    // diagonal steps next to the goal, which gives KaM Remake's shape: straight steps first, diagonals at the
    // end (ADR-0009 pkt 8, pathfinding.md L1). The route also reads forwards along m_next, unreversed.
    std::optional<Route> Pathfinder::findRoute(const PathView& view, const RouteQuery& query) {
        const PassabilityCache& map = view.passability;
        const Grid grid{map.width(), map.height()};
        startSearch(static_cast<std::size_t>(grid.width) * static_cast<std::size_t>(grid.height));
        if (!grid.contains(query.from) || view.costs.straight == 0 || query.goal.distance100 < 0) {
            return std::nullopt;
        }
        if (routeGoalReached(query.from, query.goal)) {
            return Route{.origin = query.from, .steps = {}, .cost = 0};
        }

        // The WalkConnect test: only goal tiles in the start's area seed the search, so an unreachable goal
        // seeds nothing and expands no node. Each seed starts at its estimate to the target: KaM Remake's
        // forward A* ends on the first goal tile it takes, the least cost from the start plus that estimate
        // (pathfinding.md Q3), and the backward search then ends on the same one.
        const AreaId area = map.walkConnectAt(query.from.x, query.from.y, query.passability);
        if (area == kNoArea) {
            return std::nullopt;
        }
        // A house goal needs no heuristic of its own (ADR-0011 pkt 13 gives one for a forward search): h is
        // the estimate to the start whatever the goal, so only the seeds and their keys change. Its seeds
        // are the squares round its cells in plan order; a tile in two squares seeds once, by the stamp.
        const TilePos target = query.goal.target;
        const HouseCells& cells = query.goal.house;
        const auto seedOf = [&](TilePos tile) {
            std::int64_t seed = cells.count == 0 ? estimate(view.costs, tile, target)
                                                 : std::numeric_limits<std::int64_t>::max();
            for (std::size_t i = 0; i < cells.count; ++i) {
                seed = std::min(seed, estimate(view.costs, tile, cells.tiles[i]));
            }
            return seed;
        };
        const std::span<const TilePos> centres =
            cells.count == 0 ? std::span<const TilePos>(&target, 1)
                             : std::span<const TilePos>(cells.tiles.data(), cells.count);
        const std::int32_t radius = query.goal.distance100 / 100;
        for (const TilePos centre : centres) {
            for (std::int32_t y = std::max(centre.y - radius, 0);
                 y <= std::min(centre.y + radius, grid.height - 1); ++y) {
                for (std::int32_t x = std::max(centre.x - radius, 0);
                     x <= std::min(centre.x + radius, grid.width - 1); ++x) {
                    const TilePos tile{x, y};
                    const std::uint32_t index = grid.index(tile);
                    if (m_stamp[index] != m_generation && routeGoalReached(tile, query.goal) &&
                        map.walkConnectAt(x, y, query.passability) == area) {
                        push(index, seedOf(tile), estimate(view.costs, tile, query.from), kGoalTile);
                    }
                }
            }
        }

        const std::uint32_t start = grid.index(query.from);
        while (!m_open.empty()) {
            std::pop_heap(m_open.begin(), m_open.end(), takenAfter);
            const OpenNode node = m_open.back();
            m_open.pop_back();
            if ((m_next[node.tile] & kClosed) != 0 || node.g > m_cost[node.tile]) {
                continue; // a stale duplicate of a node pushed again at a lower cost
            }
            m_next[node.tile] = static_cast<std::uint8_t>(m_next[node.tile] | kClosed);
            if (node.tile == start) {
                break;
            }
            ++m_expanded;
            const TilePos tile = grid.tile(node.tile);
            // Entering `tile` on the way to the goal costs its penalty; the target itself has none.
            const std::int64_t entry =
                tile == target ? 0
                               : unitPenalty(view, tile, query.avoidLocked) +
                                     (query.lane != nullptr && !query.lane->isFree(tile) ? query.offLane : 0);
            for (const Direction direction : kNeighbourOrder) {
                const TilePos from = neighbour(tile, direction);
                if (!grid.contains(from) || !map.passable(from.x, from.y, query.passability) ||
                    !map.canStepDiagonal(from, tile)) {
                    continue;
                }
                const std::uint32_t index = grid.index(from);
                const std::int64_t g =
                    node.g + entry + (isDiagonal(direction) ? view.costs.diagonal : view.costs.straight);
                // Only a strictly cheaper way changes a node: a tie keeps the first parent found.
                if (m_stamp[index] == m_generation &&
                    ((m_next[index] & kClosed) != 0 || g >= m_cost[index])) {
                    continue;
                }
                push(index, g, estimate(view.costs, from, query.from),
                     static_cast<std::uint8_t>(opposite(direction)));
            }
        }
        if (m_stamp[start] != m_generation || (m_next[start] & kClosed) == 0) {
            return std::nullopt;
        }

        Route route{.origin = query.from, .steps = {}, .cost = 0};
        TilePos tile = query.from;
        while ((m_next[grid.index(tile)] & kNextMask) != kGoalTile) {
            const auto direction = static_cast<Direction>(m_next[grid.index(tile)] & kNextMask);
            route.steps.push_back(direction);
            tile = neighbour(tile, direction);
        }
        // The end tile's seed is not walked.
        route.cost = m_cost[start] - seedOf(tile);
        return route;
    }

}
