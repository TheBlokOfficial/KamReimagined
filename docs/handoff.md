# Session 176 handover: P slices done, fog and camera fixes

**Traps.**
- Minimap and camera (deviations #66, `docs/recon/minimap-camera-recon/c1d-details.md`): the explored frame is the
  explored box plus an 8-tile margin tracked tile by tile; the camera bound only grows and always holds the view, so
  exploring never moves or zooms the camera. Do not reintroduce "centre on the bound when the view is larger"; that
  was the cause of the jumps fixed three times before.
- Black fog (deviations #12, `docs/design/fog-of-war.md`): a tile is black only when all its vertices are unexplored
  (same rule as road and house plans). Player walk and rally orders onto it are refused in `sim` with the reject sound;
  AI and mission scripts are exempt. Scenarios that need a first walk into the unknown use a mission walk event.
- F3 is a render-only change (`game_session.cpp` passes the live terrain view to `beginFrame`); the sim already keeps
  the per-hand memory, so no save or hash change.

**Open decisions.**
- P7 (b): imported editor terrain types disagree with the tiles on 36 % of tiles across all 414 r16397 maps.
  Recommendation: take the types from the tiles at import (ADR-0004); queue it on a yes.
- C2 centres the start camera on the middle of the `!CENTER_SCREEN` tile (+0.5, `src/game/src/shell.cpp`); Remake's
  point is 1-based. Recommendation: check Remake and align in C1c if it differs.
- Package build (`tools/package.ps1`, -O3 player config) is not reachable through `tools/check.ps1`; the -Werror fix in
  `house_panel.cpp` was verified at -O2 only. The owner reruns the package build and sends the full log if it fails.

**Not checked in game yet** (owner): everything listed in session 175 (P0–P9, B-063, B-064, B-075, render flip,
drop-down, start camera, tile outline; `docs/recon/fullscreen-recon/` stays until checked), plus this session: P6
speech in 9 languages with live switch (watch for mute units where a locale has fewer voice variants), P2b results
chart, P10b/P10c map preview with location markers, F1 fog order refusal and reject sound on mountain/water, C1d camera
and minimap, F5–F8 speeds x1/x1.5/x3/x10. Unaudited scope: everything from `35e12fc3` to `main`.

**Start with.** F3 (small, `game`), then F4 (owner wants the cause of the sliding death explained in plain words),
then F2, then map HD1 and P2c before they head the queue.

Resume phrase: `mgła i kamera`
