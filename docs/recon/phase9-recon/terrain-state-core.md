# terrain-state-core

**Goal.** `sim::TerrainState` owns terrain, passability rules and cache, the dirty rects and the terrain journals.
`World` holds one and forwards its reads. No writer changes its timing: old write paths go through a `World`-only seam,
which the writer slices remove. Save bytes and state hashes do not change.

**Depends on.** `terrain-measure` by queue order only (no code dependency). The terrain guard tests
(`tests/content/terrain_invariants.hpp`, scenario `local/terrain_work`) are on main. Design:
[terrain-state.md](../../design/terrain-state.md), [ADR-0052](../../decisions/0052-terrain-state.md).

**Files to change.**
- New: `src/sim/include/kr/sim/terrain_state.hpp`, `src/sim/src/terrain_state.cpp`, `tests/sim/terrain_state_test.cpp`.
- `src/sim/CMakeLists.txt` (add `src/terrain_state.cpp`), `tests/CMakeLists.txt` (one line in the `sim` list, after
  `sim/terrain_test.cpp`).
- `src/sim/include/kr/sim/{world,terrain_dirty}.hpp`.
- `src/sim/src/`, with occurrences of the moved members: animal_steer 5, barracks 8, build_assign 2, build_dig 8,
  build_field 25, build_hit 4, citizen_home 6, combat_fight 1, delivery_target 7, field_growth 1, group_order 16,
  house_work 33, inn 4, logistics 2, plan 24, projectile 3, terrain_flatten 1, tree_growth 30, unit_interaction 27,
  unit_walk 13, world 14, world_check 2, world_commands 8, world_fields 35, world_houses 32, world_save 10.

No `src/game`, `src/content` or `app` change: the `World` accessors they use keep their signatures.

## Public signatures to add

### `terrain_state.hpp` (namespace `kr::sim`; comments follow the project's comment rules)

Includes `passability.hpp`, `terrain.hpp`, `terrain_dirty.hpp`, `walk_connect.hpp`; `<cstdint>`, `<span>`.

```cpp
class World;

// The terrain with what derives from it. Every write goes through a mutator, which records what consumers must
// redo. Two rects: `pending` holds changes the passability cache does not cover yet, `report` holds changes not yet
// published to consumers. Deterministic; only the Terrain is saved state.
// Mutators have the coordinate and value preconditions of the Terrain setter, return whether the stored value
// changed, and do nothing when it is equal (markField is the exception). Vertex mutators mark vertex (x, y), tile
// mutators mark the tile's top-left vertex (x, y).
class TerrainState {
public:
    // The cache is empty until rebuild(); settle(), settleNow() and setCropField() require it.
    TerrainState(Terrain terrain, PassabilityRules rules);

    [[nodiscard]] const Terrain& terrain() const noexcept;
    [[nodiscard]] TerrainView view() const noexcept;
    [[nodiscard]] const PassabilityRules& rules() const noexcept;
    [[nodiscard]] const PassabilityCache& passability() const noexcept;
    [[nodiscard]] const TerrainDirty& pending() const noexcept;
    [[nodiscard]] const TerrainDirty& report() const noexcept;   // settled and report-only changes, unpublished
    [[nodiscard]] const TerrainDirty& reported() const noexcept; // last published

    bool setHeight(std::int32_t x, std::int32_t y, std::uint8_t height) noexcept;  // pending Height
    bool setKind(std::int32_t x, std::int32_t y, TerrainKind kind) noexcept;       // pending Kind
    bool setOverlay(std::int32_t x, std::int32_t y, TileOverlay overlay) noexcept; // pending Overlay
    bool setDeposit(std::int32_t x, std::int32_t y, std::uint8_t deposit) noexcept; // pending Deposit
    // Marks pending Field whether or not anything changed.
    void markField(std::int32_t x, std::int32_t y) noexcept;
    // Cache input only, marks nothing. `tile` is row-major.
    void setCropField(std::uint32_t tile, bool crop) noexcept;
    // Marks pending Object only when allBlocked or diagonalBlocked differs between the two objects.
    bool setTreeObject(std::int32_t x, std::int32_t y, std::uint8_t object) noexcept;
    bool setObject(std::int32_t x, std::int32_t y, std::uint8_t object) noexcept; // report Object; caller settleNow
    bool setLock(std::int32_t x, std::int32_t y, TileLock lock) noexcept;         // report Lock
    bool setTileBase(std::int32_t x, std::int32_t y, std::uint8_t base) noexcept; // report Lock
    bool setMineSite(std::int32_t x, std::int32_t y, std::uint8_t site) noexcept; // report Lock

    // False when pending is empty. Else updates the cache over tiles {x0-1, y0-1, x1, y1} of the pending rect,
    // merges pending into report, clears pending and returns true, whether or not passability changed.
    bool settle();
    void settleNow(TileRect rect);                           // updates the cache over `rect`; touches no dirty rect
    void rebuild(std::span<const std::uint32_t> cropTiles);  // full cache rebuild, HeightScale::Terrain
    void clearJournals() noexcept;                           // terrain tile and vertex journals
    void publishReport() noexcept;                           // reported = report, report = {}; pending empty
    void publishAll() noexcept; // reported = whole vertex rect, Height|Kind|Overlay; report untouched
    TerrainDirty commit() noexcept; // publishReport, clearJournals, returns reported; pending empty

private:
    friend class World;
    Terrain& archiveTerrain() noexcept; // save and load
    const Terrain& archiveTerrain() const noexcept;
    Terrain& legacyTerrain() noexcept;             // for writers not yet on the mutators
    PassabilityCache& legacyPassability() noexcept; // same
    TerrainDirty& legacyPending() noexcept;         // same; it is pending itself

    // members: Terrain, PassabilityRules, PassabilityCache, TerrainDirty pending, report, reported
};
```

### `terrain_dirty.hpp`

```cpp
Lock = 1U << 6U, // a tile's lock, base override or mine site changed      (in TerrainDirtyMask)

// Grows this to cover `other` too and merges its mask; an empty `other` changes nothing.
constexpr void include(const TerrainDirty& other) noexcept;               (member of TerrainDirty)
```

### `world.hpp`

```cpp
// Public. For mission setup and the editor, between ticks.
[[nodiscard]] TerrainState& terrainState() noexcept { return m_terrainState; }
// Ends a batch of edits made without ticking: finishSetup(), drops the change journals and returns the changed
// rect, which lastTerrainDirty() then holds too.
TerrainDirty commitTerrainEdits();   // finishSetup(); m_fieldWrites.clear(); return m_terrainState.commit();

// Private member, declared where m_terrain is now (:1485, before m_jam and m_fog):
TerrainState m_terrainState;
```

Forwarders, same signatures as today: `terrain()` and `terrainView()` (:271-272), `passabilityRules()` (:512),
`passability()` (:652), `lastTerrainDirty()` (:729, returns `reported()`). No reference members, because load
move-assigns a `World`. Remove `m_terrain` (:1485), `m_passabilityRules` (:1489), `m_tickDirty`, `m_lastTerrainDirty`
(:1561-1562), `m_passability` (:1581). `applyTerrainDirty` stays declared (:1578). Fix the comments that name the removed
members (:1551-1552, :1576-1577).

## Write sites this slice moves

### Real moves

| Site (`src/sim/src/`) | Today | Replacement |
|---|---|---|
| `world.cpp:92-98` | members `m_terrain`, `m_passabilityRules` | `m_terrainState(std::move(terrain), std::move(passabilityRules))`, first; `m_jam`, `m_fog` read `m_terrainState.terrain()` (the parameter `terrain` hides `terrain()`) |
| `world.cpp:162` | `m_passability.rebuild(...)` | `m_terrainState.rebuild(cropTiles)` |
| `world.cpp:977-978` | terrain journals cleared | `m_terrainState.clearJournals()`; keep `m_fieldWrites.clear()` |
| `world.cpp:990` | `dirty = m_tickDirty` | `dirty = m_terrainState.legacyPending()` |
| `world.cpp:1033` | `m_lastTerrainDirty = dirty` | delete |
| `world.cpp:1036-1037` | apply, then `m_tickDirty = {}` | `applyTerrainDirty(); m_terrainState.publishReport();` |
| `world.cpp:1066` | `assert(m_tickDirty.empty())` | `assert(m_terrainState.pending().empty())` |
| `world.cpp:1078-1088` | update cache, mark logistics, keep rect | body: `if (m_terrainState.settle()) markLogisticsDirty();` |
| `world_save.cpp:164` | `m_logisticsDirty \|\| !m_tickDirty.empty()` | `m_logisticsDirty \|\| !self.m_terrainState.pending().empty()` |
| `world_save.cpp:297` | `Terrain::visit(ar, self.m_terrain)` | `Terrain::visit(ar, self.m_terrainState.archiveTerrain())` |
| `world_save.cpp:546` | `self.m_passabilityRules` | `self.passabilityRules()` |
| `world_save.cpp:556-560` | full-map `m_lastTerrainDirty` | `loaded.m_terrainState.publishAll()` |
| `world_fields.cpp:221-222` | `clearTileWrites`, `clearVertexWrites` | `m_terrainState.clearJournals()` |

`settle()` clears `pending`, so `finishSetup()` no longer leaves the setup writes there. They are in `report` and reach
the first tick's `lastTerrainDirty()`; the logistics mark is already set. Update the comment at `world.cpp:981-982`.

### Seam: same behaviour, new spelling

| Old | New | Sites |
|---|---|---|
| `m_terrain.set*` | `m_terrainState.legacyTerrain().set*` | `build_dig.cpp:86,87`; `build_field.cpp:76,85,96,112,118,142,167,172,214,246,263,282,305`; `plan.cpp:315`; `tree_growth.cpp:158`; `world_commands.cpp:296,306`; `world_fields.cpp:103,105`; `world_houses.cpp:60,117,426,542,551` |
| `m_passability.update`, `.setCropField` | `m_terrainState.legacyPassability().…` | `build_dig.cpp:93,102`; `build_field.cpp:68,253`; `plan.cpp:320`; `world_fields.cpp:127`; `world_houses.cpp:62,118,428,566` |
| `m_tickDirty` | `m_terrainState.legacyPending()` | `build_dig.cpp:94`; `build_field.cpp:78,254`; `house_work.cpp:438,896`; `terrain_flatten.cpp:123`; `tree_growth.cpp:188,209`; `world_fields.cpp:109,130` |
| `m_terrain` passed as `Terrain&` | `m_terrainState.legacyTerrain()` | `house_work.cpp:438` (`digStone`), `:896` (`digOre`); `terrain_flatten.cpp:123` (`flattenTile`) |

The `TerrainDirty&` parameters stay. `build_field`, `world_fields` and the other writers keep their marks as they are.

## Steps

1. Add `Lock` and the `include` overload to `terrain_dirty.hpp`.
2. Write `TerrainState`. Each mutator compares with the `Terrain` accessor (`heightAt`, `kindAt`, `objectAt`,
   `overlayAt`, `lockAt`, `tileBaseAt`, `mineSiteAt`, `depositAt`; setters are `setVertexHeight`, `setVertexKind`,
   `setTileObject`, `setTileOverlay`, `setTileLock`, `setTileBase`, `setMineSite`, `setDeposit`) and returns early.
3. Change `world.hpp` as above.
4. Apply the two tables above. Writes go first.
5. Then in each listed `.cpp` replace all `m_terrain.` with `terrain().`, `m_passability.` with
   `m_terrainState.passability().` and `m_passabilityRules` with `passabilityRules()`. The cache is spelled through
   `m_terrainState` because many `World` members have a local `passability` that hides `passability()`. Then Grep
   `m_terrain\b` and `m_passability\b`: each remaining bare argument takes `terrain()` or
   `m_terrainState.passability()` (the cache is passed whole in `house_work.cpp`, `unit_interaction.cpp` and
   `unit_walk.cpp`). A non-const use the tables miss fails to compile; give it the matching `legacy*` accessor.
6. Write the tests, build, run the commands.

## Current code at the real moves

`world.cpp:1033-1037` and `:1078-1088`:

```cpp
m_lastTerrainDirty = dirty;
sweepUnits();
// L14: the logistics pass comes after the update.
applyTerrainDirty();
m_tickDirty = {};
...
void World::applyTerrainDirty() {
    if (m_tickDirty.empty()) {
        return;
    }
    // A vertex is a corner of the four tiles around it.
    const auto& rect = m_tickDirty.rect;
    m_passability.update(m_terrain, m_passabilityRules,
                         TileRect{rect.x0 - 1, rect.y0 - 1, rect.x1, rect.y1});
    // L14: a route may open or close.
    markLogisticsDirty();
}
```

`world_save.cpp:556-560`:

```cpp
// Every vertex may differ from what consumers built before the load.
const Terrain& terrain = loaded.m_terrain;
loaded.m_lastTerrainDirty = TerrainDirty{
    .rect = {0, 0, terrain.vertexWidth(), terrain.vertexHeight()},
    .mask = TerrainDirtyMask::Height | TerrainDirtyMask::Kind | TerrainDirtyMask::Overlay};
```

The archive layout is untouched: same fields, order and single logistics bool; no `TerrainState` marker. Rules, cache,
rects and journals are not archived.

## Tests

New `tests/sim/terrain_state_test.cpp`, tags `[sim][terrain]`. Build rules as `tests/sim/road_route_test.cpp:60-69`
does (`KR_TERRAIN_ASSETS_DIR`), with `objects[1].allBlocked` and `objects[2].diagonalBlocked` set.
- Each mutator: the stored value, the rect and mask it marks and in which of `pending` or `report`; an equal value
  returns false and marks nothing; `markField` marks on every call; `setTreeObject` marks nothing when both passability
  flags stay equal.
- `settle`: false on empty; moves pending into report. `settleNow`: leaves both rects. `publishReport`, `publishAll`,
  `commit`: rects as declared above.
- After a seeded sequence of writes of every kind, including an edge vertex, `setCropField`, and `settle()` or
  `settleNow` over changed tiles, the cache equals a fresh `PassabilityCache::rebuild` with the same crop tiles.
  Compare `flagsAt`, `walkConnectAt` and `areaCount` for every passability, and diagonal steps (`canStepDiagonal`).
- A deferred write at tile A, then `settleNow` over tile B: `pending` still holds A; after `settle()` the cache equals
  a fresh rebuild.
- Lock marks stay out of the logistics pass: after `setLock`, `setTileBase` and `setMineSite` only, `report` holds
  `Lock`, `pending` is empty and `settle()` returns false. The same `setLock` on top of a deferred write adds nothing to
  `pending`.
- With a `World`: 10 000 `terrainState()` edits with `commitTerrainEdits()` leave `terrain().tileWrites()` and
  `vertexWrites()` empty and `lastTerrainDirty()` holding the last batch.

Must stay green and unchanged: every case the first command below matches, and `world_test.cpp`, `road_task_test.cpp`,
`state_archive_test.cpp`, `terrain_appearance_test.cpp`. The mission cases (`[determinism][mission][kam][slow]`) and
"local terrain work" (`[game][scenario][determinism][slow]`) run only with `-Full`; the save cases are tagged
`[sim][save]`. Goldens are never regenerated: `tests/content/mission_golden_hashes.hpp`,
`tests/content/terrain_edit_golden_hashes.hpp`, `tests/content/terrain_work_golden_hashes.hpp`,
`tests/data/saves/terrain_setup_v94.bin`.

Run both; the first must report 0 skipped (it needs the Remake data, `KR_KAM_REMAKE_DIR`):

```
tools/check.ps1 -Full -Filter 'real mission runs alike|campaign mission with AI|local terrain edits|local terrain work|terrain setup windows|Replacing a ripe field|rejected field probe|world save layout'
tools/check.ps1
```

## Done when

- Both commands pass, 0 skipped in the first, no golden or existing assertion changed.
- Grep in `src/sim` finds no `m_terrain\b`, `m_tickDirty`, `m_lastTerrainDirty`, `m_passability\b` or
  `m_passabilityRules` outside `TerrainState`'s own members.
- `World` hands out no non-const `Terrain`; `legacy*` is used only by `World` members.

## Size

About 1500 lines read, 820 written.
