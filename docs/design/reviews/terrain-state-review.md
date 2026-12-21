# Review: TerrainState (phase 9, W1)

Target: `docs/design/terrain-state.md` (2026-12-21), against `world.cpp` (tick, `applyTerrainDirty`), `world_save.cpp`,
`world_houses.cpp`, `build_field.cpp`, `build_hit.cpp`, `plan.cpp`, `tree_growth.cpp`, `stone_dig.cpp`,
`world_commands.cpp`, `terrain_dirty.hpp`, `walk_connect.hpp` and `game_session.cpp` at `main` (`80518804`; `src/sim`
unchanged since the recon pin).

Verdict: **adopt with fixes.** Variant A is the right size. Ownership enforces the dirty rule, the bounding rect is
today's contract with the renderer and the seen view, and B stays reachable behind the same mutators. The facts about
storage, writers, propagation and save order check out. But the note's own constraint, an unchanged state hash, is
broken by two of its rules as written (F1, F2), and the hash test it asks for is too weak to catch that (F3). Settle these
in the note before the ADR.

## Findings (most severe first)

**[blocker] F1. terrain-state.md:91-96,124-126: "every write marks `pending`" plus a `Lock` bit changes when logistics
runs, and that is hashed state.** `applyTerrainDirty` marks logistics for any non-empty pending rect, whatever the
passability result (`world.cpp:1078-1087`). `m_logisticsDirty` decides whether the logistics pass runs in a tick
(`world.hpp:1047`, `world.cpp:1041-1044`) and is saved and hashed (`world_save.cpp:164-167`). Today lock writes never
enter `m_tickDirty`. Scenario: in `lockSiteFootprint` (`world_houses.cpp:425-428`), called at the first Stone hit
(`build_hit.cpp:168`), neither the function nor `build_hit.cpp` marks logistics. Under A, `setLock` marks `pending`, the
new `Lock` bit makes the rect non-empty (`TerrainDirty::empty()` tests only the mask, `terrain_dirty.hpp:53`), and step 13
marks logistics. The pass then runs a tick early, deliveries are assigned differently and the hash diverges from `main`.
The note's "settle() returns whether anything changed" can also be read as `PassabilityCache::update`'s return
(`walk_connect.hpp:73`), which would drop marks that happen today. Fix, in variant A and the recommendation:
(1) "A write marks `pending` exactly when today's code includes it into `m_tickDirty` (height, kind, overlay, field,
deposit; an object only when its all-blocked or diagonal-blocked flag changes); lock, tile-base and mine-site writes,
and the immediate path, mark `report` only." (2) "The `Lock` bit goes to `report` only." (3) "`settle()` marks logistics
when `pending` was non-empty, not on `update()`'s return." (4) "Immediate-path writers keep their own
`markLogisticsDirty` calls." State that a change of this rule is a hash change and needs the owner.

**[major] F2. terrain-state.md:59 ("dirty, passability, journals are never state"): the pending rect is part of a saved
bit.** The saved logistics flag is `m_logisticsDirty || !m_tickDirty.empty()` (`world_save.cpp:164`). A load takes it
from the file because "a loaded world has none to take in". Scenario: a setup write, then a save before the first tick.
If the implementation maps that expression to `report`, or to `pending` after `finishSetup()` cleared it under A while
today it did not, a save made in some window can flip the bit. Fix: change the row to "dirty and passability are derived,
but whether `pending` is empty enters the saved logistics flag". In variant A write "`visitFields` saves
`m_logisticsDirty || !terrain.pending().empty()`", and check that it equals today's value. With F1's rule, `settle()` sets
`m_logisticsDirty` whenever it clears a non-empty `pending`, so it does. Add a test: writes, then save without
`finishSetup`; writes, `finishSetup`, then save; both files byte-equal to `main`'s.

**[major] F3. terrain-state.md:138-139: one hash of "a fixed scenario" does not prove the refactor neutral.** F1-type
drift shows only when the writers that today skip the rect actually run. Those are tree objects without a passability
change (`tree_growth.cpp:155-163`), field stage objects (`build_field.cpp:96,112`), Stone-phase locks
(`build_hit.cpp:168`), completion and rubble (`world_houses.cpp:117,542-566`), plan fencing (`plan.cpp:315-321`), stone and
ore digging and flattening (`stone_dig.cpp:66-94`), and terrain edit commands (`world_commands.cpp:288-308`). Fix: make
the critical test "per-100-tick state hashes of a real mission of at least 20 000 ticks with farms, a quarry, a mine,
building and a destroyed house, recorded as golden values on `main` before W1, equal after W1, including a save and load
at a mid tick (`saves.md:68-79`)". Pin an in-game terrain-edit scenario the same way.

**[major] F4. terrain-state.md:95-96: `settleNow(rect)` must not clear `pending`.** House and field writers settle their
own rect in the middle of a tick, for example `plan.cpp:320` and `world_houses.cpp:428,566`. That happens after the
trees and fields of the same tick have already grown `pending` (`world.cpp:991-994`). If `settleNow` clears `pending`,
those earlier tiles are never recomputed. The live cache then differs from the full rebuild a load does
(`walk_connect.hpp:53-55`), and a saved-and-loaded peer diverges. Fix: "`settleNow(rect)` updates `rect` only and leaves
`pending` as it is; step 13 settles `pending` in full."

**[minor] F5. The single bounding rect for scattered editor edits: suffices, with two measurements.** For the renderer,
the worst case is one full-map update per commit, which load and regenerate already pay. The bigger cost does not depend
on the rect: every non-empty settle relabels the whole map (`walk_connect.hpp:72-73`), so a brush stroke settled every
frame pays a full relabel every frame. Fix: (a) the editor settles and commits once per frame, not per brush sample;
(b) before phase 10, measure on the largest map the note assumes (1024 edge) and on a 256 map: `PassabilityCache::update`
with a 3x3 rect, and `TerrainRenderer::update` with a full-map rect. If either is above about 4 ms, the editor keeps a
stroke local and settles on mouse-up, and B is not the remedy: the relabel cost stays the same with a change list. Say
this in the note's "Unverified" paragraph.

**[minor] F6 (uncertain). terrain-state.md:146: fog journals and editor writes.** The note expects editor writes between
ticks to leave the journals "untouched". Today the journals are filled by `Terrain`'s setters and cleared only at tick
start (`world.cpp:977-978`). An editor `World` never ticks, so its journals would grow with every stroke. I did not
verify whether every setter journals. Fix: name the rule. Either the editor's `commit()` clears the journals, or the
mutators journal only inside `tick()`. The test then checks the bounded size after 10 000 editor writes.

**[minor] F7. The cross-note hook.** After a test match the editor screen must call `markAllDirty()` and the renderer
must take the full report, because the run's `TerrainRenderer` then holds the match's terrain (screen-contract review
F2). Add "a screen resume reports the whole map" to the report-window test.

## What to pin with a test (beyond the note's list, which stands with F3's wording)

- **Observable (Remake, `KM_Terrain.pas:760`):** a vertex change alters the passability of the four tiles around it. A
  height change at vertex (x, y) recomputes tiles x-1..x, y-1..y. This is today's rect grown by one tile to the top-left
  (`world.cpp:1083-1085`). The incremental-equals-rebuild test also covers a vertex on the map's edge.
- F1: a Stone-phase hit with no other change leaves `m_logisticsDirty` as on `main`. A tree stage change that does not
  change passability leaves the rect empty.
- F2: the saved logistics flag in both save windows. F4: mid-tick `settleNow` followed by step 13 gives a cache equal to
  `rebuild`.
