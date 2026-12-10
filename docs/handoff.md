# Session 180 handover: lanes withdrawn, CU1, FW1, MV2b1 merged; ST1 next

**Owner's plan.** ST1 (charge without the jam) now, in the current unit model; then phase 7 starting with P7-R
(research and design of the match loop per [ADR-0034](decisions/0034-roadmap-to-1-0.md)), then multiplayer and the
editor. Group movement MV2b2/MV2b3/M1b4, the actor model A1–A4, HD1 and P2c are in the backlog (B-084–B-087).

**In flight: ST1 mapping.** A researcher was writing `docs/recon/group-movement-recon/st1-map.md` (excerpts, spec,
save field, scenarios, size, owner questions) when the session ended. If the file is missing or incomplete, map ST1
again from the row in [status.md](status.md); its questions go to the owner before the brief.

**Traps.**
- Two agents in the main checkout switch its branch; run building agents with `isolation: worktree` and merge from
  main's checkout.
- An agent worktree may have no clang-format on PATH: MV2b1 (`saveAt`, `pendingOrders`) was formatted by hand; the next
  `check.ps1` run on main shows whether it matches `.clang-format`.

**Open decisions.** Carried from session 178: P7 (b) terrain types from tiles at import; the start-camera centre check;
the builder tower-range rule in `GetOutOfTheWay`; the M1a doorway gap; the package build log.

**Not checked in game yet** (owner): everything listed in session 178's handover (session 176 list, F3, C4a/C4b,
zoom-out fix, C5, F2, F4, M1a), session 179 (MV1, FX1, FX2), plus this session: CU1 (the march direction cursor is the
size of the hand at UI x1, x1.5, x1.75 and twice as large at x2), FW1 (in Dynamic fog the last own soldier's death
plays its animation and sound, the area goes dark after). Unaudited scope: everything from `35e12fc3` to `main`; audit
before phase 8.

Resume phrase: `szturm bez zatoru`
