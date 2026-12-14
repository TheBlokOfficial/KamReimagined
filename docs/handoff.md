# Session 188 handover: closing phase 7

**In flight.** The phase 7 risk audit (limited by the owner to foundations later phases rely on; reports in
`docs/recon/phase7-audit-recon/`) has two fixes running when the session ended, each committed on its branch in its slot
if the agent finished:

- `fix/sim-setup-writes-tick0` in `D:\Projekty\KamReimagined-slot3`: finding M2 of `sim-state.md` (setup writes reach
  passability only after tick 1 and are not saved).
- `fix/host-save-sealed-turns` in `D:\Projekty\KamReimagined-slot1`: finding M1 of `sim-state.md` plus `sealForSave`
  of `host-pipeline.md` (a save loses the host's sealed future turns at delay > 1).

For each: `git -C <slot> log main..HEAD` and `git -C <slot> status`. A commit with a green check: merge `--no-ff`,
release the slot (`tools/slot.ps1 -Slot N -Release`). No commit or a handover file
(`docs/recon/phase7-audit-recon/<slice>-handover.md`): rerun the slice from the finding with a new implementer. Both
may touch world save; merge one, then check the other merges clean.

**Traps.** The `[kam][slow]` long save/load determinism test (`mission_determinism_test`, around line 583) skips
without `KR_KAM_REMAKE_DIR` and the packs; check it ran, not skipped. The headless soak does no save/load.

**Open decisions.** `lastPassword` is kept in plain text in `settings.json` (`save-parsers.md` F3): recommend keeping
it, as Remake does, unless the owner wants it out. B-090 is due at the phase close.

**Start with.** Merge the two fixes, then one full check (`tools/check.ps1 -Full`, the slow long run included). Then
move the `## Audyt` marker in `status.md` to `main`, close phase 7 (version 0.3 per ADR-0036, CHANGELOG section,
stages table out), delete `docs/recon/match-loop-recon/` and `phase7-audit-recon/`, and review the backlog (phase close
rule in `documents.md`).

Resume phrase: `zamknij fazę 7`
