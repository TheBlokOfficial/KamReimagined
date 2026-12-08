# Unit placement

Part of the movement architecture ([README](../README.md)). Code: `placement.hpp/.cpp` (pure functions),
`world.cpp` (`canPlaceUnit`, `createUnit`, `insertUnit`, `insertGroup`), `unit_walk.cpp` (`closestTile`),
`group_order.cpp` (`reachableWalkTarget`, `leaderReaches`). Callers: the mission import (`src/content`
`mission_units.cpp`), recruitment, group orders. Research: `docs/research/kam-remake/unit-placement.md` (Polish).

## Pure rules (`placement.hpp`)

What counts as a free tile is the caller's predicate; these functions know no passability or occupancy.

- `positionFromIndex(origin, i)`: the search spiral of KaM Remake `GetPositionFromIndex`. Index 0 is the tile itself;
  ring r (indices `(2r-1)^2 .. (2r+1)^2 - 1`) runs clockwise from the top middle tile (0,-r) right, down, left, up and
  right again to (-1,-r). It is a formula, so orders may search 256 tiles and more; bound `kMaxSpiralIndex`.
- `findPlace(desired, mapW, mapH, isFree, depth)`: the first of `depth` candidates that is on the map and accepted by
  `isFree`. Off-map candidates are skipped without calling `isFree` and without shifting later indices. The default
  depth `kSpiralSize` is 51 (the tile, rings 1..3, two tiles of ring 4: `MAX_UNITS_AROUND_HOUSE + 1`); orders use
  `movement.json` `walk.closestTileDepth` (256, `GetClosestTile`).
- `groupOffset(dir, index, unitsPerRow)` and `positionInGroup`: the formation slot of member `index`, equal to
  `GetPositionInGroup2`. The leader (index 0) stands on the origin; the others fill rows of `unitsPerRow` from the
  left, the leader in the middle of the front row, rows stacking behind. Diagonal facings rotate by an integer matrix and
  lose `kDiagLoss` per tile as the Remake's 1.41 stretch does (no sin/cos). `positionInGroup` reports `fits = false`
  when the unclamped tile is off the map; the member is skipped and a clamped tile is returned for the caller.
- Bounds: counts and `unitsPerRow` up to `kMaxGroupParameter` (65535, the Remake's Word).

## World functions

- `canPlaceUnit(type, tile)`: the type is known, the tile is on the map and free in `UnitOccupancy`. It does not test
  passability: the callers' predicates do ([occupancy.md](occupancy.md)).
- `insertUnit(type, owner, tile, dir, condition, fishCount)`: refuses (empty id) an occupied or off-map tile, an
  unknown type or owner, a direction outside 0..7 or a full pool, changing nothing.
- `insertGroup(owner, dir, unitsPerRow, members)`: all or nothing. It checks every member tile and rejects duplicates
  before creating anything; the first member carries the flag; `orderTile` starts at the first member's tile.
- `createUnit` sets the still frame of the direction, full hit points, a locked 10-tick `Stay` for animals, adds the
  unit to the hand's statistics and marks the logistics pass dirty.

## Placement by callers

- `closestTile(unit, target)`: the first `closestTileDepth` spiral tile passable for the unit, in the WalkConnect area of
  the unit's own tile and free (or held by the unit itself); the unit's tile when none, so it stays. Where an order to an
  unwalkable or taken tile leads (ADR-0009 pkt 6).
- `reachableWalkTarget(group, vertex)`: the target of a group walk: the vertex itself when the leader reaches it or has no
  area to compare, else the nearest reachable tile within 16 tiles (distance, then y, then x), else none. The vertex
  past the last tile column or row is tested by the tile it closes. Fog rules on orders: see
  [fog-of-war.md](../../../design/fog-of-war.md) "Unreachable target".
- Mission placement (SET_UNIT, SET_GROUP) uses `findPlace` over passability for the type, a free tile and the area of
  the requested tile, in file order; an unplaceable member is skipped and the mission goes on.

## Invariants

- One unit per tile at creation; a group that does not fit whole is not created.
- Spiral order and formation offsets equal the Remake's, tile by tile (tested against a trigonometric reference).
- Placement draws no random numbers; start conditions are drawn by the mission import, not here.

## Deviations from Remake

None numbered. Rotation by integer matrix instead of floating point; the result is the same for every offset tested
(`|m| <= 5000`). A group with zero units per row crashes the Remake's `GetPositionInGroup2`; `insertGroup` returns an
empty id instead.

## Gaps

- `canPlaceUnit` ignores passability; a caller that forgets its predicate can place a unit on water.

## Tests

`tests/sim/placement_test.cpp`: spiral (T4), formations in all directions against a reference (T5), off-map members,
`findPlace`, rings past 51. `tests/sim/unit_test.cpp`: `insertUnit` and `insertGroup` cases (refusal, all-or-nothing,
flag bearer). `tests/content/mission_units_test.cpp`: spiral through missions, group stepping around another, area of
the asked tile, fish need water, 51 taken tiles, a unit placed before or after a house. `closestTile` is covered by
`group_order_test.cpp` "An order to the last vertex column sends members to the closest free tiles"; no dedicated test
of `reachableWalkTarget`.
