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

        constexpr std::uint8_t kStartTile = kDirectionCount; // the route starts on this tile
        constexpr std::uint8_t kClosed = 0x80;
        constexpr std::uint8_t kStepMask = 0x7F;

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

        // Octile distance in path costs: 10 max + 4 min with the Remake's costs, exact on open ground.
        [[nodiscard]] std::int64_t estimate(const data::PathCostRules& costs, TilePos a, TilePos b) noexcept {
            const std::int64_t dx = a.x > b.x ? a.x - b.x : b.x - a.x;
            const std::int64_t dy = a.y > b.y ? a.y - b.y : b.y - a.y;
            return costs.straight * std::max(dx, dy) + (costs.diagonal - costs.straight) * std::min(dx, dy);
        }

        // KaM Remake PathfindingShouldAvoid: a walking unit will have moved on, a standing one will not. A
        // group member with an order still to take counts as walking, as it is about to (the Remake's warrior
        // override, fNextOrder <> woNone), unless its row still waits to depart (ADR-0012 pkt 9), as it then
        // stands. In avoid mode a busy one adds its own penalty on top, as in the Remake's MovementCost. A
        // road route avoids walking units too (R6).
        [[nodiscard]] std::int64_t unitPenalty(const PathView& view, TilePos tile, bool avoidLocked,
                                               bool avoidWalking) noexcept {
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
            const std::int64_t standing = moving && !avoidWalking ? 0 : view.costs.unit;
            return standing + (avoidLocked && unit->isBusy() ? view.costs.locked : 0);
        }

    }

    bool Pathfinder::less(std::uint32_t a, std::uint32_t b) const noexcept {
        return m_cost[a] + m_estimate[a] < m_cost[b] + m_estimate[b];
    }

    void Pathfinder::startSearch(std::size_t tiles) {
        if (m_stamp.size() != tiles) {
            m_stamp.assign(tiles, 0);
            m_cost.assign(tiles, 0);
            m_estimate.assign(tiles, 0);
            m_step.assign(tiles, 0);
            m_generation = 0;
        }
        if (++m_generation == 0) {
            std::fill(m_stamp.begin(), m_stamp.end(), 0);
            m_generation = 1;
        }
        m_open.clear();
        m_expanded = 0;
    }

    void Pathfinder::siftUp(std::size_t pos) {
        const std::uint32_t item = m_open[pos];
        while (pos > 0) {
            const std::size_t parent = (pos - 1) / 2;
            if (!less(item, m_open[parent])) {
                break; // a tie never passes the older node
            }
            m_open[pos] = m_open[parent];
            pos = parent;
        }
        m_open[pos] = item;
    }

    void Pathfinder::open(std::uint32_t tile, std::int64_t g, std::int64_t h, std::uint8_t step) {
        m_stamp[tile] = m_generation;
        m_cost[tile] = g;
        m_estimate[tile] = h;
        m_step[tile] = step;
        m_open.push_back(tile);
        siftUp(m_open.size() - 1);
    }

    // The last node goes down to a leaf along the lesser child without being compared itself, the right
    // child winning a tie, and only then sifts up.
    std::uint32_t Pathfinder::pop() {
        const std::uint32_t top = m_open.front();
        const std::uint32_t last = m_open.back();
        m_open.pop_back();
        if (!m_open.empty()) {
            const std::size_t end = m_open.size();
            std::size_t pos = 0;
            for (std::size_t child = 1; child < end; child = 2 * pos + 1) {
                if (child + 1 < end && !less(m_open[child], m_open[child + 1])) {
                    ++child;
                }
                m_open[pos] = m_open[child];
                pos = child;
            }
            m_open[pos] = last;
            siftUp(pos);
        }
        return top;
    }

    // KaM Remake's A* (pathfinding.md L1b): from the start to the goal, so each start gets its own shape of
    // route. Ties fall out of the neighbour order and the heap alone, and a node whose cost drops keeps its
    // heap place, as in the Remake; its live key then sits too low, which is part of the shape.
    std::optional<Route> Pathfinder::findRoute(const PathView& view, const RouteQuery& query) {
        const PassabilityCache& map = view.passability;
        const Grid grid{map.width(), map.height()};
        startSearch(static_cast<std::size_t>(grid.width) * static_cast<std::size_t>(grid.height));
        if (!grid.contains(query.from) || view.costs.straight == 0 || query.goal.distance100 < 0) {
            return std::nullopt;
        }
        const auto reached = [&](TilePos tile) {
            return query.toRoadArea != kNoArea
                       ? map.walkConnectAt(tile.x, tile.y, Passability::WalkRoad) == query.toRoadArea
                       : routeGoalReached(tile, query.goal);
        };
        if (reached(query.from)) {
            return Route{.origin = query.from, .steps = {}, .cost = 0};
        }

        // The WalkConnect test: with no goal tile in the start's area no node is expanded.
        const AreaId area = map.walkConnectAt(query.from.x, query.from.y, query.passability);
        if (area == kNoArea && query.extraWalk == nullptr) {
            return std::nullopt;
        }
        const TilePos target = query.goal.target;
        const HouseCells& cells = query.goal.house;
        const std::span<const TilePos> centres =
            cells.count == 0 ? std::span<const TilePos>(&target, 1)
                             : std::span<const TilePos>(cells.tiles.data(), cells.count);
        const std::int32_t radius = query.goal.distance100 / 100;
        // A WalkRoad area lies inside one Walk area, the target's.
        const auto goalInArea = [&] {
            if (query.toRoadArea != kNoArea) {
                return map.walkConnectAt(target.x, target.y, query.passability) == area;
            }
            for (const TilePos centre : centres) {
                for (std::int32_t y = std::max(centre.y - radius, 0);
                     y <= std::min(centre.y + radius, grid.height - 1); ++y) {
                    for (std::int32_t x = std::max(centre.x - radius, 0);
                         x <= std::min(centre.x + radius, grid.width - 1); ++x) {
                        if (routeGoalReached({x, y}, query.goal) &&
                            map.walkConnectAt(x, y, query.passability) == area) {
                            return true;
                        }
                    }
                }
            }
            return false;
        };
        if (query.extraWalk == nullptr && !goalInArea()) {
            return std::nullopt;
        }
        // A house goal estimates to its nearest cell (ADR-0011 pkt 13).
        const auto estimateOf = [&](TilePos tile) {
            std::int64_t h = cells.count == 0 ? estimate(view.costs, tile, target)
                                              : std::numeric_limits<std::int64_t>::max();
            for (std::size_t i = 0; i < cells.count; ++i) {
                h = std::min(h, estimate(view.costs, tile, cells.tiles[i]));
            }
            return h;
        };

        // The start is expanded first without entering the heap; the goal test is on the node taken.
        std::uint32_t node = grid.index(query.from);
        m_stamp[node] = m_generation;
        m_cost[node] = 0;
        m_estimate[node] = estimateOf(query.from);
        m_step[node] = kStartTile;
        const bool roadRoute = query.passability == Passability::WalkRoad || query.offRoadCosts;
        while (!reached(grid.tile(node))) {
            m_step[node] = static_cast<std::uint8_t>(m_step[node] | kClosed);
            ++m_expanded;
            const TilePos tile = grid.tile(node);
            for (const Direction direction : kNeighbourOrder) {
                const TilePos next = neighbour(tile, direction);
                if (!grid.contains(next) ||
                    !(map.passable(next.x, next.y, query.passability) ||
                      (query.extraWalk != nullptr && query.extraWalk->contains(next))) ||
                    !map.canStepDiagonal(tile, next)) {
                    continue;
                }
                const std::uint32_t index = grid.index(next);
                const bool known = m_stamp[index] == m_generation;
                if (known && (m_step[index] & kClosed) != 0) {
                    continue;
                }
                // Entering a tile costs its penalty; the target itself has none.
                const std::int64_t entry =
                    next == target
                        ? 0
                        : unitPenalty(view, next, query.avoidLocked, roadRoute) +
                              (query.lane != nullptr && !query.lane->isFree(next) ? query.offLane : 0) +
                              (query.offRoadCosts && !map.passable(next.x, next.y, Passability::WalkRoad)
                                   ? view.costs.offRoad
                                   : 0);
                const std::int64_t g = m_cost[node] + entry +
                                       (isDiagonal(direction) ? view.costs.diagonal : view.costs.straight);
                if (!known) {
                    open(index, g, estimateOf(next), static_cast<std::uint8_t>(direction));
                } else if (g < m_cost[index]) { // a tie keeps the first parent found
                    m_cost[index] = g;
                    m_step[index] = static_cast<std::uint8_t>(direction);
                }
            }
            if (m_open.empty()) {
                return std::nullopt;
            }
            node = pop();
        }

        Route route{.origin = query.from, .steps = {}, .cost = m_cost[node]};
        TilePos tile = grid.tile(node);
        while ((m_step[grid.index(tile)] & kStepMask) != kStartTile) {
            const auto direction = static_cast<Direction>(m_step[grid.index(tile)] & kStepMask);
            route.steps.push_back(direction);
            tile = neighbour(tile, opposite(direction));
        }
        std::reverse(route.steps.begin(), route.steps.end());
        return route;
    }

}
