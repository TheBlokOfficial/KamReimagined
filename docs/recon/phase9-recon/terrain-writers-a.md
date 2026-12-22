# terrain-writers-a

**Goal.** The tree, field, road, house and plan writers of `World` write terrain through `TerrainState` mutators instead
of the migration seam, with the same hash, save bytes, logistics marks and passability at every step.

**Depends on.** terrain-state-core (`TerrainState`, its seam and `tests/sim/terrain_state_test.cpp` are on main).
The terrain guard tests (`tests/content/terrain_invariants.hpp`, scenario `local/terrain_work`) are on main.
Design: [terrain-state](../../design/terrain-state.md), [ADR-0052](../../decisions/0052-terrain-state.md).
terrain-writers-b follows this slice.

**Files to change.**

- `src/sim/src/`: `tree_growth.cpp`, `field_growth.cpp`, `world_fields.cpp`, `build_field.cpp`, `world_houses.cpp`,
  `plan.cpp`, `world.cpp` (three calls)
- `src/sim/include/kr/sim/world.hpp`

**Public signatures to add.** None. Private `World` declarations become:

```cpp
[[nodiscard]] bool fieldAllowed(const FieldEntry& entry,
                                std::optional<std::uint8_t> object = std::nullopt) const noexcept;
void growTrees();
void updateFallingTrees();
void growFields();
void setTreeObject(std::uint32_t tile, std::uint8_t object) noexcept;
```

`setTileOverlay`, `refreshFieldWork`, `setField` and `flattenSiteTile` keep their signatures.

**Size.** About 1250 lines to read, 110 to write.

## Mutators used

All are declared by core; this slice adds none. "Pending" reaches the report through `settle()` at the end of the tick
and marks logistics; "report only" does neither. A mutator does nothing on an equal value, except `markField`.

| Call on `m_terrainState` | Effect |
|---|---|
| `setTreeObject(x, y, object)` | stores; pending Object only when `allBlocked` or `diagonalBlocked` differs, else no mark |
| `setObject(x, y, object)` | report-only Object; needs a `settleNow` afterwards |
| `setLock(x, y, lock)` | report-only Lock |
| `setOverlay(x, y, overlay)` | pending Overlay |
| `setCropField(tile, crop)` | cache input, no mark |
| `markField(x, y)` | pending Field, always |
| `settleNow(rect)` | updates the cache over the `TileRect` at once; pending and report untouched |

## Write sites

Line numbers are those of main before core. Core shifts them and renames the calls: `m_terrain.set...` reads
`m_terrainState.legacyTerrain().set...`, `m_passability.update/setCropField` reads
`m_terrainState.legacyPassability()...`, `m_tickDirty` reads `m_terrainState.legacyPending()`, and reads use
`terrain()`. Find each site by its function and arguments. Paths are under `src/sim/src/`.

| Site | Today | Replacement |
|---|---|---|
| `tree_growth.cpp:151-164` `setTreeObject` body | equal check, object write, Object mark when a block flag differs | two-line wrapper over `m_terrainState.setTreeObject` |
| `tree_growth.cpp:170`, `:188`, `:209`, `:230` | pass `dirty` or `m_tickDirty` | drop the argument |
| `tree_growth.cpp:166`, `:215` | `growTrees(TerrainDirty&)`, `updateFallingTrees(TerrainDirty&)` | drop the parameter and the lambda capture of `dirty` |
| `field_growth.cpp:39`, `:61` | `growFields(TerrainDirty&)`, passes `dirty` | drop both |
| `field_growth.cpp:65-66` | `dirty.include(..., Field)` | `markField(x, y)`, keeping the `width` local |
| `world.cpp:991`, `:992`, `:994` | `updateFallingTrees(dirty)`, `growTrees(dirty)`, `growFields(dirty)` | no arguments; the `dirty` local at `:990` stays (the command dispatch still uses it) |
| `world_fields.cpp:103-105` | writes the stage object, probes `fieldAllowed`, writes it back | `const bool allowed = fieldAllowed(entry, object);` |
| `world_fields.cpp:109` | `setTreeObject(entry.tile, object, m_tickDirty)` | `setTreeObject(entry.tile, object)` |
| `world_fields.cpp:127` | `m_passability.setCropField(entry.tile, true)` | `setCropField(entry.tile, true)` |
| `world_fields.cpp:130-131` | `m_tickDirty.include(..., Field)` | `markField(x, y)` |
| `build_field.cpp:68` `refreshFieldWork` | `m_passability.update(..., roadRect(tile))` | `settleNow(roadRect(tile))`; `markLogisticsDirty()` stays |
| `build_field.cpp:72-79` `setTileOverlay` | equal check, overlay write, Overlay mark | body is `m_terrainState.setOverlay(tile.x, tile.y, overlay);` |
| `build_field.cpp:85`, `:118`, `:142`, `:172`, `:214`, `:263`, `:282` | `setTileLock` | `setLock` |
| `build_field.cpp:96`, `:112`, `:167`, `:246`, `:305` | `setTileObject` | `setObject` |
| `build_field.cpp:253` | `m_passability.setCropField(index, false)` | `setCropField(index, false)` |
| `build_field.cpp:254` | `m_tickDirty.include(..., Field)` | `markField(tile.x, tile.y)` |
| `world_houses.cpp:60`, `:426`, `:542` | `setTileLock` | `setLock` |
| `world_houses.cpp:62`, `:118`, `:428`, `:566` | `m_passability.update(..., rect)` | `settleNow(sameRect)` |
| `world_houses.cpp:117`, `:551` | `setTileObject` | `setObject` |
| `plan.cpp:315` | `setTileLock` | `setLock` |
| `plan.cpp:320` | `m_passability.update(..., rect)` | `settleNow(sameRect)` |

Every `setObject` above is already followed by a cache refresh (`build_field.cpp:112` by the one at `:119`,
`:305` by the one at `:264`). Add none.

The probe being replaced (`world_fields.cpp:101-108`):

```cpp
const std::uint8_t before = m_terrain.objectAt(tile.x, tile.y);
const std::uint8_t object = stages[*stage].keepObject ? before : stages[*stage].object;
m_terrain.setTileObject(tile.x, tile.y, object);
const bool allowed = fieldAllowed(entry);
m_terrain.setTileObject(tile.x, tile.y, before);
```

In `fieldAllowed` (`world_fields.cpp:37-56`) only the object read at `:50` changes: the local becomes
`const std::uint8_t seen = object.value_or(terrain().objectAt(x, y));` and the two later uses read `seen`.
`insertMissionField` (`:80`) and the load check (`world_save.cpp:350`) pass no object, so they check the live one.
`before` stays: a `keepObject` stage takes its object from it.

## Steps

1. Trees: `setTreeObject` wrapper, drop the `TerrainDirty&` parameters and arguments (`world.hpp:934-943`).
2. Fields: `fieldAllowed` argument, `setField`, `growFields`.
3. Build work: `refreshFieldWork`, `setTileOverlay`, then the lock, object, crop and Field sites.
4. Houses and plan fencing.
5. Keep the order of writes, cache calls and `markLogisticsDirty` inside each step. `settleNow` must not be replaced by
   `settle`: unrelated pending from earlier in the tick stays pending.
6. Comments in every function touched follow the CLAUDE.md comment rules (no document references, no bare "as in KaM
   Remake").
7. Run the tests, then search the six writer files: no `legacy` call remains except what
   `digStone`, `digOre`, flattening, house-site dig and the commands use (none of those files are in this slice).

## Tests

Write first, before any writer moves: a small case in `tests/sim/` that tree growth and tree felling report the tree's
tile with the `Object` bit in `lastTerrainDirty()`. A missing mark there changes no hash, so no golden catches it.

The case "Replacing a ripe field marks logistics even when the field is unchanged" in
`tests/sim/world_save_test.cpp` already calls `finishSetup()` after its checks and compares the save. Do not add an
earlier call: it would stop the case testing the saved flag while the mark is pending.

Stay green and unedited: every case the first command below matches; `world_test.cpp:34-139`;
`road_task_test.cpp:144`; `state_archive_test.cpp:114-165`; `terrain_appearance_test.cpp:486`.

Golden files, never regenerated: `tests/content/mission_golden_hashes.hpp` ("a real mission runs alike twice and across
a mid-run save and load", `[kam][slow]`), `tests/content/terrain_edit_golden_hashes.hpp` ("local terrain edits preserve
the world trace across a save", `[game][scenario][determinism]`), `KR_TEST_SAVES_DIR/terrain_setup_v94.bin` ("Both
terrain setup windows preserve the tick-zero world bytes", `[sim][save][terrain]`).

Run both; the first must report 0 skipped:

```powershell
tools/check.ps1 -Full -Filter 'real mission runs alike|campaign mission with AI|local terrain edits|local terrain work|terrain setup windows|Replacing a ripe field|rejected field probe|world save layout'
tools/check.ps1
```

## Done when

- Every row of the write-site table is converted and no `TerrainDirty` parameter is left in the tree or field growth
  functions.
- Both commands pass, the first with 0 skipped, with no golden file or save version changed.
