# C1b: explored frame crops the minimap and binds the camera (owner's corrected scope)

Branch `fix/game-minimap-explored-crop`. Full quick suite green (1360 tests), formatted, warning-free build.

## Why the bugs happened and why this removes the cause

- Pre-C1 the camera bounds were read back from the last rebuilt minimap image (`syncCameraFrame` copied
  `m_minimapFit->frame`), so they were one frame late and did not exist without a UI. Now `GameInput::syncCameraFrame`
  computes the frame from the fog (`exploredBox` + `nextFrame`) at the start of every `update()`, before the camera
  moves; the minimap receives that same frame through `MinimapRebuildKey::frame` (so a frame change also rebuilds the
  image at once). One source, no read-back.
- Pre-C1 `clampCamera` clamped the zoom to the frame's floor, so a frame change zoomed the view. Now `clampCamera`
  clamps the zoom only to the whole map's floor (frame-independent, keeps the old window-resize behaviour); the frame's
  floor (`minZoom`) is applied only to player zooms (wheel, PageUp/Down, Backspace) as
  `clamp(target, min(floor, current), kMaxZoom)`, so a zoom already below a new, larger floor is never raised.
  On an axis where the view is larger than the frame the centre is the frame's middle (zoom kept).
- White rectangle: C1's corner clamp kept; `tileToPixel` maps through the frame, so it is clipped to the shown area.

## Code

- `src/game/include/kr/game/camera.hpp`, `src/game/src/camera.cpp`: `CameraFrame` + `CameraMap::frame` back
  (zero = whole map), `workFrame`/`framePad` restored, `playerZoom` helper, `clampCamera` uses whole-map floor.
- `src/game/src/game_input.{hpp,cpp}`: `syncCameraFrame(world)`, `minimapFrame()`, `setMinimapFrameSettings`,
  `setMinimapClassic`; frame reset when classic toggles (or spectator); `onTerrainHeightChanged` keeps the frame.
  Local hand is fixed per match, so no hand-change reset is needed.
- `src/game/src/minimap.{hpp,cpp}`: `MinimapFrame`, `ExploredBox`, `exploredBox`, `nextFrame` restored from
  7605b71c^; `MinimapFit::frame` replaces `mapWidth/mapHeight`; `fitFrame(frame, ...)` keeps C1 rounding;
  `pixelToTile/tileToPixel` through the frame; `Minimap::rebuild` uses `key.frame` (zero = whole map).
- `src/game/src/match_screen.{hpp,cpp}`: key gets `.frame = m_input.minimapFrame()`; classic flag forwarded to
  `GameInput`; `m_minimapClassic` member removed; frame settings passed at construction.
- Frame not saved (display state); after load the first update derives it from the explored plane, so it can be
  smaller than in a continuous run.

## Tests

- `tests/game/minimap_test.cpp`: restored exploredBox/nextFrame cases; new: frame keeps the whole map's drawn area
  and maps corners; `minimapAimTile` through a frame (band press clamps to the frame border); view edges clipped to a
  frame (inside, larger, partial, outside); closed rectangle over a growing frame with clamped cameras.
- `tests/game/camera_test.cpp`: frame bounds vs whole map (classic); growing frame leaves zoom and centre; a frame
  smaller than the view keeps the zoom and a zoom-out below the frame floor does not jump.

## C2 start camera (x + 0.5)

Not in `mission_terrain.cpp` or `match_assembly`: the +0.5 is in `src/game/src/shell.cpp:824-826`
(`enterMatch`, `startCamera = {x + 0.5, y + 0.5}`). Not changed. Also Remake's CENTER_SCREEN point is 1-based
(tile X spans X-1..X in its map units), so "the point itself" maps to our 0-based tile corner or centre only after
checking Remake's conversion; recommend a separate tiny check before changing.

## Not done / opportunities

- Minimap::m_settings is still used by object painting; frame settings now live in GameInput too (copy).
- No in-world test of `syncCameraFrame` (needs a World); covered by the pure tests and the owner check.
