# Core split (phase 9)

Design note, 2026-12-21. Records the owner's decisions on the scope of phase 9 "Rdzeń", the core restructuring
before the map editor. Designs, reviews and ADRs: S1 and S3 in [screen-contract.md](screen-contract.md)
([ADR-0051](../decisions/0051-screen-contract-and-match-launcher.md)), W1 in [terrain-state.md](terrain-state.md)
([ADR-0052](../decisions/0052-terrain-state.md)); A1 and W3 are decided below.

Facts and risks: [core-files recon](../recon/phase9-recon/core-files.md) (seams S1-S3, A1-A3, W1-W3, sizes). Earlier
full World split plan: [world-split assessment](../recon/world-split-recon/assessment.md), with
[sim.md](../architecture/sim.md). Current screen rules: [ADR-0024](../decisions/0024-main-menu.md). Overlay module:
[debug tools research](../research/kam-remake/debug-tools.md).

**Goal.** Unblock the map editor, cut build time and make `Shell` small enough to work in. Phase 9 adds a main-menu
entry with a placeholder editor page and screen, plus the transitions for opening the editor, launching a test match
and returning. The editing tools belong to phase 10. Phase 9 carries no version number.

**Scope and order.**

| Step | Seam | What |
|---|---|---|
| 1 | S1 | Screen contract in `Shell` |
| 2 | A1 | Run paths out of `ApplicationOptions` |
| 3 | S3 | `MatchLauncher` |
| 4 | W1 | `TerrainState` behind the World facade |
| 5 | W3 | Header diet, a measurement first |

**Targeted World split.** Instead of the full split of the earlier plan, only `TerrainState` is extracted: the editor
and the generator both mutate terrain, so it gets one owner and one dirty-rect rule. The header diet is the only seam
that reduces the rebuild cost (about 132 s per `world.hpp` touch). The other state structs are not part of this phase.

**Requirements on the screen contract.**

- It hosts an editor screen next to the menu and the match.
- `OpenEditor` opens `EditorScreen` from the editor page with a request for a new map of the chosen size or an existing
  map file and its kind.
- `PlayMap` starts a single-player match from a saved map through `MatchLauncher` (`FromMap`). However the match ends,
  it returns to the suspended editor with the map open.
- Every screen can host the toggle widget of the future `overlay` module (gizmo): always in the editor, in a match
  only behind a command-line flag, never in multiplayer. The module reads state only through views and produces a
  neutral draw list for the map renderer and the minimap.

**Decisions for the refactor seams.** The implementer has the leeway named per item; mapping sizes the slices. Facts:
[core-files recon](../recon/phase9-recon/core-files.md), [terrain recon](../recon/phase9-recon/terrain-and-closure.md).

- **A1 `RunPaths`.** The run paths leave `ApplicationOptions` and travel as one `RunPaths` struct to the launcher and the
  match saver only; `GameSession` and `MatchScreen` take a small options struct of the two or three values they read, and
  stop including `application.hpp`. The field list is the implementer's.
- **W3 header diet.** Measure the rebuild time of a `world.hpp` touch (about 132 s before) and what removing the include
  from its most-included user saves. Forward declarations and a `WorldView` follow only on a clear gain; replacing
  includes alone removes few dependents.

**Out of scope.**

- S2, `MultiplayerSession`: the multiplayer plumbing stays in `Shell`
  ([ADR-0054](../decisions/0054-scope-of-1-0.md)).
- W2, `WorldBuilder`: belongs to the editor phase and is designed with the own map format, since the format is its
  input.
- A2 and A3: optional.

**Numbering.** After the owner's reorder: 9 core, 10 editor, 11 generator, 12 AI; campaigns follow 1.0. [ADR-0050](../decisions/0050-core-phase-and-generator-before-ai.md)
amends [ADR-0034](../decisions/0034-roadmap-to-1-0.md) accordingly.
