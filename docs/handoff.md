# Session 182 handover: multiplayer menu UI

**Traps.**
- Two agents in the main checkout switch its branch; run building agents with `isolation: worktree` and merge from
  main's checkout. clang-format is not on PATH in an agent worktree; `tools/env.ps1` loads CLion's copy.
- Owner, 10.12: one subagent at a time (budget).
- 7.1a-2 is unmapped; its [handover](recon/match-loop-recon/7.1a-handover.md) names the files and steps, so mapping is
  short. Delete that handover file after 7.1a-2 merges.
- MP menu research in `recon/mp-menu-recon/` has open items at the ends of `controls.md` (colour-markup parser, for
  7.1b-8) and `lobby-rules.md` section 9 (server-side kick/ban, host election, chat modes).

**Open decisions.** The owner's yes on the first six MP maps in `assets_src/maps_mp.json` (recommended). Carried from
session 178: P7 (b) terrain types from tiles at import; the start-camera centre check; the builder tower-range rule in
`GetOutOfTheWay`; the M1a doorway gap; the package build log.

**Start with.** 7.1a-2, then 7.1b-1.

Resume phrase: `menu MP jeden do jednego`
