# A* search

Part of the movement architecture (README.md in the parent directory). Code: `pathfinder.hpp`, `pathfinder.cpp`
(`kr::sim::Pathfinder`). Costs come from `pathCost` in `assets_src/units/movement.json`
([../data-files.md](../data-files.md)). Who asks for a route and how the goal is built is in
[route-goals.md](route-goals.md).

## What it does

`Pathfinder::findRoute(view, query)` returns the route from `query.from` to a tile of `query.goal` as a list of
`Direction` steps plus its cost, or none. It is one exact A* over read-only views (`PathView`: passability cache,
`UnitOccupancy`, unit pool, path costs), a pure function of view and query. The work buffers (cost, estimate, step,
generation stamp per tile, heap of tile indices) carry nothing between searches and sit outside the saved and hashed
state; a generation counter clears them by one increment.

## Rules

- **Query.** `RouteQuery` holds the start, the `RouteGoal`, the `Passability` kind and four optional modifiers:
  `avoidLocked`, `offRoadCosts`, `toRoadArea`, `extraWalk` (below).
- **Neighbours.** Order NW, N, NE, W, E, SW, S, SE (Remake's loop order). A neighbour must be inside the map,
  passable for the kind (or in `extraWalk`) and pass `canStepDiagonal` ([../grid/passability.md](../grid/passability.md)).
- **Step cost.** `pathCost.straight` or `.diagonal` plus the entry penalty of the tile entered. The target tile itself
  never gets a penalty. Penalties:
  - `unit`: the tile is held by a unit that is not walking. A unit counts as walking when its action is a
    `WalkAction` or its `MemberOrderTask` has a pending order (about to walk). On a road route (`WalkRoad` kind or
    `offRoadCosts`) every unit counts as standing.
  - `locked`, with `avoidLocked`: on top of `unit` when the occupant `isBusy()`.
  - `offRoad`, with `offRoadCosts`: the tile has no `WalkRoad`.
- **Heuristic.** Octile distance in path-cost units to the target, to the nearest cell for a house goal.
- **Goal test.** `routeGoalReached`, on the node taken from the heap, not on insertion. Distances are
  [route-goals.md](route-goals.md)'s. With `toRoadArea` set, the route instead ends on the first tile of that `WalkRoad`
  area, still estimated towards the target.
- **Start.** Expanded first, without entering the heap. A start that already meets the goal gives an empty route.
- **Heap.** Binary min-heap on the live key `g + h` with no second key. Insert sifts up while strictly less than the
  parent (a tie stays below the older node). Pop moves the last node down along the lesser child to a leaf without
  comparing it, the right child winning a tie, then sifts it up. A node whose cost drops (`g` strictly lower) changes
  parent and cost but keeps its heap place, as in Remake, so its live key sits too low. A tie keeps the first parent.
  Closed nodes are never reopened. These choices fix the route shape on ties; it depends on the start tile.
  Changing any of them is an ADR-0014 change.
- **No-route cases, none expanding a node.** Start outside the map, zero `straight` cost, negative distance, no goal
  tile in the start's `WalkConnect` area ([../grid/walk-areas.md](../grid/walk-areas.md)). The area test looks at every
  tile within `distance100 / 100` of the target (or of each house cell) and takes a goal tile of the start's area. A
  query with `extraWalk` skips it. An empty heap ends the search with none.
- **`extraWalk`.** A `TileMask` of tiles walkable on top of the kind: a builder's own digged tiles, or the single tile a
  unit was left on when it cannot walk there. Their areas are unknown to `WalkConnect`.
- **Result.** Steps are rebuilt from the per-tile step codes back to the start and reversed.

## Invariants

- Same view and query, same route; no state survives a search.
- Costs and heap keys are 64-bit (`movement.json` allows penalties that overflow 32 bits on a 1024 x 1024 map).
- The route is not always optimal (heap artifacts kept on purpose); the measured excess over Dijkstra is at most about
  5 %.
- Routes are not cached; Remake's cache makes route shape depend on query history, which is not reproduced
  ([ADR-0009](../../../decisions/0009-movement.md) pkt 2).

## Deviations from Remake

- Heuristic to the nearest goal cell; Remake estimates to one cell chosen at the start (`fLocB`). Internal.
- No route cache, no negative cache, no node budget per tick. Internal; no visible effect in single player.
- Exact A* on every map size: no 65535-node heap limit. A hierarchical variant is only a plan for maps over 256
  ([deviations.md](../../../design/deviations.md) #3).
- Everything else about shape and costs matches Remake.

## Gaps

- Remake's `palAvoidAsUnwalkable` mode (busy tiles impassable, for warriors attacking a house) is not built; the query
  has only the cost mode.
- Expanded-node count of the replica differs from the pops in the hand traces of
  [pathfinding.md](../../../research/kam-remake/pathfinding.md) L1b while the routes agree; cause not established.
- The effect of the heuristic difference on routes to houses (multi-cell goals) is not measured.
- Hierarchical search for maps over 256: proposed, not built.

## Tests

`tests/sim/pathfinder_test.cpp`: "Routes on open ground take KaM Remake's shapes" (six traces from L1b), "Route costs:
+15 for a standing unit, none for a walking one or on the target", "Diagonal steps cut corners unless the shared
corner's object blocks them", "A goal with a distance ends A* on a straight neighbour at d = 1", "A house goal ends A*
within its distance of the nearest cell", "A house goal without cells is never reached", "Routes on a KaM Remake
campaign map are walkable and within 10% of Dijkstra's cost" (skipped without `KR_KAM_REMAKE_DIR`).
`tests/sim/road_route_test.cpp`: "A unit on a road route never leaves the road". No dedicated test for `extraWalk` or
`toRoadArea` queries (the lead-in is only reached through the save round trip in `road_route_test.cpp`).
