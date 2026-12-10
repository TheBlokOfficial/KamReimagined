# Session 182 handover: multiplayer menu UI

**Traps.**
- Two agents in the main checkout switch its branch; run building agents with `isolation: worktree` and merge from
  main's checkout. clang-format is not on PATH in an agent worktree; `tools/env.ps1` loads CLion's copy.
- Owner, 10.12: one subagent at a time (budget).
- The save map-path prefixes (`maps:`, `campaigns:`, new `mapsmp:`) in `src/game/src/shell.cpp` have no test; the
  risk audit before phase 8 should cover them.
- MP menu research in `recon/mp-menu-recon/` has open items at the ends of `controls.md` (colour-markup parser, for
  7.1b-8) and `lobby-rules.md` section 9 (server-side kick/ban, host election, chat modes).

**Open decisions.** Before 7.1b-7: the lobby's peacetime control on Remake maps, which have no peacetime
([#89](design/deviations.md#d89); [#90](design/deviations.md#d90) proposes a barrier instead) — recommended: shown
disabled. The source for the pikemen-vs-cavalry rule in `design/strategy.md`. Carried from session 178: P7 (b) terrain types from tiles at import; the start-camera centre check; the builder tower-range rule in
`GetOutOfTheWay`; the M1a doorway gap; the package build log.

**Start with.** 7.1b-1.

Resume phrase: `menu MP jeden do jednego`
