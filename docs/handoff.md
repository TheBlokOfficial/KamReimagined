# Session 175 handover: stabilisation fixes, camera and minimap

**Traps.** The owner's minimap model (deviations #66): default mode crops BOTH the minimap and the camera bounds to the
explored box; classic mode shows and binds the whole map. Exploring never changes zoom or moves the camera; it only
widens the pan area. Do not replace this model when fixing bugs in it (session 175 did, and had to restore it in C1b).
Implementation notes for C3: `docs/recon/minimap-camera-recon/c1-details.md` and `c1b-details.md` (C1's "classic does
nothing" statements are superseded by C1b).

**Open decisions.**
- Camera bound growth is invisible: the pan area widens silently as fog clears, and the bound feels like a wall.
  Recommendation: the frame is the explored box plus a margin of a few black tiles (`minimap.json` already has a
  margin field), so the bound reads as fog and grows out of sight; optionally a subtle darkening at the bound.
- P7 (b): imported editor terrain types disagree with the tiles on 36 % of tiles across all 414 r16397 maps.
  Recommendation: take the types from the tiles at import (ADR-0004); queue it on a yes.
- K1: `options_page.cpp:101` comment "(1600)" names nothing found. Recommendation: delete it.
- C2 centres the start camera on the middle of the `!CENTER_SCREEN` tile (+0.5, `src/game/src/shell.cpp`); Remake's
  point is 1-based. Recommendation: check Remake and align in C1c if it differs.

**Not checked in game yet** (owner): P0 settings scroll and minimap widget, P1 woodcutter hut, P2 chart, memo and inn
eaters, P3 barracks and common buttons with the logo click, P4 house messages, P5 UI scale, P7 stone edges, P8
fullscreen transitions (`docs/recon/fullscreen-recon/` stays until checked), P9, B-063, B-064, B-075; plus: render flip fix (scales 100-200,
Auto with resize and maximise, fullscreen), P3 woodcutter/workshops/market pages, drop-down (hold and release over a
row, one change), C1/C1b minimap and camera (non-square map, 1080p and 4K, explore without jumps, classic), start
camera at the player's start, tile outline (3x3 house plan and road on steep terrain, zoomed in). Unaudited scope:
everything from `35e12fc3` to `main`.

**Start with.** C1c (opus), then C3.

Resume phrase: `stabilizacja`
