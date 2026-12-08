# Walk areas

Part of the movement architecture ([README](../README.md)). Code: `walk_connect.hpp/.cpp` (`labelWalkConnect`,
`PassabilityCache`), `walk_area.hpp/.cpp` (`walkAreaWithin`). Passability bits come from
[passability.md](passability.md).

## WalkConnect: area ids

`labelWalkConnect` numbers the connected components of the tiles passable for one `Passability` (KaM Remake
`UpdateWalkConnect`, flood-fill variant). Two tiles with the same non-zero id are mutually reachable by walking, which
gives A*, placement and orders an exact reachability test before any search.

- `PassabilityCache` keeps one id array per `Passability` and `areaCount`; read with `walkConnectAt(x, y, passability)`.
- Neighbourhood: 8 neighbours, a diagonal only where `canStepDiagonal` allows it ([passability.md](passability.md)).
  `WalkRoad` uses 4 neighbours, as the Remake's road network does, so roads touching only at a corner are separate
  areas although A* may step diagonally between them.
- `kNoArea` (0) marks an impassable tile and a single-tile island, which the Remake's flood fill also leaves
  unnumbered. Two such tiles therefore never compare as connected, and a one-tile island cannot be targeted by a
  group order even from itself (`leaderReaches` compares ids).
- Ids are `1..count` in row-major order of each area's first tile, so a given terrain always gets the same ids.
- Update: `update(terrain, rules, rect)` recomputes the rect and relabels the whole map when anything changed. The
  Remake relabels locally; ours would save little on our map sizes and could number differently from a rebuild.
  Ids after an update equal a rebuild.

## Users of the ids

- Placement and orders: `World::closestTile`, `leaderReaches`, `reachableWalkTarget`
  ([unit-placement.md](unit-placement.md)); mission placement keeps a unit in the area of the tile it asked for.
- A*: an exact area test before the search; see [astar.md](../pathfinding/astar.md).

## WalkArea: cost window

`walkAreaWithin(cache, start, maxCost)` returns every tile whose cheapest `Walk` path from `start` costs at most
`maxCost`, with a straight step costing 5 and a diagonal 7 (`kWalkAreaStraightCost`, `kWalkAreaDiagonalCost`,
ADR-0019 point 7). The search is a bucket queue (Dial) over a window of `maxCost / 5` tiles around `start`.

- The result is row-major (y, then x), never in fill order, because house workers build work candidates from it.
- Empty when `start` is off the map or not `Walk`-passable.
- Units do not block it: it measures terrain distance only. Costs are integers; no float.
- Used by `house_work.cpp` to list the tiles within `fieldRange` of a worker's door where field work may go
  ([work-cycle](../../economy/production/work-cycle.md)).

## Invariants

- Area ids depend only on passability and diagonal bytes, so they are never saved; rebuilt after load.
- `walkAreaWithin` is a pure function of the cache; it holds no state between calls.

## Deviations from Remake

None numbered. The Remake's local relabel is replaced by a full relabel with the same result.

## Gaps

- The relabel of the whole map on any change is O(map) per tick that changes a passability.
- `walkAreaWithin` allocates its window on every call; no cache.

## Tests

`tests/sim/walk_connect_test.cpp`: row-major numbering, single-tile islands at 0, diagonals blocked by the corner
object, cache update equals rebuild, a Remake campaign map labelled deterministically.
`tests/sim/walk_area_test.cpp`: cost bounds for straight and diagonal paths, detour around a wall, blocked diagonal,
row-major order and empty result from a blocked start. No dedicated test of the 4-neighbour `WalkRoad` rule apart from
`tests/sim/road_route_test.cpp` (routes along roads).
