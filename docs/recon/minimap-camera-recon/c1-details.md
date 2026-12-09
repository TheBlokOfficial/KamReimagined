# C1 camera and minimap: details

Branch `fix/game-camera-minimap-frame`. Spec: `docs/recon/minimap-camera-recon/review.md`.

## Causes (for the owner, per bug)

- **Camera jumps / zoom floor changes while exploring (F1, F2, F7).** The camera's bounds were copied every frame from
  the minimap's explored-area frame, which grew with fog reveal, was reset by a hand change or the classic toggle, and
  was read back from the last rendered image (one frame late, absent without UI). Fix: `CameraMap` has no frame any
  more; bounds are `[0, W] x [-topPad, H]` built from terrain at construction (and on a height change). Nothing from
  fog, minimap or UI reaches them, so the cause is gone, not damped.
- **Rectangle edge missing / flickering / open (F4, F5, reported bug 1).** Edges whose view coordinate fell outside the
  drawn area were dropped: at the zoom floor float edges land a few 1/65536 outside the border (flicker), the top pad
  lies above row 0 (open top, Remake draws it), and an axis where the view is larger than the map had both edges
  dropped (two lone lines). Fix: the rectangle's corners are clamped into the drawn area before the pixel edges are
  taken, so all four edges always exist and lie inside it (owner: clipped and closed).

## What changed

- `camera.hpp/.cpp`: `CameraFrame`, `CameraMap::frame`, `workFrame`, `framePad` removed. `minZoom` = whole map with
  pad. `clampCamera` returns early on an empty view or map (F9).
- `minimap.hpp/.cpp`: `MinimapFrame`, `ExploredBox`, `exploredBox`, `nextFrame` and the frame-growth helpers removed.
  `MinimapFit` holds `mapWidth/mapHeight` instead of a frame; `fitFrame(imageSize, mapWidth, mapHeight)` rounds to
  nearest (F11). `pixelToTile/tileToPixel` map the drawn area to the whole map. New `toMinimapFixed(float)` is the one
  float -> 1/65536 conversion, used by the pointer (`game_input.cpp`) and the rectangle (`match_screen.cpp`) (F8).
  `MinimapRebuildKey::classic` removed; `Minimap::m_frame` removed.
- `minimapViewEdges`: clamps both corners into the drawn area; no edges only when the rectangle does not overlap it.
- `game_input.*`: `syncCameraFrame` removed (three calls).
- `match_screen.*`: key without `classic`; `setMinimapClassic` kept, stores the flag only (comment says it has no effect).
- Tests: `tests/game/camera_test.cpp` (frame cases replaced by: floor fit with centred larger axis on a 128x64 map;
  property loop over maps/views/zooms/centres for bounds, centring and idempotence; empty view unchanged; resize
  shrink/grow). `tests/game/minimap_test.cpp` (exploredBox/nextFrame cases removed; fitFrame against Remake rounding
  for 128x64, 100x250, 160x96; mapping round trip and corners; aim clamp and shared `toMinimapFixed`; exact-fit snap
  with +-3/65536; top bound; property loop of closed rectangle inside the drawn area for 4 maps x 3 image sizes x
  3 views x zooms x centres).

## Deviations from the review

- R7 says "an edge still outside is omitted"; the owner's brief requires the rectangle always closed at the drawn
  area's borders, so outside edges are clamped onto the border instead. This also covers the top pad (Q3) and the
  half-pixel snap, so no `topPad` parameter and no separate snap were needed. Differs from Remake, which drops lines
  whose view edge is outside the map (Observable; owner's explicit choice).
- The type keeps the name `CameraMap` (review calls it `CameraBounds`) to avoid a rename across call sites.
- F10 (key zoom unclamped until end of step) left as is: the step still ends in one `clampCamera`.
- `minimapAimTile` keeps its `mapWidth/mapHeight` parameters although `MinimapFit` now carries them.

## Classic minimap setting after this change (Q2)

It has no effect: the minimap always shows the whole map with transparent bands, fog and object filters are the
same either way, and camera bounds come from terrain only. The setting is still read/written (`data/settings`), the
options checkbox still shows, `shell.cpp` still forwards it to `MatchScreen::setMinimapClassic`, which only stores it.

## For C3 (docs) and later

- `minimap.json` `margin`/`minimumSize` and `MinimapSettings::margin/minimumSize` are now unused by the game (parser
  and its test still read them).
- docs/design/minimap.md "Frame" and "View rectangle", ADR-0032 consequences, deviations #66 describe the old frame.
- After the vertical-flip fix lands, repeat the by-hand minimap check (F6 c).
