# terrain-writers-b

**Goal.** `World`'s remaining terrain writes (house-site dig, stone and ore dig, flattening, terrain commands) go
through `TerrainState`, and the migration seam and legacy dirty plumbing are gone, so gameplay code cannot write
`World`'s terrain storage directly.

**Depends on.** terrain-writers-a. The terrain guard tests (`tests/content/terrain_invariants.hpp`, scenario
`local/terrain_work`) are on main. Design: [terrain-state](../../design/terrain-state.md),
[ADR-0052](../../decisions/0052-terrain-state.md).

**Out of scope.** Writes to a bare `Terrain` before a `World` exists (content setup, the generator, scratch terrains,
test fixtures) stay as they are. No file in `src/content`, `src/game` or `app`, and not `terrain_generator`.

**Files to change.**

- `src/sim/src/`: `build_dig.cpp`, `stone_dig.cpp`, `ore_dig.cpp`, `terrain_flatten.cpp`, `house_work.cpp`,
  `world_commands.cpp`, `goal.cpp`, `world.cpp`, `terrain_state.cpp`
- `src/sim/include/kr/sim/`: `stone_dig.hpp`, `ore_dig.hpp`, `terrain_flatten.hpp`, `world.hpp`, `terrain_state.hpp`
- `tests/sim/`: `terrain_flatten_test.cpp`, `stone_dig_test.cpp`, `ore_dig_test.cpp`

**Public signatures to add** (each replaces the `Terrain&` form; headers forward-declare `class TerrainState;`):

```cpp
void flattenTile(TerrainState& state, TilePos tile, bool ignoreElevate = false);
bool digStone(TerrainState& state, TilePos stone);
bool digOre(TerrainState& state, TilePos tile, data::DepositResource ore);
```

Private `World` declarations become:

```cpp
void apply(const SetVertexHeight& command) noexcept;
void apply(const AdjustVertexHeight& command) noexcept;
void apply(const SetVertexKind& command) noexcept;
void apply(const HandLeft& command);
void apply(const HandAbsent& command);
void writeHeight(std::int32_t x, std::int32_t y, std::uint8_t height) noexcept;
```

**Size.** About 1250 lines to read, 180 to write.

## Mutators used

All are declared by core. "Pending" reaches the report through `settle()`; "report only" does not. All do nothing on an
equal value except `markField`, so the `if (changed)` guards around the old mark calls can go.

| Call | Effect |
|---|---|
| `setHeight(x, y, h)`, `setKind(x, y, kind)` | pending Height, Kind (vertex) |
| `setDeposit(x, y, byte)` | pending Deposit |
| `setLock(x, y, lock)`, `setObject(x, y, object)` | report only |
| `setCropField(tile, crop)` | cache input, no mark |
| `markField(x, y)` | pending Field, always |
| `settleNow(rect)` | updates the cache over the `TileRect` at once; pending and report untouched |
| `terrain()`, `rules()` | const reads |

## Write sites

Line numbers are those of main before core. Core and writers-a shift them and rename the calls
(`m_terrain.set...` reads `m_terrainState.legacyTerrain().set...`, `m_tickDirty` reads
`m_terrainState.legacyPending()`), so find each site by function and arguments. Paths are under `src/sim/`.

| Site | Today | Replacement |
|---|---|---|
| `src/build_dig.cpp:86` | `setTileLock(Digged)` | `setLock` |
| `src/build_dig.cpp:87` | `setTileObject(kNoObject)` | `setObject` |
| `src/build_dig.cpp:93` | `m_passability.setCropField(index, false)` | `setCropField(index, false)` |
| `src/build_dig.cpp:94` | `m_tickDirty.include(..., Field)` | `markField(tile.x, tile.y)` |
| `src/build_dig.cpp:102` | `m_passability.update(..., changed)` | `settleNow(changed)`; `markLogisticsDirty()` stays |
| `src/stone_dig.cpp:74`, `:77` | `setDeposit` | `state.setDeposit` |
| `src/stone_dig.cpp:84-87` | guarded `setVertexKind` + Kind mark | `state.setKind(x, y, kind)` |
| `src/stone_dig.cpp:91` | Deposit mark | delete (every accepted dig changes the deposit byte) |
| `src/stone_dig.cpp:92` | `flattenTile(terrain, rules, stone, dirty, true)` | `flattenTile(state, stone, true)` |
| `src/ore_dig.cpp:65`, `:68`, `:71` | `setDeposit` | `state.setDeposit` |
| `src/ore_dig.cpp:75-78` | guarded `setVertexKind` + Kind mark | `state.setKind(x, y, TerrainKind::Dirt)` |
| `src/ore_dig.cpp:82` | Deposit mark | delete |
| `src/terrain_flatten.cpp:95-96` | `setVertexHeight` + Height mark | `state.setHeight(x, y, scaleMapHeight(...))`; the `flattened != height` guard stays |
| `src/terrain_flatten.cpp:123` `World::flattenSiteTile` | `flattenTile(m_terrain, m_passabilityRules, tile, m_tickDirty)` | `flattenTile(m_terrainState, tile)` |
| `src/house_work.cpp:438` | `digStone(m_terrain, m_passabilityRules, task.target, m_tickDirty)` | `digStone(m_terrainState, task.target)` |
| `src/house_work.cpp:896` | `digOre(m_terrain, task->target, ..., m_tickDirty)` | `digOre(m_terrainState, task->target, economy.oreArea->ore)` |
| `src/world_commands.cpp:292-297` `SetVertexKind` | equal check, `setVertexKind`, Kind mark | keep the validation, then `m_terrainState.setKind(command.x, command.y, command.kind)` |
| `src/world_commands.cpp:304-307` `writeHeight` | equal check, `setVertexHeight`, Height mark | body is `m_terrainState.setHeight(x, y, height);` |

No explicit height mark is needed in flattening: a stored byte reads back as a remake height of at most 150, and every
such height survives scaling and reading back, so a `flattened != height` write always changes the stored byte.

## Signature and seam edits

| Site | Edit |
|---|---|
| `src/terrain_flatten.cpp:62-63`, `:109`, `:117-120` | `flatten(TerrainState& state, TilePos tile, std::int32_t depth, bool ignoreElevate)`, starting with `const Terrain& terrain = state.terrain(); const PassabilityRules& rules = state.rules();`; the rest of the body and the recursion order are unchanged |
| `src/stone_dig.cpp:66`, `src/ore_dig.cpp:54` | new signature; `const Terrain& terrain = state.terrain();` for the reads (it reflects each write, as the current order needs) |
| `src/world_commands.cpp:269`, `:277`, `:288`, `:301-302` | drop `TerrainDirty&` and the `dirty` arguments at `:274`, `:285` |
| `src/goal.cpp:181`, `:189` | drop the unused `TerrainDirty&` |
| `include/kr/sim/world.hpp:763-769`, `:902` | the declarations above |
| `src/world.cpp:990` | delete the local `TerrainDirty& dirty` |
| `src/world.cpp:1009-1025` | dispatch lambda captures `[this, hand = issued.hand]` and calls `apply(c)` |
| `include/kr/sim/terrain_state.hpp`, `src/terrain_state.cpp` | remove `legacyTerrain`, `legacyPassability`, `legacyPending`; keep `friend class World` and both `archiveTerrain` (save and load) |

## Steps

1. `flattenTile`, then `digStone` and `digOre` with their headers, `flattenSiteTile` and `house_work.cpp`.
2. House-site dig in `build_dig.cpp`. Keep the order: flatten calls, lock, object, field removal, entrance road,
   `settleNow`, logistics mark, push-off. Pending from the flatten stays pending through `settleNow`.
3. Terrain commands, hand-less handlers and the dispatch. Keep the bounds and kind validation and the int64 clamp.
4. Remove the seam. It then fails to compile wherever a `legacy` call is left; a search for
   `legacy(Terrain|Passability|Pending)` in `src` and `tests` must find nothing.
5. Verify the end state: `World::tick` ends with `assert(m_terrainState.pending().empty() && ...)` (core switched it
   at `world.cpp:1066`), and no `m_tickDirty` or `m_lastTerrainDirty` is left.
6. Update the comments of the changed headers and functions: they must not mention a `dirty` argument, project
   documents or bare "as KaM Remake"; keep each game reason in words.
7. Adapt the tests, run them.

## Tests

Adapt, keeping every expected value, mask and rect:

- `tests/sim/terrain_flatten_test.cpp`: calls at `:55`, `:76`, `:91`, `:107`
- `tests/sim/stone_dig_test.cpp`: the cases at `:59-130`
- `tests/sim/ore_dig_test.cpp`: the cases at `:34-79`

Pattern: finish the fixture on the bare `Terrain`, then build the state from it, include
`<kr/sim/terrain_state.hpp>`, read `state.terrain()` and replace `dirty` with `state.pending()`.

```cpp
Terrain fixture = slopedTile();
setStone(fixture, 3, 3, 5);
kr::sim::TerrainState state(std::move(fixture), rules());
const Terrain& terrain = state.terrain();
REQUIRE(kr::sim::digStone(state, {3, 3}));
CHECK(state.pending().rect == kr::sim::VertexRect{3, 3, 5, 5});
```

`ore_dig_test.cpp` has no `rules()` helper; give it one like the one in `stone_dig_test.cpp:31-37`, with the includes
it needs.

Stay green and unedited: every case the first command below matches; `world_test.cpp:34-139`;
`road_task_test.cpp:144`; `state_archive_test.cpp:114-165`; `terrain_state_test.cpp`; `terrain_appearance_test.cpp:486`.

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

- Every row of both tables is done and the three `legacy` accessors no longer exist.
- `World::tick` asserts `pending().empty()` and no old dirty bookkeeping remains.
- Both commands pass, the first with 0 skipped, with no golden file or save version changed.
