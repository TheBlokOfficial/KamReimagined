# Session 207 handover: phase 9 start

**Traps.** Game processes launched from the same installation share `SavesMP`. Use separate installations or machines
when checking multiplayer saves.

**Start with.** Phase 9 (core) with the owner: settle what the phase actually does from
[core-split.md](design/core-split.md) and [core-files.md](recon/phase9-recon/core-files.md), write the ADR amending
ADR-0034 (phase numbers 9–13), then cut the work into mapped slices in [status.md](status.md). The owner may hand the
slices to another agent engine, so each slice must stand on its own brief; the owner decides who runs it.

**Open with the owner.** In-game check of 0.4.0: a guest save made at the very start of a match resumes and runs; a
defeated host opening the statistics does not pause a guest still playing.

To resume, use `faza 9`.
