# Session 170 handover: D6 writers, then the old architecture documents

**In flight.** D6 is mapped: `docs/recon/d6-combat-recon/map.md` gives two trees (`architecture/movement/` 18 files,
`architecture/combat/` 10 files) and eight writers W1–W8. They were stopped before writing anything because the session's
budget was nearly spent; a fresh session can launch all eight at once. Decisions already given to them: removed modes
(ADR-0012, ADR-0013) get one "removed" line; D6 owns the `Unit` record and action/task machinery; the UI side
(`src/game` group_march, group_attack, group_panel, unit_pick) is D7; fog rules on orders get one pointer to the fog
docs; "No dedicated test." where nothing tests a mechanism; what a design note proposes but the code lacks goes under
Gaps as "proposed, not built"; `sim-differences.md` does not exist and is not cited. Then link-check, a
`docs/architecture/README.md` entry, D6 out of the status queue, recon directory deleted. E7a branch as before
(`feat/events-e7a-random-condition`, paused with B-065).

**Open decisions (owner, asked in session 170, unanswered).** (1) Deviation #50 points to the missing
`sim-differences.md`, and B12–B14 (slot assignment, route without cache, blow order) are written nowhere;
recommendation: the D6 files carry them and #50 is repointed. (2) `design/combat.md` section 4 soft rules and section 7
deviation candidates: which are done, rejected or still open. (3) `design/friendly-fire.md`: is the strengthened
variant adopted? (4) Wild animals in combat; recommendation: no, as now. Earlier ones stand: Trees_a provenance, unit
speech English only, ADR-0034 open questions, B-066.

**Next after D6.** The owner wants the old `architecture/` documents (README, overview, sim, saves, game-map) audited
for duplication with the new trees, staleness against the code and whether to split them; one reviewer writing
`docs/recon/arch-docs-audit/report.md` with a keep/split/trim/delete table, decided by the owner. After that the
strategy questions for `docs/design/strategy.md`, then D8, D4, D3, D9, K1.

**Traps.** Every non-Debug build is `WIN32_EXECUTABLE`; stderr goes to `log.txt` next to the exe. Implementers without
worktree isolation switch the shared checkout to their branch: check out `main` before merging. CLion can lock a file
so `git checkout` fails to replace it. A doc-writer has no shell or delete tool: delete and count lines yourself. One
writer assembling a whole subsystem ran out of budget; give each writer only its own files.

Resume phrase: `D6`
