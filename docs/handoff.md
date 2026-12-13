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

**Start with.** Queue row L-fix, the owner's lobby report of 13.12 (check each against Remake r16397 first):
1. Create server / Find by IP panel (name, port, IP): background texture has the wrong position or scale.
2. Disabled free slots: the "Wolne" caption stays white; it should be greyed with the slot.
3. Player drop-down lists close on a click outside them (check what Remake does).
4. Map drop-down: its header is not as black as the list; our headers have a hover effect Remake lacks.
5. Moving the game speed slider flashes Start (disabled, then enabled) as if the page rebuilt; Remake does not.
6. Checkboxes Host configures player, Random locations in teams, Allow spectating do nothing.
7. Classic / Advanced AI cannot be set on a slot (dropped requests, see the AI decision above; maybe hide them for now).
8. After picking a map, its player count and size ("6", "L") are drawn outside the panel, right of the map list.
Then map 7.6 and 7.7–7.10 (all unmapped).

Resume phrase: `drużyny lobby mecz`
