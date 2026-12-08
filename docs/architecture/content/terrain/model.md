# Terrain model

Part of the [content architecture](../README.md). Code: `src/sim/include/kr/sim/terrain.hpp`, `terrain_kind.hpp`,
`terrain_dirty.hpp`, `terrain_flatten.hpp`; `src/sim/src/terrain.cpp`, `terrain_flatten.cpp`. The type is `sim`'s; it sits
in this tree because the import fills it and a generator will produce it. Decided by
[ADR-0004](../../../decisions/0004-terrain.md) (Polish).

## State

`sim::Terrain` is one structure-of-arrays, row-major, sized at run time: a map of W x H tiles has (W+1) x (H+1) vertices
(W is Remake's `MapX - 1`). Edges run 1..`Terrain::kMaxEdge` (1024); the constructor asserts and clamps in release.

| Layer | Grid | Holds |
|---|---|---|
| heights | vertex | `u8`, whole byte 0..255 (`kMaxHeight`) |
| kinds | vertex | `TerrainKind` (30 values, numbering of Remake's `TKMTerrainKind`, so converted maps need no table) |
| objects | tile | Remake map-object id, `kNoObject` = 255; `Terrain` does not interpret it |
| overlays | tile | `TileOverlay`: None, Dig1..Dig4, Road, WineSoil |
| locks | tile | `TileLock`: None, House, Fenced, Digged, RoadWork, FieldWork |
| tileBases | tile | `kTileBaseNone`, or `kTileBaseSet` (+ `kTileBaseLayered`) with the base tile's passability flags |
| mineSites | tile | bits `kMineSiteIron`, `kMineSiteGold`: the tile suits that mine |
| deposits | tile | `kDepositNone` or stage (bits 0-2) + resource << 3 + `kDepositExhausted` |

A new terrain is flat: height 0, Grass, nothing else. Kinds, overlays, locks, base overrides, mine sites and deposits have
a validity rule (`isValidTerrainKind`, `isValidTileBase`, `isValidDeposit`; the other setters check the enumerator or
mask); a setter asserts and in release stores the neutral value. Heights and object ids accept every byte.

## Rules

- **Logic on tiles, kind and height on vertices.** A tile's four corner kinds and heights drive passability
  ([passability](../../movement/grid/passability.md)); the tile id is not state. Deviation #4 (dual grid).
- **Height scale.** One Remake unit is 17/10 of ours: import uses `scaleMapHeight` (round half up, clamped to 255);
  `remakeHeightOf` is its inverse, exact for converted heights, so passability thresholds stay Remake's. Both are in
  `passability.hpp`. A height edited in game gets the nearest Remake height.
- **Properties of kinds are data**, not in the enum: `assets_src/terrain/terrain_kinds.json` ([look-data.md](look-data.md)).
- **Base override and mine sites belong to the original tile.** `setVertexKind` with a different kind clears both on the
  (up to) four tiles sharing the vertex; deposits stay. A deposit tile's passability comes from `deposits.json`, never from
  its corners ([deposits](../../economy/production/deposits.md)).
- **Locks.** Fenced, Digged and House lie exactly on house footprints of the matching build state; RoadWork and FieldWork
  mark work in progress. Digged blocks units like House. A vertex may change height only while none of its four tiles is
  House: derived from the locks, never stored.
- **Mine-site bits and base overrides are computed by the import** from the original tile and only read by `sim`.
  Terrain made by `generateTerrain` has neither ([generator.md](generator.md)).

## Change reporting

Two reports, different consumers.

- **`TerrainDirty`** (`terrain_dirty.hpp`): one bounding `VertexRect` (half-open, vertex coordinates) plus a
  `TerrainDirtyMask` (Height, Kind, Object, Overlay, Field, Deposit) merged over a tick. `World` collects it in
  `m_tickDirty`, runs the passability update over the rect widened by one vertex (a vertex is a corner of four tiles) and
  marks logistics dirty, then keeps a copy as `lastTerrainDirty()` for `game` and `render`. Only changed vertices are
  covered; a consumer widens it for anything derived from neighbours (lighting, looks).
- **Journals** `tileWrites()` and `vertexWrites()`: one row per changing write, holding the state before it, so the first
  row of a tile is its state before the tick. They feed the fog memory
  ([fog-of-war.md](../../../design/fog-of-war.md)). Not saved or hashed; `World` clears them at the start of each tick.

The setters of object, overlay, lock and deposit journal only a changing write; so do height and kind. A command that
writes an unchanged value reports nothing, so consumers never rebuild for a no-op edit.

Commands that change terrain from outside: `SetVertexHeight`, `AdjustVertexHeight` (clamped to 0..255) and
`SetVertexKind` (`world_commands.cpp`); an out-of-range position or unknown kind is ignored. Dig, stone, ore, tree and
field code write through the setters and mark `m_tickDirty` themselves.

## Flatten

`flattenTile` (`terrain_flatten.cpp`) is Remake's flatten under a dug house plot, in Remake height units. Each of the
tile's four corners moves halfway to the average of the four corners and the factorable outer neighbours (kinds with
`factorable: true`; mines, lava, abyss and Custom are left out), halves rounding to even like Delphi's `Round`. A corner
touching a House-locked tile stays, unless `ignoreElevate` (the stone dig uses it to keep a mountain walkable, and from
depth 16 on the rule is dropped for the recursion). A walkable tile of the 3 x 3 around that the change makes too steep is
flattened in turn, to depth 32. Changed vertices go into the caller's `TerrainDirty` (mask Height). The last vertex
column and row always move, as in Remake.

## Saves and hash

`visit` describes the layers once for save, load, hash and schema: dimensions first (so equal byte counts of different
shape do not collide), then the eight arrays in table order. Load is rejected unless edges are in 1..1024, array sizes
match and every kind, overlay, lock, base, mine-site and deposit byte is valid; a failed load leaves the target unchanged.
Journals and the dirty rectangle are not terrain state (`World` saves `lastTerrainDirty` itself,
[saves.md](../../saves.md)).

## Gaps

- Objects carry Remake ids that `sim` reads only through passability and tree code; there is no own object table in the
  terrain (map-object rules: [map-objects.md](../import/map-objects.md)).
- The ground under a stone deposit is not remembered on new maps; deviation #42, proposed, not built.
- `SetVertexHeight` and `AdjustVertexHeight` check only the position, not the House rule above; only the flatten applies
  it (`canElevate`). An editor that needs the rule must add it.

## Tests

`tests/sim/terrain_test.cpp`: objects stored per tile and in the hash, overlays stored and in the hash, a kind change
clears the base override. `tests/sim/terrain_flatten_test.cpp`: averaging and halving, exclusion of ore kinds and
round-half-even, House lock, steep-neighbour recursion. `tests/sim/world_save_test.cpp` covers save and load of a world
with its terrain; `tests/sim/passability_test.cpp` uses the height scale. Deposit bytes run through `stone_dig_test`
and `ore_dig_test`. No dedicated test of locks, mine-site bits, load rejection of invalid bytes or the journals.
