# Session 148: fog closed, minimap next

Fog slices S1-S11 are merged ([ADR-0029](../decisions/0029-fog-of-war.md), [design](../design/fog-of-war.md)). The next
session starts the minimap.

**What #66 decides.** [deviations.md #66](../design/deviations.md#d66): the minimap shows the bounding rectangle of the
player's explored area plus a margin and grows as more is explored; constant per-tile detail (smooth corner colours,
relief shading from heights) scaled to the panel, black fills the short side. It shows what the map shows under fog:
unexplored black, grey from the terrain memory, enemy houses from `seenHouses`, enemy units only on visible tiles;
classic mode as Remake. Roads get one neutral colour (no owner), grain and wine fields are not drawn. Prototype ideas
(squad markers from the flag sprite, no unit dots) come only after the simple version is judged in game.

**Research.** [minimap.md](../research/kam-remake/minimap.md): Remake's 176x176 map, one pixel per tile, refresh every
10 ticks, owner colours.

**Fog APIs to read.**
- `sim::FogState` (`src/sim/include/kr/sim/fog.hpp`): `isExplored(hand, tile)`, `isVisible(hand, tile)`,
  `isVertexLit(hand, vertex)`; the `seenHouses` records.
- `sim::World` (`src/sim/include/kr/sim/world.hpp`): `seenTile(hand, tile)` is the raw memory entry, `playerTile(hand,
  tile)` is what the hand believes (live, remembered or empty ground).
- `game::SeenTerrainView` (`src/game/src/seen_view.hpp`): the live planes patched by the memory, incl. vertex heights
  and kinds; use it for terrain colour and shading so the minimap matches the main view.

**Current minimap code.** None exists yet: `src/game/src/match_screen.cpp` (line ~362 only clips the map view as Remake
does) and `src/menu/src/single_map_page.cpp` (a reserved space for the map preview).

**Next steps.** Design note from the research and #66; `reviewer`; ADR with a slice list (goal, files, lines);
roadmap update. Then mission events E1-E3 and the ADR-0030 review (item 5 of the
[old handover](2026-12-03-phase5-fog-s7-s9.md)).

**Open small follow-ups.**
- `LiveTile` uses `std::function` in `sim`: fine, revisit if profiling asks.
- `FogFoot` is a one-value enum with leftover plumbing: clean up.
- `march_column_pass` failed once under load: check for nondeterminism before the audit.
- Owner to drop the old worktrees and the stash listed in the old handover.
