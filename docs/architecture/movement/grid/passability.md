# Passability

Part of the movement architecture ([README](../README.md)). Code: `passability.hpp/.cpp`, `direction.hpp`,
`walk_connect.hpp` (`PassabilityCache`, `canStepDiagonal`). Kind flags, object flags and deposit flags come from the
data tables `terrain_kinds`, `map_elements` and the deposit table in `kr::data`, not from code.

## State

`PassabilityCache` (one per `World`) holds per tile a `PassabilityMask` (one bit per `Passability`: `Walk`, `Wolf`,
`Fish`, `Crab`, `WalkRoad`) and a `diagonalBlocked` byte, plus the area ids ([walk-areas.md](walk-areas.md)). It is
derived from `Terrain` and `PassabilityRules`, never saved or hashed; `World::rebuildCaches` refills it after a load.
`Unit` types map to one passability through `World::passabilityOf` (the type table's `passability` field).

## Rules

`computePassability(TileSurroundings, rules)` is a pure function of one tile and its four corner vertices:

- The tile lock decides first: `House` and `Digged` give no bit at all; `None`, `Fenced`, `RoadWork` and `FieldWork`
  let the rules below run.
- `Walk`: the tile's object is not `allBlocked`, the slope is gentle and the terrain has the walkable flag.
- `WalkRoad`: `Walk` plus a `Road` overlay.
- `Wolf`: open, gentle, not a crop field and the soil flag. Roads do not stop wolves.
- `Crab`: open, gentle, not a crop field, the sand flag, and no `Dig4` or `Road` overlay.
- `Fish`: the water flag only; objects, slopes and overlays are ignored.
- Terrain flags of a tile follow KaM Remake `TileHasParameter`: a tile without layers asks its base tile; a layered
  tile needs the flag on 3 of 4 corner kinds (`Walk` also accepts 2 when the base has it). A lava or abyss corner
  (`impassableCorner`) clears every flag. The base is the tile's override (set by the map import), else derived from
  the corners: the corner kind with the lowest `kindOrder`. A known deposit replaces the base as a plain tile.
- Slope: `slopeBelow(corners, scale, limit)` compares `|dh|` of the tile's sides and diagonals against `limit`
  (walking 25, houses 18; the right side and the NE-SW diagonal against `2 * limit`, asymmetric as in the Remake).
  Heights are compared in Remake units: `HeightScale::Terrain` values go through `remakeHeightOf`, the inverse of the
  import's `round(h * 17 / 10)`, so converted maps pass exactly the tiles the Remake passes.
- `tileRoadable` (strict corner rule, no-road corners veto) and `tileIsSoil` serve construction and fields, see
  [roads-and-fields](../../economy/construction/roads-and-fields.md); they ignore objects, slopes and overlays.

## Diagonal steps

`canStepDiagonal(diagonalBlocked, width, from, to)` (KaM Remake `CanWalkDiagonally`) is the one rule shared by
`WalkConnect`, A*, the walk-area search, animals and interactions. A diagonal crosses the vertex that is the top-left
corner of the lower-right tile of the pair, so only that tile's object (`diagonalBlocked`) decides; straight steps
always pass. It does not look at the two side tiles. `Direction` (N..NW, 0..7, equal to the mission script values),
`neighbour` and `diagLength100` (`100 * max + 41 * min`, the Remake's `GetLengthDiag` in integers) live in
`direction.hpp`.

## Update

`World::tick` calls `PassabilityCache::update` with the dirty rectangle widened by one tile to the north and west (a
vertex belongs to four tiles); house, field, road and dig code call it for their own footprints. `update` recomputes
the tiles of the rectangle and, when any mask or diagonal byte changed, relabels the areas of the whole map, so ids
equal a rebuild. It returns whether anything changed, and a change marks the logistics pass dirty.

## Invariants

- Same terrain, same masks: the cache equals a fresh `rebuild` (tested, including a campaign map).
- A tile with a house or dug lock has mask 0.
- No float: heights are integers in both scales.

## Deviations from Remake

None numbered. Kinds and tiles are stored per vertex and composed by the shader (deviation #1); the passability result
is the Remake's.

## Gaps

- `tileSurroundings` leaves `TileSurroundings::cropField` false; `PassabilityCache` sets it from its own crop byte per
  tile, fed from the field registry (`rebuild` in `World::rebuildCaches`, `setCropField` where the registry gains or
  loses an entry). `playerSurroundings` (a hand's belief) does not set it.
- Fog: what a hand believes passable (`playerSurroundings`, `believesPassable`) is described in
  [fog-of-war.md](../../../design/fog-of-war.md), not here.

## Tests

`tests/sim/passability_test.cpp`: kind flags, corner rule, roadable rule, blocking objects, roads and fields, house and
dig locks, the height threshold in both scales, base override, deposits, `remakeHeightOf` over the whole range.
`tests/sim/unit_test.cpp` "The passability cache follows houses and terrain edits". `canStepDiagonal` is covered through `walk_connect_test.cpp` and `walk_area_test.cpp`; no dedicated test of
`diagLength100`.
