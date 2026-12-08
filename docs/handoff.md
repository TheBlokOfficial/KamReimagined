# Session 171 handover: D6 and D8 done, K1 next

**Traps.** A `reviewer` subagent cannot write a report file (the harness refuses its Write and it returns the whole
report twice); ask reviewers for a short text return, and give file reports to a `researcher`. Implementers without
worktree isolation switch the shared checkout to their branch: check out `main` before merging. Every non-Debug build is
`WIN32_EXECUTABLE`; stderr goes to `log.txt` next to the exe. A doc-writer has no shell or delete tool: delete and count
lines yourself. One writer per file set; a writer assembling a whole subsystem ran out of budget.

**Open decisions (owner).** (1) Deviation #50 still points to the missing `sim-differences.md`, and B12–B14 (slot
assignment, route without cache, blow order) are written nowhere; recommendation: the D6 files carry them
(`movement/groups/formations.md` already says slot assignment differs only in tie choice) and #50 is repointed.
(2) `design/combat.md` section 4 soft rules and section 7 candidates: which are done, rejected or open (D6 files list
them neutrally as "proposed, not built"). (3) `design/friendly-fire.md`: strengthened variant adopted? (4) Wild animals
in combat; recommendation: no. (5) ADR-0022 says `content` depends on core, data, sim; CMake also links `ai`;
recommendation: a short new ADR line or accept CMake as truth. (6) Backlog: a shallow review found only B-060 likely
fixed and 13 unsure (B-004, B-005, B-017–B-021, B-025, B-031, B-033, B-034, B-037, B-044); the owner names the items
known to be fixed. Earlier ones stand: Trees_a provenance, unit speech English only, ADR-0034 open questions, B-066.

**Start with.** K1, mapping first (its row is `?`), then code (e.g. B-070–B-073). D9 was dropped: `deviations.md`
is already one line per entry with stable anchors, and unbuilt directions have no design for an ADR. D4 and D3 are
deferred until work in fog or AI needs them (owner, session 171: knowledge documents cost too much to write and keep
ahead of need). E7a branch `feat/events-e7a-random-condition` stays paused with B-065.

Resume phrase: `K1`
