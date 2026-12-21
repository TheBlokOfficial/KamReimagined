# ADR-0052: TerrainState

- **Status:** Accepted (2026-12-21)
- **Date:** 2026-12-21
- **Decided by:** user (owner, 2026-12-21)

## Context
- Terrain storage is already one class (`sim::Terrain`), but the rules around it are not: about 35 direct writes in
  `World`, passability and dirty bookkeeping done by convention, caught only by a debug assert. The editor (phase 10) and
  the generator (phase 11) both mutate terrain.
- The owner's constraint: the save format and the state hash do not change, and the simulation stays deterministic.
- Design, variants, the review's fixes and the tests: [terrain-state.md](../design/terrain-state.md); scope:
  [core-split.md](../design/core-split.md).

## Decision
- **`World` holds a `TerrainState`** that owns `Terrain`, the passability rules (by value) and cache, a `pending` rect
  (not yet in passability) and a `report` rect (not yet seen by consumers). It is the only holder of a non-const
  `Terrain`; every write goes through its mutators, each a no-op for an equal value.
- **One bounding rect with a mask** stays the dirty granularity. A write marks `pending` exactly when today's code puts
  it into the tick's dirty rect; lock, tile-base and mine-site writes and the immediate path mark `report` only. This is
  what keeps the logistics pass, the saved flag and the hash as on `main`; changing it needs the owner.
- **`settle()`** updates passability over `pending` and marks logistics whenever `pending` was non-empty; `settleNow(rect)`
  updates its rect only and leaves `pending`. A load or a screen resume reports the whole map.
- **Phase 9 scope:** trees, fields and the `JamMeter` stay in `World` and write through the mutators; save order and
  `Terrain::visit` are unchanged. No undo; the mutators stay the single write path, so a change list can be added behind
  them. Non-const access is for setup and editor code only.
- **The editor writes terrain directly** between ticks, with no commands; the in-game edit commands stay for
  `--terrain-editor` until it is removed.

## Alternatives considered
- **A change list** (records in write order): helps undo and scattered edits, but every consumer iterates a list and a
  merge rule needs a test; the whole-map relabel cost does not shrink. Taken later behind the same mutators if needed.
- **A chunk grid:** bounded memory, but the renderer and the seen view change from rect to chunk runs; the most code.
- **Leaving the convention** with a stronger assert: does not stop an unmarked write at compile time.

## Consequences
- A forgotten dirty mark no longer compiles; the tick-end assert becomes `pending.empty()`.
- Risk is in the hash: golden per-100-tick hashes of a long real mission, recorded before the change, and byte-equal
  saves in both pre-first-tick windows are the critical tests.
- Before phase 10, settle and renderer-update costs are measured on 256 and 1024 maps ([terrain-state.md](../design/terrain-state.md)).
- Slices are cut in [status.md](../status.md).
