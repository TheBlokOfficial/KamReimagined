# Session 184 handover: net loopback and host

**Traps.**
- 7.3a (`net`) and 7.3c (pending views) were merged together without a joint full-suite run (disjoint files, each
  green alone): run the quick suite on `main` first.
- Two leftover worktree directories could not be deleted (files locked): `.claude/worktrees/agent-a40357fccb86719df`,
  `.claude/worktrees/agent-ac626527eb4816f70`; git no longer tracks them, delete them when free.
- Building agents run with `isolation: worktree` and are merged from main's checkout; at most two build at once. A
  finished agent's worktree stays locked: remove it with `git worktree remove -f -f`. clang-format is not on PATH in a
  worktree; `tools/env.ps1` loads CLion's copy.
- Mapping researchers have no shell: they leave the map uncommitted and the orchestrator commits it. The 7.1b-9 map's
  sizes are provisional (menu.cpp, `applyPlayersEvent`, tests/CMakeLists.txt not read).
- The save map-path prefixes (`maps:`, `campaigns:`, `mapsmp:`) in `src/game/src/shell.cpp` have no test; the risk
  audit before phase 8 should cover them.

**Open decisions.**
- Classic and Advanced AI in the lobby slot list follow Remake, while the project's AI differs
  ([#10](design/deviations.md#d10)): recommended to keep both until AI joins the match (7.4/7.6), then one "AI" item.
- Carried: the source for the pikemen-vs-cavalry rule in `design/strategy.md`; from session 178: P7 (b) terrain types
  from tiles at import, the start-camera centre check, the builder tower-range rule in `GetOutOfTheWay`, the M1a
  doorway gap, the package build log.

**Start with.** 7.3b (opus, tight fit: [map](recon/net-recon/7.3-map.md)), then 7.3d; map 7.3e after 7.3d.

Resume phrase: `host harmonogram intencje`
