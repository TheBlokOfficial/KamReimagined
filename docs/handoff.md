# Session 177 handover: camera rules done, unit actor model mapped

**Traps.**
- Camera and minimap follow [ADR-0037](decisions/0037-dynamic-view.md) and
  [ADR-0038](decisions/0038-camera-area-is-minimap-frame.md): the boundary blocks view edges and never pushes them;
  the camera area is the minimap frame (widened to the map aspect, never shrinking), one rectangle for both; the
  zoom-out floor counts the part of the view already outside the bound. Do not reintroduce
  centring on the bound or a bound that grows to hold the view; both caused the repeated camera jumps.
- `minimapFrameOfArea` replaced `nextFrame`; `minimumSize` is gone from `minimap.json` and the strict parser rejects a
  stale file that still has it.
- F4: the vertex block in `updateUnit` would leak a vertex for a corpse at step 0 of a diagonal
  ([f4-map](recon/unit-actor-recon/f4-map.md)).
- Movement jams are most likely the original's behaviour (same thresholds and order as Remake r16397), not a port bug;
  measure with M1b before changing `movement.json`.

**Open decisions.**
- P7 (b): imported editor terrain types disagree with the tiles on 36 % of tiles across all 414 r16397 maps.
  Recommendation: take the types from the tiles at import (ADR-0004); queue it on a yes.
- C2 centres the start camera on the middle of the `!CENTER_SCREEN` tile (+0.5, `src/game/src/shell.cpp`); Remake's
  point is 1-based. Recommendation: check Remake and align in C1c if it differs.
- Package build (`tools/package.ps1`) is not reachable through `tools/check.ps1`; the owner reruns it and sends the log
  if it fails.
- Remake's builder tower-range rule in `GetOutOfTheWay` is absent in ours ([m1-map](recon/unit-actor-recon/m1-map.md));
  owner decides whether to add it with M1a.
- Owner 2026-12-09, after the fixes: keep only the classic minimap; dynamic view is removed (slice C5, C1c dropped).
  The camera-minimum question below lapses with it.
- Camera minimum: when the map aspect is close to the window's, the start allows no zoom-out (area = view at default
  zoom, as decided). Recommendation if the owner wants slack: minimum = view one zoom step out.
- Thresholds in `movement.json` (lower = more fluid than the original) after M1b measures the clear times.

**Not checked in game yet** (owner): everything listed in session 176 (P0–P10c, B-063, B-064, B-075, P6 speech, F1,
C1d, F5–F8, render flip, drop-down, start camera, tile outline; `docs/recon/fullscreen-recon/` stays until checked),
plus F3 (objects under grey fog from memory), C4a/C4b and the zoom-out fix (camera edge rule, zoom-out until the rectangle fills the minimap, bottom strip
reachable, minimap proportions).
Unaudited scope: everything from `35e12fc3` to `main`.

Resume phrase: `aktorzy i zatory`
