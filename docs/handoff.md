# Session 207 handover: phase 9 start

**Traps.** Game processes launched from the same installation share `SavesMP`. Use separate installations or machines
when checking multiplayer saves.

**Start with.** Phase 9 (core), planning only, cheaply; another engine implements the slices afterwards, so this
session reads and writes documents and implements nothing. Plan agreed with the owner (21.12):
1. A `sonnet` researcher checks whether [core-split.md](design/core-split.md) with
   [core-files.md](recon/phase9-recon/core-files.md) is already a design note or only a scope, and lists what is missing.
2. A light walk with the owner through the phase items (screen contract in `Shell`, paths out of `Application`,
   `MatchLauncher`, multiplayer to `MultiplayerSession`, `TerrainState`, slimmer headers); the owner decides.
3. A design note with variants and one `opus` design review only for the screen contract (a new mechanism); the
   rest is a refactor recorded in core-split.md. A `sonnet` doc-writer writes the ADR amending ADR-0034 (phase numbers).
4. `sonnet` researchers map the slices into `docs/recon/phase9-recon/` (excerpts, `read/write` sizes, cuts to fit
   the agent budget), so each slice stands on its own brief.
5. The mapped slices go to the queue in [status.md](status.md); the session ends there.

**Open with the owner.** In-game check of 0.4.0: a guest save made at the very start of a match resumes and runs; a
defeated host opening the statistics does not pause a guest still playing.

To resume, use `faza 9`.
