# Session 166 handover: releases, roadmap, audit next

**In flight.** `feat/events-e7a-random-condition`: E7a WIP, paused with the mission events (B-065); delete the branch
if phase 12 drops it.

**Traps.** The packaged game reads Remake files from `kam/`, listed in `cmake/KrPackage.cmake`; a loader that starts
reading a new Remake file must be added there, or the zip shows a missing asset only at runtime (A1 removes this).
Every non-Debug build is now `WIN32_EXECUTABLE`, so the `release` preset has no console; stderr goes to `log.txt`
next to the exe. Implementers without `isolation: worktree` share the main checkout. A merge from an agent branch
fails while its untracked recon copy sits in the main checkout: move the copy aside first.

**Open decisions.** In ADR-0034 under open questions, each with its recommendation: networking library (ENet, at the
start of phase 8, needs consent), multiplayer cap 12, fair AI by default, generator on the existing tileset first,
import from the original only on a decision to publish. Nothing is pushed: `main` and tag `v0.1.0` are local; push on
the owner's word.

**Start with.** AU, the risk audit, by the procedure in the contract `## Workflow` (Risk audit), scope in `status.md`
`## Audyt`.

Resume phrase: `audyt AU`
