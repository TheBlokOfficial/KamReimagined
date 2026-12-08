# Route goals and planning

Part of the movement architecture (README.md in the parent directory). Code: `unit_walk.cpp` (`walkUnit`,
`walkUnitTo`, `startWalkTo`, `planRoute`, `takeNewGoal`, `closestTile`, `routeLength100`, `roadConnected`,
`houseGoal`), `pathfinder.hpp` (`RouteGoal`, goal tests), `door_walk.hpp`, `RouteMode` and `WalkAction` in `unit.hpp`.
The search itself is [astar.md](astar.md); the walk that follows the route is
[../walking/step-and-walk-action.md](../walking/step-and-walk-action.md).

## What it does

Turns "this unit goes there" into a `WalkAction` with a route: it builds the goal, chooses the passability kind and
route mode, calls the `Pathfinder`, and gives the unit the walk. The unit starts moving in the next tick.

## Goal

`RouteGoal` is `target`, `distance100` and optional `house` cells.

- **Tile goal.** The goal is every tile whose Remake `GetLengthDiag` to `target` (max + 0.41 min of the axis
  distances) is at most `distance100 / 100`. 0 is the target alone, 100 adds the straight neighbours, 141 and up the
  diagonal ones.
- **House goal.** `distance100 / 100` is the Euclid distance to the nearest house cell, exact in squares with no
  rounding (`houseGoalReached`). A house without cells is never reached. `houseGoal()` builds it from the house plan;
  the walk keeps the house so that a re-plan on the way rebuilds the same goal (`routeGoalOf`).
- **Two end tests, on purpose.** `routeGoalReached` (A*) is exact; `walkGoalReached` (the walk's end test, Remake's
  `CheckWalkComplete`) rounds the length half to even first. At distance 100 a route ends on a straight neighbour but a
  walk also ends on a diagonal one (`Round(1.41) = 1`). So a walk may stop short of its route.
- **Limits.** `distance100` in `[0, kMaxDistance100]` and the target within `targetInBounds` (checked on load too).

## Starting a walk

- `walkUnit(id, route)` gives a given route unchecked against passability (a step off the map ends the walk); false for
  a dead unit or a route over `kMaxRouteLength`.
- `walkUnitTo(id, goal, mode)` and the house overload plan with `planRoute` and return false and change nothing when
  there is no route, the unit is dead or the goal is out of bounds. A route is planned from `unit.next`, the tile the
  unit is on or stepping onto. Starting a walk releases a fight vertex the unit may hold.
- `stepToDoor` (`door_walk.hpp`) is the shared caller-side step into a house: on the door tile it calls `enterHouse`
  (`Entering` or `Held`), else `walkUnitTo` the door tile (`Walking` or `NoRoute`). `leaveIfInside` steps a unit out of a
  house first. Tasks keep their own phase writes ([../../economy/](../../economy/README.md)).

## `planRoute`

1. A start that already meets `walkGoalReached` gives an empty route.
2. The kind is the unit type's `passabilityOf`. A unit standing on a tile it cannot walk (a digged tile after its task
   ended) gets that tile as `extraWalk`; a digging builder gets its own digged tiles (`digWalkMask`).
3. `RouteMode`, chosen by the task, not by the unit type:
   - `Free`: the type's own passability (soldiers, animals, groups, a civilian on foot).
   - `Road`: `WalkRoad` tiles only; no route from off the target's network.
   - `RoadLeadIn`: from off the network, first on foot to the network tile of lowest A* cost (`toRoadArea`), then by road.
   - A road mode whose target tile has no road area walks `Free` (the road is advised, not required).
4. With `avoidLocked` (an interaction re-plan around a busy unit) a road route uses `Walk` plus `offRoad` costs, so it
   may leave the road at a cost.
5. A route over `kMaxRouteLength` (65535) steps is refused.

## Changing the goal on the way

`takeNewGoal` runs on a node, also while waiting, but not while pushed or in an agreed exchange. It plans from the unit's
tile from scratch and replaces route, target, distance and house; the interaction state stays, as in Remake. No route
ends the walk. Today only group member orders ([../groups/orders-and-member-task.md](../groups/orders-and-member-task.md))
and the deliver task of a serf following a builder (`deliver.cpp`) set `newTarget`.

## Helpers

- `closestTile(id, target)`: the first of `walk.closestTileDepth` spiral tiles passable for the unit, in its
  `WalkConnect` area and free of other units (its own does not count); the unit's `next` when none
  ([../grid/unit-placement.md](../grid/unit-placement.md)).
- `routeLength100(from, to, mode)`: route length in 1/100 tile (100 straight, 141 diagonal), for logistics costs.
- `roadConnected(a, b)`: both on one `WalkRoad` area, O(1).

## Invariants

- A walk with a goal (`distance100 != kNoGoal`) has its target in bounds; a walk with a house has a goal. Load checks both.
- A saved walk keeps its `mode`; every new route on the way uses it.

## Deviations from Remake

- Routes are not cached ([astar.md](astar.md)).
- Remake's `GetClosestRoad` (spiral to the nearest road tile) is not built; the lead-in goes to the lowest-f tile of the
  target's network, as `Route_ReturnToWalkable` does.
- A walk has no target unit: Remake's walk re-plans to a moving unit every `Max(Round(distance) div 8, 1)` nodes by
  itself; here the order giver sets `newTarget` (the deliver task does, to follow a builder).
- Fog and visibility rules on orders are not part of routing; see the fog documents.

## Gaps

- No walk-level tracking of a moving target unit (above); each order giver does its own.
- Per-tick node budget or request queue: rejected in ADR-0009; none exists.

## Tests

`tests/sim/pathfinder_test.cpp`: "walkUnitTo walks the Pathfinder's route", "A walk to a distance ends on a diagonal
neighbour A* would not stop on", "walkUnitTo is deterministic: the same orders give the same state hash every tick",
"closestTile takes the first of 256 spiral tiles ...". `tests/sim/road_route_test.cpp`: "A walk in each route mode
survives a round trip and continues the same", "roadConnected follows the road network through terrain changes",
"roadConnected joins roads through edges, not corners", "A unit on a road route never leaves the road". No dedicated
test for `takeNewGoal`, `routeLength100` or `stepToDoor`.
