# Session 186 handover: match loop after the lobby

**Traps.**
- `tools/check.ps1` does not check formatting, and `tools/kr.ps1 format` formats only uncommitted files: every
  implementer brief says to run it before committing (an agent once left `widgets.hpp` unformatted).
- The lobby Setup panel still shows the locally picked map and speed, not the room's broadcast; equal in phase 7,
  wrong once a real guest edits through the room.
- The save map-path prefixes (`maps:`, `campaigns:`, `mapsmp:`) in `src/game/src/shell.cpp` have no test; the risk
  audit before phase 8 should cover them.

**Open decisions.**
- Classic and Advanced AI in the lobby slot list follow Remake, while the project's AI differs
  ([#10](design/deviations.md#d10)): recommended to keep both until AI joins the match (7.6), then one "AI" item.
- Carried: the source for the pikemen-vs-cavalry rule in `design/strategy.md`; from session 178: P7 (b) terrain types
  from tiles at import, the start-camera centre check, the builder tower-range rule in `GetOutOfTheWay`, the M1a
  doorway gap, the package build log.

**Start with.** Map 7.6, then 7.7–7.10 (all unmapped).

Resume phrase: `drużyny lobby mecz`
