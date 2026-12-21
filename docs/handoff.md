# Session 208 handover: phase 9 mapping and implementation

**Start with.** Every phase-9 decision is taken and recorded; do not reopen them. The holistic choices (screen stack,
`MatchSource`/`MatchLink`/`MatchSaver`, ownership and teardown order, `TerrainState` variant A with save and hash
unchanged, editor navigation after Remake, unsaved-changes tracking) are in ADR-0051, ADR-0052 and their design notes.
What the owner left to the implementer is named in the decisions section of `core-split.md` (the `RunPaths` field
list, the `MultiplayerSession` destruction order with a test, which headers get forward declarations).
0. Verify the unchecked design work before mapping (it was committed without the orchestrator reading it): a reviewer
   checks ADR-0051, ADR-0052, `screen-contract.md` and `terrain-state.md` against both reviews in
   `docs/design/reviews/` (every finding applied), re-checks the terrain blocker fix (Lock bit only in `report`,
   `settleNow` leaves `pending`: hash and save format must stay unchanged), and judges three choices the writer made
   beyond its brief (`FromSetup` dropped from `MatchSource`; the editor's `commit()` clears the fog journals;
   `ScreenFlow` holds the pending match). Then fix in place: add the `## Faza 9: etapy` table to `status.md` (template
   in `documents.md`), make the `core-split.md` header no longer say "scope, not design", and have the owner read
   deviation #112 in `deviations.md`. A finding that changes a decision goes to the owner with a recommendation.
1. Take queue row 1 in `status.md`: map the phase-9 slices into `docs/recon/phase9-recon/` per the contract `## Workflow`
   "Mapping" (verbatim excerpts with path and line range, `read/write` sizes, cuts to fit a 150k sonnet agent), starting
   from the slice rows already in `status.md`.
2. Write the sizes into the slice rows and remove row 1.
3. Implement the slices in queue order: thin end-to-end path first, `main` green after each.

To resume, use `faza 9`.
