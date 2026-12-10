# Session 181 handover: phase 7 designed (ADR-0041), 7.2a merged; 7.1a next

**Traps.**
- Two agents in the main checkout switch its branch; run building agents with `isolation: worktree` and merge from
  main's checkout. clang-format is not on PATH in an agent worktree; `tools/env.ps1` loads CLion's copy (7.2a used it).
- [7.1-map.md](recon/match-loop-recon/7.1-map.md): its 7.1a part is current; its 7.1b part (minimal lobby) is obsolete
  after the owner's call for the whole multiplayer menu one to one with Remake (row 7.1b-R). The 7.1a brief must first
  check in Remake how MP maps set alliances and default goals: the research notes disagree on fight maps.
- `docs/research/kam-remake/match-network.md` is ~10.9 KB, a little over the 10 KB limit; tighten it when next touched.

**Open decisions.** Carried from session 178: P7 (b) terrain types from tiles at import; the start-camera centre check;
the builder tower-range rule in `GetOutOfTheWay`; the M1a doorway gap; the package build log.

**Not checked in game yet** (owner): everything listed in session 180's handover (sessions 176-180 lists, CU1, FW1),
plus 7.2a: a windowed run still writes log.txt with "menu ready" and the "startup:" lines, now prefixed "info: "; a
forced warning (e.g. unwritable settings.json) shows "warning: cannot write ..." in log.txt. Unaudited scope:
everything from `35e12fc3` to `main`; audit before phase 8.

**Start with.** 7.1a (mapped, opus), then 7.1b-R (widget-table research of Remake's multiplayer menu). 7.2b can run in
parallel with 7.1a (disjoint files except `content`; check the map before pairing).

Resume phrase: `lobby jeden do jednego`
