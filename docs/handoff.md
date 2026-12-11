# Session 183 handover: multiplayer menu UI

**Traps.**
- Building agents run with `isolation: worktree` and are merged from main's checkout; at most two build at once. A
  finished agent's worktree stays locked: remove it with `git worktree remove -f -f`. clang-format is not on PATH in a
  worktree; `tools/env.ps1` loads CLion's copy.
- Parallel agents on the MP menu edit the same files (`menu.cpp`, `server_list_page.*`, `widgets.*`, CMake lists);
  expect small merge conflicts and have the next agent `git merge main` and run the full suite before done.
- The save map-path prefixes (`maps:`, `campaigns:`, `mapsmp:`) in `src/game/src/shell.cpp` have no test; the risk
  audit before phase 8 should cover them.
- MP menu research has open items at the ends of `recon/mp-menu-recon/controls.md` (colour-markup parser, for 7.1b-8)
  and `lobby-rules.md` section 9 (server-side kick/ban, host election, chat modes).
- 6a left gaps for later: grey "cannot take" locations, list-cell hover colour, "too close to AI-only colours"
  greying, and the location dropdown shows 10 rows (project `kDropRows`) where Remake shows 16.

**Open decisions.**
- Before 7.1b-7c: the lobby's peacetime control on Remake maps, which have no peacetime
  ([#89](design/deviations.md#d89); [#90](design/deviations.md#d90)) — recommended: shown disabled at 0, the speed
  bar disabled with it. The other 7.1b-7 questions (six radio items, empty favourites column, difficulty row deferred,
  compact tabs skipped, natural A–Z sort) follow the map's recommendations unless the owner objects.
- 6b: let the location dropdown show 16 rows as in Remake — recommended, per list, without changing `kDropRows`.
- Carried: the source for the pikemen-vs-cavalry rule in `design/strategy.md`; from session 178: P7 (b) terrain types
  from tiles at import, the start-camera centre check, the builder tower-range rule in `GetOutOfTheWay`, the M1a
  doorway gap, the package build log.

**Start with.** 7.1b-6b.

Resume phrase: `lobby gracze zdarzenia`
