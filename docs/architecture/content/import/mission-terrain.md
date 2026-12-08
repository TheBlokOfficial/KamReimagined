# Mission terrain pass

Part of the content architecture ([README](../README.md)). Code: `src/content/src/mission_terrain.cpp/.hpp`
(`applyMissionTerrain`, class `MissionTerrain`), called from `original_map.cpp` `loadOriginalMap(map, transitions,
mission, rules)`. Input: the parsed `.dat` ([mission-script.md](mission-script.md)) over the terrain of the `.map`
([map-file.md](map-file.md)). Research: `docs/research/kam-remake/house-placement.md`, `tile-overlays.md`.

## What the pass does

One walk over the script's commands in file order, then a second step for roads, then a clean-up. It changes the
terrain the `.map` gave (objects, overlays, the saved tile looks, Remake-unit heights) and collects entities in the
result: houses, fields, goals, alliances, locks, clear-ups, colours (the last four: [mission-extras.md](mission-extras.md)),
units ([mission-units.md](mission-units.md)). The world gets them later through `populateWorld` and `World`.

Order, as in KaM Remake (a different order gives different results):
1. `SET_CURR_PLAYER` selects the hand. A number outside `0..kMaxPlayers-1` is ignored and the previous hand stays.
   Every command except `SET_UNIT` (animals) is dropped while no hand is current.
2. Immediately, in file order: `SET_HOUSE`, `SET_STOCK` (house part), fields, units, wares, colours, goals and the rest.
3. After the last command, per hand in hand order: its road list is laid, then each road tile flattens the ground.
4. `keepStandingFields` prunes the field list.

## Houses

- `SET_HOUSE id x y`: `x, y` is the house position (the plan's anchor), and the plan tiles are walked rows from the top,
  each from the left. The house is placed only when every plan tile passes the Remake test (`placeProblem`): inside the
  map inset of one tile, walkable (`isWalkable`: 3 walkable corners, or 2 with a walkable base tile, never lava or
  abyss), not a corn or wine field, a deposit under a mine's tiles (`isGoodForMine`), no house on or beside the tile
  (3 x 3). Then `unitOnPlan`: a unit placed earlier in the file blocks it. A refusal is a warning, counted in
  `housesRejected` (and `housesRejectedByUnits`), and the house is left out; the next `SET_HOUSE_REPAIR_MODE` then has no
  target.
- An unknown script id, or an id in a hole of the Remake table (26), is `no such house type`. A missing parameter, a
  point off the vertex grid or an id outside the table is skipped without a word, as Remake does.
- `placeHouse`: locks every plan tile in the pass's own `m_houseTiles` first, then the entrance gets a `Road`
  overlay and every plan tile loses its object (trees too), then each plan tile flattens. Tiles off the map are dropped
  from the plan. The `TileLock::House` is not set here: `World::insertBuiltHouse` sets it from the result.
- `SET_STOCK x y`: a storehouse at `(x, y)` with no check; its roads are the three tiles of the row below, from `x` to
  `x - 2` (the entrance is `x - 1`). `populateWorld` later refuses such a house when a plan tile is off the map or locked
  by another house, and counts it in `PopulateFailures::houses`.
- Wares: `ADD_WARE` and `ADD_WARE_TO_SECOND` fill the current hand's first and second storehouse placed so far;
  `ADD_WARE_TO_LAST` the last `SET_HOUSE` house; `ADD_WEAPON` the hand's first barracks (arms wares only). The amount is
  clamped as Remake does: below 0 or missing is 65535, the stock saturates at 65535. Only a storehouse (any ware) and a
  barracks (arms) hold mission wares (`MissionHouse::stock`); a recipe house's input or output slots are not filled.
  Which wares are arms comes from `wares.json`; without a ware table none are.

## Fields

`SET_FIELD`, `SET_FIELD_STAGED`, `SET_WINEFIELD`, `SET_WINEFIELD_STAGED` (stage from the third parameter, low 8 bits).
`addField` counts the field, takes over the stage of a crop object already on the tile, and `setField` replaces the
tile's saved look: base tile of the stage, rotation 0, transition layers dropped, and the crop object. A stage past the
table changes nothing. Whether a tile is a field is decided by the registry (`m_fieldTiles`), not by the tile look
([ADR-0019](../../../decisions/0019-economy-g3.md) §11). The field's age is not drawn here but by
`World::insertMissionField` ([fields.md](../../economy/production/fields.md)). Stage tables: `map_objects.json`.

## Roads and flattening

- `SET_STREET x y` adds a road tile for the current hand; `SET_STOCK` adds its three. Roads wait until the end, so units
  and houses placed earlier never saw them.
- `layRoads` per hand: sets the `Road` overlay, removes wine or corn objects (the base tile of the field stays), and
  removes objects whose `killByRoad` rule (`map_objects.json`: `NwCorner`, `West`) is satisfied by the new neighbours.
- `flatten(tile)` is `DoFlattenTerrain` at depth 1: the four corners move halfway to the rounded average of themselves
  and their factorable neighbours (`factorable`: no corner of the four tiles around the vertex has a kind marked not
  factorable in `terrain_kinds.json`), but only where the vertex is not under a house (`m_canElevate`). The rounding is
  half-to-even on Remake integer heights (`roundHalfEven`), so the pass works on the `.map` heights, not on scaled ones;
  `loadOriginalMap` scales them after (`scaleMapHeight`).
- `m_canElevate` refreshes after each flatten and during a house it lags behind the locks on purpose; this is what
  makes the plan's corners move as in Remake ([house-placement.md](../../../research/kam-remake/house-placement.md) 6.1).
- `keepStandingFields`: of several commands on one tile the last wins; a field now under a house, or no longer a field
  after a road, is dropped. Fields come out row-major by tile.
- Afterwards `loadOriginalMap` sets each tile's passability base (`setTileBases`), deposits by base tile when the tile
  has no transition layer (`setDeposits`, `deposits.json`) and the mine sites (`isGoodForMine` for iron and gold, fields
  counted), then scales the heights.

## Invariants

- Deterministic: no random numbers and no floats; heights are integers, the only rounding is half-to-even.
- The pass changes `Terrain` objects, overlays, tile bases, deposits and heights, never its locks. A saved world needs no
  map file: the result is complete in the world.
- Warnings never stop the mission: `MissionTerrainStats::warnings` carries `"<command> <params> (player n): <problem>"`.

## Deviations from Remake

None numbered in [deviations.md](../../../design/deviations.md). Differences of the pass itself: `EnsureWalkable` (the
recursive flattening of tiles that became too steep) is left out ([ADR-0007](../../../decisions/0007-houses.md) point 3);
the field age is not modelled here; wares reach only a storehouse and a barracks.

## Gaps

- The result depends on the `tiles.json` and `terrain_kinds.json` tables; a tile id they do not define counts as neither
  walkable nor a field.
- Recipe house stock (`ADD_WARE_TO_LAST` on a bakery) is dropped without a warning.
- An own mission format would carry the same data (houses, fields, roads) directly: proposed, not built.

## Tests

`tests/content/mission_houses_test.cpp`: placing, refusal cases, plan flattening with vertex locks, roads next to a
house, `SET_STOCK`, repair mode, `populateWorld` skipping a bad house, ware commands, colours, campaign houses.
`tests/content/original_map_test.cpp`: roads, objects killed by roads, flattening in Remake units, non-factorable
corners, fields and the registry. Every campaign mission loads in the `[kam][slow]` case "every KaM Remake campaign
mission loads with its map". `tests/content/mission_determinism_test.cpp`: a real mission runs alike twice.
