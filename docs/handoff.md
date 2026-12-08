# Session 169 handover: knowledge documents D5, D6, D8 next

**In flight.** `feat/events-e7a-random-condition`: E7a WIP, paused with the mission events (B-065); delete the branch
if phase 12 drops it. Comment-cleanup survey (K1) done: `docs/recon/comment-cleanup-recon/survey.md`
(slices C1–C11; merge C11 into C10). Save-version tables keep their field-set words and drop the ADR references.

**Traps.** Every non-Debug build is `WIN32_EXECUTABLE`; stderr goes to `log.txt` next to the exe. Implementers without
worktree isolation switch the shared checkout to their branch: check out `main` before merging, and do not run two of
them at once without `isolation: worktree`. CLion can lock a file so `git checkout` fails to replace it; the file then
shows as modified and equals the branch version.

**Open decisions.** Trees_a provenance: `provenance.json` says `remake`, the removed A1 mapping said `original`;
recommendation: a researcher checks `docs/research/kam-remake/asset-provenance.md` and the sources, then fix. Unit
speech is English only (`packs/speech/eng/`), as before S5; recommendation: keep. ADR-0034 open questions stand
(ENet at phase 8, cap 12, fair AI, generator on the existing tileset, import from the original only on publishing);
peers get the host's start snapshot goes to an ADR at phase 8 (B-066).

**Start with.** D5. Agreed shape (owner, session 169): first look at the finished D1/D2 documents and follow their
form; each D document states rules, mechanisms, inputs and outputs, invariants, deviations from Remake, gaps and test
coverage, and points to data files for numbers instead of copying them. Order D5, D6, D8, then short D4 and D3, D9,
K1; D7 deferred. After D6, give the owner a list of questions on what the code cannot say, for
`docs/design/strategy.md` (Polish).

Resume phrase: `D5`
