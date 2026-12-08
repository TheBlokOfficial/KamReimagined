# Map objects

Part of the content architecture ([README](../README.md)). Code: `src/data/` `map_elements.hpp/.cpp` (`mapelem.dat`),
`map_object_rules.hpp/.cpp` (`map_objects.json`). Data: `assets_src/objects/map_objects.json`. A map object is a
Remake object id 0..255 stored per tile in the `.map` ([map-file.md](map-file.md)); the simulation keeps only the id
(`Terrain::objectAt`) and learns what it means from two tables, one per source. Format and sprite research:
[sprites-mapelem](../../../research/kam-remake/sprites-mapelem.md).

## Two tables

| Table | Source | Holds |
|---|---|---|
| `MapElements` (256 `MapElement`) | `mapelem.dat`, packed by the import as the `mapelem` entry | sprite frames, `diagonalBlocked`, `allBlocked`, `wineOrCorn`, `dontPlantNear`, `canBeRemoved`, `stump` |
| `MapObjectRuleTable` | `map_objects.json` (ADR-0005) | `killByRoad` per object, corn and wine field stages, tree species and ages, sapling sets |

Rules the Remake keeps in Pascal tables (`KillByRoad`, `CHOPABLE_TREES`, field stages) are data here, so a new rule is a
new optional key of an entry. The numbers are in the file, not repeated here.

## `mapelem.dat`

- A bare array of 99-byte little-endian records, no header; record i is object i. A size that is not a multiple of 99,
  more than 256 records, or a frame count outside 0..30 is an error (`MapElementsError`); the first one found is
  reported. Ids the file does not define are all-zero: no frames, not blocked.
- Read: 30 `i16` animation steps (0-based sprite indices, sprite = step + 1), frame count, then the flags as 4-byte
  `LongBool` (any non-zero is true) and `stump` (`-1` for ordinary objects, other values mark a falling tree). `MoveX`,
  `MoveY`, `CuttableTree` and `CanGrow` are unused by Remake and skipped. Steps past the frame count are zeroed so
  equal objects compare equal.
- Object 63 is overwritten after loading, as Remake does: a removable one-frame object, sprite 17. The result is what
  Remake shows, not what the file says.
- Reserved ids: 61 (`kMapElementBlock`, an invisible wall), 254 (`kMapElementInvisible`, an attribute-less object that
  clears a tile), 255 (no object).
- Consumers: `PassabilityRules` (`allBlocked`, `diagonalBlocked`, see [passability](../../movement/grid/passability.md)),
  the build query (`canBeRemoved`: a house may go over such an object), tree growth (`dontPlantNear`, frame counts
  of fall objects), `wineOrCorn` (fields, and the render layer's sub-sprites), the mission road code.

## `map_objects.json`

One JSON object, strict keys; an unknown key is an error with file, line and column.

- `objects`: `{"id", "killByRoad"}` entries, each id at most once. `killByRoad`: `never` (default), `nwCorner` (the
  object goes when all four tiles around its north-west vertex have a road), `west` (when the tile west of it has a
  road). The mission import applies it when it lays the script's roads
  ([mission-terrain.md](mission-terrain.md)); crop objects (`wineOrCorn`) go with any road laid on the tile.
- `fields.corn`, `fields.wine`: growth stages `{tile, object, fromAge, stubble, missionDraw}`. `object` is an id, absent
  (no object) or `"keep"` (the tile keeps its object). A kind's non-stubble stages have strictly ascending `fromAge`
  ending at 255 (ripe); corn has exactly one stubble stage, wine none; `ripenAt` per kind is above every growing stage
  and below 255. `missionDraw` (1..254) lets a mission field start at `fromAge` plus a draw, and must stay inside its
  stage. `fieldStageIndex(stages, age, stubble)` picks the stage for an age.
- `trees`: species with six objects each (`age1`, `age2`, `age3`, `full`, `fall`, `stump`, ids 0..254). `treeAges` is
  required when `trees` is listed, strictly ascending from `age1 >= 1`. A map-placed tree of a stage's object starts at
  that stage's age. Only the `full` object is felled.
- `saplings`: sets `{kinds, species}`; every terrain kind in at most one set, species are indices into `trees`, the
  list not empty. A woodcutter plants one drawn at random from the set of the tile's kind.
- `parseMapObjectRules(json, terrainKindCount)` bounds sapling kinds by the kind count; errors are `JsonError` with
  position, `readMapObjectRules` adds the path.

## Placement on load

`copyObjects` stores the file's id on the tile; ids above 255 become none. Nothing else is interpreted at import except
by the mission pass: fields set their stage tile and crop object, roads remove `KillByRoad` objects, and trees are
planted at the age of their stage. The terrain keeps no per-object state.

## Invariants

- Both tables are read-only after load and indexed by object id without bounds checks beyond 0..255.
- Same files, same tables; no float, no hashed iteration.
- `map_objects.json` ids and `mapelem.dat` record numbers refer to the same ids as the `.map` and the scenario palette.

## Deviations from Remake

- Rules that Remake keeps in code live in `map_objects.json`; the content is the Remake's.
- Object 63 override is applied inside the reader, so no later code needs to know it.
- Field ages and the `missionDraw` start ages are our representation of Remake's field stage and mission `SetField` draw.

## Gaps

- The sim treats the id as opaque; an object not in either table (a generated map's new object) needs a `mapelem.dat`
  record, so new content objects wait for a pack format change (proposed, not built).
- `stump` is read but only `-1` versus other is meaningful; no other use.
- Object animation (frame stepping, falling tree timing) is a render concern, not documented here.

## Tests

`tests/data/map_elements_test.cpp`: records and missing ids, the object 63 override, malformed files, the installed
`mapelem.dat` (skipped without `KR_KAM_REMAKE_DIR`). `tests/data/mission_script_test.cpp` (despite its name) holds the
`map_object_rules` cases: the shipped `KillByRoad` table, field stages and their ages, bad values, repeated ids,
`treeAges`, sapling sets. `tests/content/original_map_test.cpp` "Mission roads remove field objects and the objects
KillByRoad marks" and the object-copy case cover the loader side. No dedicated test of `fieldStageIndex` apart from the
field cases above.
