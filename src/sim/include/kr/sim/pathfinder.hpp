#pragma once

#include <kr/data/movement_rules.hpp>
#include <kr/sim/direction.hpp>
#include <kr/sim/house_cells.hpp>
#include <kr/sim/occupancy.hpp>
#include <kr/sim/passability.hpp>
#include <kr/sim/pool.hpp>
#include <kr/sim/unit.hpp>
#include <kr/sim/walk_connect.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Route search (ADR-0009 pkt 2 and 8, movement review §4): one exact A* over read-only views of the world.
namespace kr::sim {

    // Where a route may end: the tiles whose KaM Remake GetLengthDiag to `target` (max + 0.41 min of the
    // axis distances) is at most distance100 / 100. 0 is the target alone, 100 adds its straight neighbours,
    // 141 and above its diagonal ones too. A house goal (ADR-0011 pkt 13, combat.md E14) has the house's
    // cells and its position as `target`: its tiles are those within distance100 / 100 of the nearest cell,
    // by Euclid. A house goal's minDistance100 also keeps a route (not a walk) off the tiles nearer than
    // minDistance100 / 100, so a ranged unit too close to the house plans a way out to its band (#19).
    struct RouteGoal {
        TilePos target;
        std::int32_t distance100 = 0;
        HouseCells house = {};           // none for a goal at `target`
        std::int32_t minDistance100 = 0; // house goals only; 0 for no lower bound
    };

    // A house goal's test, for the route and the walk alike: exact, in squares, no rounding. A house without
    // cells is never reached; its distance, int64 max, would overflow the scaling.
    [[nodiscard]] constexpr bool houseGoalReached(TilePos tile, const RouteGoal& goal) noexcept {
        const std::int64_t distance = goal.distance100;
        return goal.house.count != 0 && 10000 * nearestCellDistance2(tile, goal.house) <= distance * distance;
    }

    // GetLengthDiag(a, b) x 100, exact in integers.
    [[nodiscard]] constexpr std::int32_t diagLength100(TilePos a, TilePos b) noexcept {
        const std::int32_t dx = a.x > b.x ? a.x - b.x : b.x - a.x;
        const std::int32_t dy = a.y > b.y ? a.y - b.y : b.y - a.y;
        return 100 * std::max(dx, dy) + 41 * std::min(dx, dy);
    }

    // The A* goal test (KaM Remake DestinationReached): no rounding, so at distance 1 a route ends on a
    // straight neighbour of the target. A house goal's lower bound counts here only: the walk to a band
    // goes to the route's end tile instead (World::walkUnitToHouseBand()).
    [[nodiscard]] constexpr bool routeGoalReached(TilePos tile, const RouteGoal& goal) noexcept {
        if (goal.house.count != 0) {
            const std::int64_t least = goal.minDistance100;
            return houseGoalReached(tile, goal) &&
                   10000 * nearestCellDistance2(tile, goal.house) >= least * least;
        }
        return diagLength100(tile, goal.target) <= goal.distance100;
    }

    // The walk's end test (CheckWalkComplete): the length is rounded (half to even, like Delphi's Round)
    // first, so at distance 1 a walk also ends on a diagonal neighbour (Round(1.41) = 1). Both tests are kept
    // on purpose (movement review H5).
    [[nodiscard]] constexpr bool walkGoalReached(TilePos tile, const RouteGoal& goal) noexcept {
        if (goal.house.count != 0) {
            return houseGoalReached(tile, goal);
        }
        const std::int32_t length = diagLength100(tile, goal.target);
        std::int32_t rounded = length / 100;
        const std::int32_t rest = length % 100;
        if (rest > 50 || (rest == 50 && rounded % 2 == 1)) {
            ++rounded;
        }
        return 100 * rounded <= goal.distance100;
    }

    // A set of tiles within a rectangle; every tile outside the rectangle is out of the set.
    struct TileMask {
        TilePos origin;
        std::int32_t width = 0;
        std::int32_t height = 0;
        std::vector<std::uint8_t> tiles; // row by row from origin; 1 = in the set

        [[nodiscard]] bool contains(TilePos tile) const noexcept {
            const std::int32_t x = tile.x - origin.x;
            const std::int32_t y = tile.y - origin.y;
            return x >= 0 && y >= 0 && x < width && y < height &&
                   tiles[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                         static_cast<std::size_t>(x)] != 0;
        }
    };

    // The tiles free of the off-lane cost (ADR-0012 pkt 10); every other tile pays. Both masks belong to the
    // group and are shared by its members, so a member's route costs no pass over the whole lane: its lane is
    // `route` moved by its offset.
    struct LaneMask {
        const TileMask* route = nullptr; // the leader's route widened by the lane width
        const TileMask* fixed = nullptr; // free for every member: around the order tile
        TilePos offset;                  // of the member's lane from the leader's route
        bool corridor = false;           // the leader's route as wide is free too

        [[nodiscard]] bool isFree(TilePos tile) const noexcept {
            return fixed->contains(tile) || route->contains({tile.x - offset.x, tile.y - offset.y}) ||
                   (corridor && route->contains(tile));
        }
    };

    struct RouteQuery {
        TilePos from;
        RouteGoal goal;
        Passability passability = Passability::Walk;
        // KaM Remake palAvoidByMovementCost (interaction row 6): a tile held by a busy unit (Unit::isBusy)
        // costs pathCost.locked more to enter.
        bool avoidLocked = false;
        // ADR-0012 pkt 10: a tile off the member's lane costs offLane more to enter; none without a lane.
        const LaneMask* lane = nullptr;
        std::int32_t offLane = 0;
        // KaM Remake Route_MakeAvoid with best passability tpWalkRoad (R5): a tile without WalkRoad costs
        // pathCost.offRoad more to enter.
        bool offRoadCosts = false;
        // KaM Remake Route_ReturnToWalkable (R4): not kNoArea, the route ends on the first tile taken of this
        // WalkRoad area instead of a goal tile, still estimated towards the goal. Precondition: `passability`
        // is Walk and goal.target lies in the area.
        AreaId toRoadArea = kNoArea;
        // Tiles walkable on top of `passability`: a digging builder's own Digged tiles (S6). Their areas
        // are unknown to WalkConnect, so a query with them skips the WalkConnect test.
        const TileMask* extraWalk = nullptr;
    };

    // Everything a route depends on. Costs are movement.json `pathCost`.
    struct PathView {
        const PassabilityCache& passability;
        const UnitOccupancy& occupancy;
        const Pool<Unit>& units;
        const data::PathCostRules& costs;
        std::uint32_t tick = 0; // the world tick of the query; a member's pending order departs from it
    };

    struct Route {
        TilePos origin;
        std::vector<Direction> steps; // empty when `origin` already meets the goal
        std::int64_t cost = 0;        // in pathCost units, penalties included
    };

    // The A* with its work buffers (per tile cost, estimate, step and a generation stamp, so a search clears
    // them by one increment). The route is a function of the view and the query alone: the buffers carry
    // nothing between searches, so World keeps them outside its saved and hashed state.
    class Pathfinder {
    public:
        // The cheapest route from `query.from` to a tile of `query.goal`, or none when WalkConnect shows that
        // no such tile is reachable (then no node is expanded), the start is outside the map or the costs are
        // empty. Steps cost pathCost straight / diagonal, +unit for entering a tile held by a unit that is
        // not walking (any unit on a road route, R6), +locked more with `avoidLocked` when that unit is busy,
        // +offRoad with `offRoadCosts`; the target tile itself never
        // gets a penalty. Of the goal tiles the route ends on the
        // one with the least cost plus octile estimate to the target (to the nearest cell for a house goal),
        // as KaM Remake's A* does. Ties: the search runs from the start
        // with KaM Remake's neighbour order and heap (pathfinding.md L1b), so the shape depends on the start.
        [[nodiscard]] std::optional<Route> findRoute(const PathView& view, const RouteQuery& query);

        // Nodes the last findRoute() expanded; a test and profiling aid.
        [[nodiscard]] std::uint32_t lastExpanded() const noexcept { return m_expanded; }

    private:
        // The heap order on the tiles' live keys g + h, strict and with no second key, as KaM Remake's heap.
        [[nodiscard]] bool less(std::uint32_t a, std::uint32_t b) const noexcept;

        void startSearch(std::size_t tiles);
        void siftUp(std::size_t pos);
        void open(std::uint32_t tile, std::int64_t g, std::int64_t h, std::uint8_t step);
        [[nodiscard]] std::uint32_t pop();

        // 64-bit costs: movement.json allows penalties that would overflow 32 bits on a 1024 x 1024 map.
        std::vector<std::uint32_t> m_stamp;   // == m_generation: the tile's fields belong to this search
        std::vector<std::int64_t> m_cost;     // cheapest known cost from the start
        std::vector<std::int64_t> m_estimate; // to the goal
        std::vector<std::uint8_t> m_step;     // direction of the step into the tile or kStartTile, + kClosed
        std::vector<std::uint32_t> m_open;    // binary heap of tile indices
        std::uint32_t m_generation = 0;
        std::uint32_t m_expanded = 0;
    };

}
