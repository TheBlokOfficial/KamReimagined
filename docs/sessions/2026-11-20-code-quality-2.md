# 2026-11-20: session 117, code quality programme steps 1–3

## Done

- **Heat map.** Tool `tools/heat_map/` (lizard 1.26.1 pinned, state-access matrix, git churn and co-change), run with
  `python tools/heat_map/heat_map.py --repo . --out build/heat-map`. Report with the refactor order:
  [heat-map.md](../archive/recon/code-quality-recon/heat-map.md). `world.cpp` scores seven times the runner-up.
- **Game description.** Draft [game.md](../design/game.md), waiting for the owner's approval; victory conditions wait
  for the phase 4 research.
- **Architecture.** [sim-tick-map.md](../archive/recon/code-quality-recon/sim-tick-map.md) (current tick, systems, state
  clusters), then the target [sim.md](../architecture/sim.md) after a review with 12 fixes, and ADR-0002 points 2–3
  amended (tick slots, canonical command order). Proposal [game-map.md](../architecture/game-map.md) places the
  missing parts (new modules `ai`, `content`, `editor`, optional `hud`, each for its own ADR). Both linked from
  overview.md.
- **First cut.** `application.cpp` split into `command_line.cpp` and `startup_assets.cpp` (930 → 536 lines), quick
  suite green, merged at 41ec7f9.

## Decisions (orchestrator)

- `sim.md`: the tick order is a contract; `World` becomes system-owned state structs plus the unit and house
  registries; cross-system writes go through the owner's narrow mutators, no intra-tick queue; one lifecycle function
  per entity kind; triggers read only the current tick's events; no terrain write after the passability step without
  an immediate passability update; saving requires an empty command queue.
- Commands get the canonical order (hand, then issue order, `kNoHand` last), because enqueue order differs between
  lockstep peers. It is a behaviour change, so it is its own slice outside the byte-identical refactor.

## Owner decisions at the end

- `game.md` accepted as the prototype gameplay description; pointer added to CLAUDE.md.
- The parallel fix session is considered merged: `sim` cuts may start.
- The scenario library runs in parallel with steps 4–5, after an ADR on its module boundary.

## Next

1. Step 4 cuts in the heat-map order: `markLogisticsDirty()` in one place, then `doorOf`/`isIdle`, then `world.cpp` cut
   A (save visitor and invariant checks out), the shared enter-house sequence, `world.cpp` cut B. Each `sim` slice gets
   a mapping slice first; the first one also checks whether events emitted between ticks are dropped (open item in
   sim.md). The `markLogisticsDirty()` cut was started and stopped at the owner's request: its unfinished, unbuilt
   edits sit as a WIP commit on the local branch `refactor/sim-logistics-dirty` (not pushed); finish it there or
   delete the branch and redo it.
2. The scenario library: ADR on the module boundary, then the move, in parallel with step 4.
3. Three small code slices from the sim.md review: canonical command sort (behaviour change, scenario suite), the
   empty-queue save precondition, and the end-of-tick assert that the dirty rect is empty.
