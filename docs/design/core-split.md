# Core split (phase 9)

Design note seed, 2026-12-21. Records the owner's decisions on the scope of phase 9 "Rdzeń", the core restructuring
before the map editor. **Still to come:** 2-3 variants per seam, a review, and an ADR for the screen contract.
Until then the seams below are scope, not design.

Facts and risks: [core-files recon](../recon/phase9-recon/core-files.md) (seams S1-S3, A1-A3, W1-W3, sizes). Earlier
full World split plan: [world-split assessment](../recon/world-split-recon/assessment.md), with
[sim.md](../architecture/sim.md). Current screen rules: [ADR-0024](../decisions/0024-main-menu.md). Overlay module:
[debug tools research](../research/kam-remake/debug-tools.md). Deferred multiplayer extraction:
[backlog B-101](../backlog.md).

**Goal.** Unblock the map editor and cut build time; not a full cleanup. Nothing changes for the player, so the phase
carries no version number.

**Scope and order.**

| Step | Seam | What |
|---|---|---|
| 1 | S1 | Screen contract in `Shell` (needs an ADR) |
| 2 | A1 | Run paths out of `ApplicationOptions` |
| 3 | S3 | `MatchLauncher` |
| 4 | W1 | `TerrainState` behind the World facade |
| 5 | W3 | Header diet: callers stop including `world.hpp` |

**Targeted World split.** Instead of the full split of the earlier plan, only `TerrainState` is extracted: the editor
and the generator both mutate terrain, so it gets one owner and one dirty-rect rule. The header diet is the only seam
that reduces the rebuild cost (about 132 s per `world.hpp` touch). The other state structs are not part of this phase.

**Requirements on the screen contract.**

- It hosts an editor screen next to the menu and the match.
- The editor's "play this map" and "open this map" go through `MatchLauncher`.
- Every screen can host the toggle widget of the future `overlay` module (gizmo): always in the editor, in a match
  only behind a command-line flag, never in multiplayer. The module reads state only through views and produces a
  neutral draw list for the map renderer and the minimap.

**Out of scope.**

- S2, multiplayer extraction from `Shell`: backlog B-101, when `Shell` is next opened for network work.
- W2, `WorldBuilder`: belongs to the editor phase and is designed with the own map format, since the format is its
  input.
- A2 and A3: optional.

**Numbering.** After the owner's reorder: 9 core, 10 editor, 11 generator, 12 AI, 13 campaigns. A new ADR amending
[ADR-0034](../decisions/0034-roadmap-to-1-0.md) records this at the start of phase 9.
