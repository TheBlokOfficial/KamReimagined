# Session 208 handover: phase 9 mapping and implementation

**In flight.** If `git status` shows uncommitted changes in `docs/design/screen-contract.md`,
`docs/design/terrain-state.md`, `docs/design/core-split.md`, `docs/design/deviations.md`, `docs/decisions/` (ADR-0051
screen contract and `MatchLauncher`, ADR-0052 `TerrainState`) or `docs/design/reviews/`, they are the finished phase-9
design work: review them briefly and commit them to `main` first.

**Start with.** Every phase-9 decision is taken and recorded; do not reopen them. The holistic choices (screen stack,
`MatchSource`/`MatchLink`/`MatchSaver`, ownership and teardown order, `TerrainState` variant A with save and hash
unchanged, editor navigation after Remake, unsaved-changes tracking) are in ADR-0051, ADR-0052 and their design notes.
What the owner left to the implementer is named in the decisions section of `core-split.md` (the `RunPaths` field
list, the `MultiplayerSession` destruction order with a test, which headers get forward declarations).
1. Take queue row 1 in `status.md`: map the phase-9 slices into `docs/recon/phase9-recon/` per the contract `## Workflow`
   "Mapping" (verbatim excerpts with path and line range, `read/write` sizes, cuts to fit a 150k sonnet agent), starting
   from the slice rows already in `status.md`.
2. Write the sizes into the slice rows and remove row 1.
3. Implement the slices in queue order: thin end-to-end path first, `main` green after each.

To resume, use `faza 9`.
