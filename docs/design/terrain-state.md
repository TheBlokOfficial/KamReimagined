# TerrainState (phase 9, seam W1)

Design note, 2026-12-21. Reviewed (review `docs/design/reviews/terrain-state-review.md` in git at `2672b98a`, "adopt with fixes", all fixes applied below);
decided in [ADR-0052](../decisions/0052-terrain-state.md). Seam W1 of [core-split.md](core-split.md): terrain gets one owner, an
explicit API and one dirty-rect rule before the editor (phase 10) and generator (phase 11) mutate it. Facts:
core-files recon (`docs/recon/phase9-recon/core-files.md` at commit `3e5e0036`), terrain recon (`docs/recon/phase9-recon/terrain-and-closure.md` at commit `3e5e0036`),
[sim.md](../architecture/sim.md), [saves.md](../architecture/saves.md), [editor-generator.md](editor-generator.md).
**Fixed by the owner's lead:** the save format and the state hash do not change; the simulation stays deterministic.

## Current state

**Storage is already one class.** `sim::Terrain` (`src/sim/include/kr/sim/terrain.hpp:155-306`) owns every per-tile
and per-vertex array (heights, kinds, objects, overlays, locks, tile bases, mine sites, deposits), range-checked setters
(`:225-240`), a `TerrainView` of spans (`:123-150`) and two change journals for the fog memory (`:256-278`). It saves and
hashes through `visit` (`:284`, called at `world_save.cpp:297`). What is missing is not storage but an owner of the rules
around it.

**Terrain-related state is spread over `World`** (`world.hpp:1485-1562`): `m_terrain`, `m_passabilityRules` (`:1489`),
`m_passability` (derived, `:1581`), `m_trees`, `m_fallingTrees`, `m_fields`, `m_fieldWrites` (`:1553-1558`), the tick
rect `m_tickDirty` and the reported rect `m_lastTerrainDirty` (`:1561-1562`), the `JamMeter` per tile (`:1551`, saved
right after the terrain, `world_save.cpp:301`) and the fog (`:1552`). Save order is terrain, jam, trees, falling trees,
fields (`world_save.cpp:297-350`).

**Writers.** About 35 direct `m_terrain.set*` calls in `World` members (`build_dig.cpp:86-87`, `build_field.cpp:76-305`,
`plan.cpp:315`, `tree_growth.cpp:158`, `world_fields.cpp:103-105`, `world_houses.cpp:60,117,426,542-551`,
`world_commands.cpp:296,306`). Free functions take `Terrain&` and a `TerrainDirty&` explicitly: `digStone`
(`stone_dig.cpp:66-94`), `digOre` (`house_work.cpp:896`), `flattenTile` (`terrain_flatten.cpp:123`). Outside a tick,
setup code writes a bare `Terrain` before the `World` exists (`original_map.cpp:178-315`, `mission_terrain.cpp:539-794`,
`mission_units.cpp:104-114`) and `generateTerrain` does the same (`terrain_generator.cpp:225`). The in-game editor sends
hand-less commands `SetVertexHeight`, `AdjustVertexHeight`, `SetVertexKind` (`command.hpp:24-37`), applied at step 11
(`world_commands.cpp:288-308`).

**The dirty rule is a convention.** `TerrainDirty` is one bounding vertex rect plus a mask of six bits
(`terrain_dirty.hpp:8-66`). Each writer calls `m_tickDirty.include` itself, or skips it and updates passability for its
own rect at once (`build_dig.cpp:102`, `build_field.cpp:68`, `plan.cpp:320`, `world_houses.cpp:62,118,428,566`). Only a
debug assert at the end of `tick()` catches a miss (`world.cpp:1066`, the step 13 rule in `sim.md:52-54`). The `Object`
bit is decided per writer (`tree_growth.cpp:160-163`); other object writers (`build_field.cpp:96,112`) set none.

**Propagation today.** `tick()` clears the fog journals first (`world.cpp:977-978`), runs `finishSetup()` (setup writes
reach passability), copies the rect to `m_lastTerrainDirty` before step 13 (`:1033`), updates passability over the rect
grown by one tile and marks logistics due (`:1078-1088`), clears `m_tickDirty` (`:1037`), and hands the journals to the fog
as the last write of the tick (`:1052`, `world_fields.cpp:172-224`). A load reports the whole map dirty
(`world_save.cpp:557-560`). Consumers: `TerrainRenderer::update(view, dirty)` uploads heights and refreshes looks by mask
(`terrain_renderer.cpp:461-489`), called by `GameSession` per tick (`game_session.cpp:204-214`) plus an extra synthetic
rect when the seen view changes (`:394-406`); `SeenTerrainView::syncDirty` (`seen_view.cpp:123`); the input is told about
height changes (`match_screen.cpp:711`). The minimap ignores the rect and rebuilds every 10 ticks
(`match_screen.cpp:977-989`). Pathfinding reads only `PassabilityCache` (`walk_connect.hpp:56-98`); its `update` recomputes
a rect and relabels the whole map when anything changed (`:70-75`).

## Requirements

| Consumer | Needs |
|---|---|
| Sim | Single writer path; passability current before any reader of the tick; no write after step 13 unsettled; no hashed or address-dependent order |
| Renderer, seen view | Rect plus what changed (height, kind, object, overlay, field, deposit), once per tick, also for edits between ticks |
| Pathfinding | Tiles around a changed vertex recomputed (a vertex touches 4 tiles); cheap when nothing changed |
| Fog | Per-write "before" journals with the existing live tick lifecycle |
| Editor | Paint without a hand and without a running match; a rect to refresh at once; later undo and a whole-map replace (load or regenerate) |
| AI (phase 12) | Capability map recomputed for the changed rect at a tick boundary |
| Save and hash | Terrain bytes in the same position and order; dirty and passability are derived and journals are never state, but whether `pending` is empty enters the saved logistics flag (below) |

## Mature practice

**OpenRA** keeps terrain in `CellLayer<T>`; each indexer write raises `CellEntryChanged(CPos)`, with no values, and bulk
`Clear`/`CopyValuesFrom` throw while a listener is attached (OpenRA `CellLayer.cs`, bleed branch,
[source](https://raw.githubusercontent.com/OpenRA/OpenRA/bleed/OpenRA.Game/Map/CellLayer.cs)). Per-cell events, no rect;
listeners are in the same process as the sim.
**0 A.D.** `CCmpTerrain` does not own the terrain (a non-owning `CTerrain*`) and holds no state; `MakeDirty(i0,j0,i1,j1)`
broadcasts `MT_TerrainChanged` with a rect, and a reload dirties the full map
([CCmpTerrain.cpp 0.27](https://sources.debian.org/src/0ad/0.27.0-2/source/simulation2/components/CCmpTerrain.cpp)); the
territory manager subscribes to it with obstruction changes
([CCmpTerritoryManager.cpp](https://sources.debian.org/src/0ad/0.0.21-2/source/simulation2/components/CCmpTerritoryManager.cpp)).
**Spring/Recoil** applies queued crater deltas in `CBasicMapDamage::Update`, then `RecalcArea` runs, for one rect, the
synced heightmap update, the feature handler, the LOS handler and `pathManager->TerrainChange`
([BasicMapDamage.cpp 106](https://sources.debian.org/src/spring/106.0%2Bdfsg-4/rts/Map/BasicMapDamage.cpp)); a bug report
blames over-large rects for big pathfinder updates
([Mantis 3135](https://springrts.com/mantis/view.php?id=3135), title only, not read).
Common lesson: rect (0 A.D., Spring) or cell (OpenRA) granularity, one owner that notifies after the write, and a full-map
dirty for bulk replace. Our current rule already matches that; what differs is that the notification is not enforced.
**Remake (untrusted, observable only).** Observable: a vertex change alters the passability of its surrounding tiles
(`KM_Terrain.pas:760` grows the rect top-left). Internal, not adopted: Remake recomputes passability synchronously at each
write site.

## Variants

All three keep `Terrain` as the storage and its `visit`, so save and hash are unchanged. All three make `World` hold a
`TerrainState` that is the only holder of a non-const `Terrain`; write sites that today touch `m_terrain` call it, so a
forgotten dirty mark no longer compiles.

**A. Owner with one rect (recommended).** Members: `Terrain`, `PassabilityRules`, `PassabilityCache`, a `pending` rect (not
yet settled at the legacy boundary), a `report` rect (not yet published) and the published `reported` rect. Reads:
`terrain()`, `view()`, `rules()`, `passability()`, `pending()`, `report()`, `reported()`. Data setters (`setHeight`,
`setKind`, `setTreeObject`, `setObject`, `setOverlay`, `setLock`, `setTileBase`, `setMineSite`, `setDeposit`,
`setCropField`) skip equal values. `markField(x, y)` is an explicit notification separate from those setters.

**Which write marks what (hash-relevant).** Each call uses the legacy timing of its dirty mark. Deferred calls add their
mark to `pending` exactly where today's code includes it in `m_tickDirty`, and `settle()` folds `pending` into `report`
before clearing it. This covers the legacy height, kind, overlay, field and deposit marks. A height write needs no
explicit mark: the flatten writes only when the KaM Remake height differs, and that always changes the stored byte. The tree object path adds a deferred `Object` mark only when the
all-blocked or diagonal-blocked flag changes (`tree_growth.cpp:151-164`). Other object writers keep their own timing,
including the immediate refresh used by field work. Report-only calls add marks to `report` on committed changes and
use the immediate refresh where needed. Lock, tile-base and mine-site marks are report-only, including the `Lock` bit.

`World::setField` always adds the deferred `Field` mark when called by a successful `World::placeField`
(`world_fields.cpp:86-131`), even when re-placing an identical mature crop. Keep the explicit `markField(tile)`
unconditional where the legacy inclusion runs. This can change the saved and hashed logistics flag before the next
tick even when crop data is equal. `placeField` checks the stage's object without writing it (the rule check takes the
prospective object), so a rejected placement leaves the terrain, journals, cache, report and deferred work as they
were.

`applyTerrainDirty` marks logistics for any non-empty `pending`
(`world.cpp:1078-1087`), `m_logisticsDirty` decides whether the logistics pass runs in a tick and is saved and hashed
(`world_save.cpp:164-167`); a lock write that reached `pending` (the first Stone hit, `world_houses.cpp:425-428`) would run
the pass a tick early and change the hash. Changing this rule is a hash change and needs the owner.

**Settling.** `settle()` updates passability over `pending` grown one tile to the top-left, clears `pending`, and
returns true whenever `pending` was non-empty, on which `World` calls `markLogisticsDirty`, regardless of
`PassabilityCache::update`'s return.
`settleNow(rect)` updates its tile rect, including when `pending` is empty, and preserves `pending` for step 13. House
and field writers use it after trees and fields of the same tick may have grown `pending` (`world.cpp:991-994`).
Immediate writers keep their existing explicit `markLogisticsDirty` calls. For setup and detached authoring, lock,
tile-base and any other cache-relevant report-only edit require an explicit `settleNow` over the affected tiles
(or a full setup rebuild). This refresh adds neither deferred work nor a logistics mark.

`visitFields` saves and hashes `m_logisticsDirty || !terrain.pending().empty()`. Before `finishSetup()` the deferred
mark contributes through `pending`. After `finishSetup()` it contributes through `m_logisticsDirty`, which
`settle()` sets when it clears non-empty `pending`. Both windows preserve today's
`m_logisticsDirty || !m_tickDirty.empty()` (`world_save.cpp:160-167`), and load restores the saved flag.

**Lifecycle.** `clearJournals()` runs at tick start and after the fog drains them. `publishReport()` runs right after
the step 13 `settle()`, publishes `report` and clears it. `finishSetup()` calls `settle()` and retains the report for
the first tick (`world.hpp:260-265`). The assert becomes `pending.empty()` at tick end. `digStone`, `digOre` and
`flattenTile` take `TerrainState&`. The editor writes through the same mutators and finishes a batch with
`World::commitTerrainEdits()`: it settles, returns and clears the bounding report, and clears the terrain journals and
the World field journal. It is a `World` function because the field journal is in `World`. Live simulation keeps its
tick journal lifecycle.

**Outside `World`.** Content setup, the generator and scratch terrains in tests write a bare `Terrain` before a
`World` exists and stay as they are. Only `World`'s own writes go through `TerrainState`.

**Migration.** While writers move, unmigrated ones reach the same storage through private `World`-only accessors:
the mutable `Terrain`, the cache and `pending` itself in place of `m_tickDirty`. There is one buffer, so nothing is
merged. The last writer slice removes the accessors. Signatures:
core map (`docs/recon/phase9-recon/terrain-state-core.md` at commit `3e5e0036`).

`publishAll()` publishes the whole-map report immediately through `lastTerrainDirty()` after load
(`world_save.cpp:557-560`). On editor resume after a test match, the screen rebinds the shared renderer with
`setTerrain` using the editor's terrain and look, and publishes and consumes the whole-map report once without a
simulation tick. See [screen-contract.md](screen-contract.md).
**B. Owner with a change list.** As A, but `report` is a list of `{rect, mask}` records in write order, merged only when
the list exceeds a cap (about 8), drained by the owner at the same points. Gains: a far-apart pair of edits does not
dirty everything between them; the list can carry an old value for editor undo. Costs: every consumer (renderer, seen
view, input, future overlay and AI map) iterates a list; a merge-on-overflow rule is one more thing to test.
**C. Owner with a chunk grid.** As A, but `report` is a bitmap of 16x16-tile chunks with a mask byte each (64x64 chunks at
the 1024 limit), iterated in index order. Gains: bounded memory, no bounding-box blow-up, natural unit for the renderer
and overlay. Costs: the renderer's `update(view, rect)` (`terrain_renderer.hpp:118`) and `SeenTerrainView` change from
rect to chunk-run; the most code of the three.

| | A | B | C |
|---|---|---|---|
| Determinism | state untouched, derived rect only | same | same, iteration by index |
| Modularity (overview.md) | `sim` only, consumers keep one type | consumers loop | renderer API changes |
| Testability | one rect to assert | list order, overflow merge | bitmap and run extraction |
| Performance | worst case a large rect on scattered edits; changed passability can also trigger a whole-map relabel | better on scattered edits | best, more bookkeeping |
| Simplicity | smallest, about 1 slice | +0.5 slice | +1 slice |
| Editor fit | brush strokes are local, whole-map replace is full anyway | good (undo) | good |

**Unverified.** The frequency of scattered edits in a real match is unmeasured. A bounding rect costs at most one
full-map refresh, which load, regenerate and replace already pay. The editor batches brush samples and settles and
commits once per frame. If either passability or renderer cost exceeds about 4 ms, the editor keeps a stroke local and
settles on mouse-up. A report change list leaves the relabel cost as it is.

Measured in a release build (RelWithDebInfo) on an AMD Ryzen 5 9600X with an NVIDIA GeForce RTX 5070, benchmarks run
one at a time. Map: flat grass; for the cache, with a one-tile road along row `n/2` across the whole width.
`PassabilityCache::update` takes a 3x3 rect in the middle: "unchanged" has no edit, "changed" toggles the road on the
centre tile, so the whole map is relabelled. `TerrainRenderer::update` takes the whole map with the mask
`Height | Kind | Overlay`, after one vertex height, one vertex kind and one road overlay changed. Each value is the
median of three runs, each run a median of 20 samples; the range over the runs is in brackets. Times are in ms.

| Measurement | 256 | 1024 |
|---|---|---|
| Cache, unchanged | under 0.001 | under 0.001 |
| Cache, changed | 1.58 (1.53-1.64) | 24.0 (23.6-29.6) |
| Renderer, call | 1.17 (1.16-1.26) | 20.1 (19.9-20.3) |
| Renderer, call and `glFinish` | 1.27 (1.24-1.37) | 20.3 (20.1-20.4) |

- Size 256: the cache and the renderer are both below 4 ms, so neither calls for settling on mouse-up.
- Size 1024: the cache is above 4 ms when passability changes (below it otherwise), and the renderer is above 4 ms on a
  full-map rect. Either one means the editor keeps a stroke local and settles on mouse-up.

## Recommendation

**A**, with two additions that cost nothing in state: a `Lock` bit in `TerrainDirtyMask` (`terrain_dirty.hpp:8-16`, six of
eight bits used) for the passability overlay of the editor (set on `report` only, never on `pending`), and keeping `pending` and `report` separate so the immediate
path no longer has to leave the rect in place for reporting. Runner-up: B, taken later behind the same mutators if the
editor needs undo or scattered edits prove costly; the mutator API of A does not change. Deciding reason: the single
rect equals today's contract with the renderer, so W1 stays one slice, and the real defect (unenforced writes) is fixed
by ownership, not by a new rect type.

**Scope of W1.** In: `Terrain`, rules, passability cache, dirty and journals. Out, staying in `World` with writes through
the mutators: `m_trees`, `m_fallingTrees`, `m_fields`, growth wheels and `m_fieldWrites` (`sim.md:75` calls them a separate
`GrowthState`), the `JamMeter` (movement, saved between terrain and trees) and the fog. `World::visit` keeps calling
`Terrain::visit`, jam and trees in today's order, which is what keeps the layout.

## Tests to write

- **Layout and hash (critical, golden values first):** before W1, record on `main` the per-100-tick state hashes of a real
  mission of at least 20 000 ticks with farms, a quarry, a mine, building and a destroyed house, and of an in-game
  terrain-edit scenario; they are equal after W1, including a save and load at a mid tick, and the schema fingerprint is
  unchanged (`saves.md:68-79`). The writers that today skip the rect (tree objects without a passability change, field
  stage objects, Stone-phase locks, completion and rubble, plan fencing, digging and flattening, edit commands) run in it.
- **Saved logistics flag:** before the first tick, compare saves to `main` byte for byte both after setup writes and
  after those same writes followed by `finishSetup()`. These cannot catch a wrong flag, which starts true. With
  logistics clean after a tick, re-place an identical mature crop and check the deferred `Field` mark and the saved and
  hashed flag, then call `finishSetup()` and check that the save is unchanged.
  A Stone-phase hit with no other change leaves `m_logisticsDirty` as on `main`.
- **Incremental equals rebuild:** after a seeded sequence of writes of every kind and `settle()`, `PassabilityCache` equals
  a fresh `rebuild` over the same terrain and crop tiles, including a vertex on the map's edge; a vertex change recomputes
  tiles x-1..x, y-1..y (Observable, Remake `KM_Terrain.pas:760`). A mid-tick `settleNow` followed by step 13 gives a cache
  equal to `rebuild`. Isolate lock and tile-base edits that affect passability. Their immediate refresh matches a
  rebuild with empty `pending` and leaves logistics clean. Repeat with an unrelated deferred rect and verify that
  the refresh preserves it for the later settle.
- **No unsettled write:** a write after step 13 without `settleNow` fails the tick-end check; a no-op write reports
  nothing when the call has no explicit legacy mark. A tree object change that leaves passability flags equal sets no
  `Object` bit and leaves `pending` empty. A rejected field placement whose stage-object probe differs from the original
  object restores it and leaves both dirty rects and the cache as they were.
- **Report window:** setup writes before the first tick appear once in the first tick's report with and without a
  separate `finishSetup()`. The whole map is visible through `lastTerrainDirty()` immediately after load. Editor
  resume rebinds the shared renderer and consumes one whole-map report without ticking. Two ticks without writes
  report empty.
- **Fog journals:** cleared at tick start and drained at the end. After 10 000 detached editor writes with `commit()`,
  including edits to crop fields, the terrain tile and vertex journals and the World field journal are bounded.
- **Determinism:** same seed and commands give the same hash with settle called at different times between ticks (setup).

## Decisions of the owner (21.12)

1. **The editor writes terrain directly**, through the mutators between ticks, with no commands and no running match.
   The commands `SetVertexHeight`, `AdjustVertexHeight`, `SetVertexKind` stay for the in-game `--terrain-editor`, which
   is removed with its flag when the editor screen paints terrain; multiplayer drops both (`multiplayer.md:165`).
2. **Trees, fields and `JamMeter` stay in `World` in phase 9** and write through the `TerrainState` mutators; a
   `GrowthState` is a later slice.
3. **No undo in phase 9.** The API must not block it: mutators stay the only write path, so variant B can be added behind
   them.
4. **Non-const `TerrainState` access only for setup and editor code**, as today's setup mutators; it moves behind
   `WorldBuilder` (W2) later; everything else sees `const Terrain&`.
5. **`PassabilityRules` move into `TerrainState` by value** (no pointer into a `World` that is moved on load,
   `world_save.cpp:562`); `World` keeps a forwarding accessor.
