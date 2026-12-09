# Camera and minimap: holistic review

Review of `main` at `067852e3` (read only). Scope: `src/game/include/kr/game/camera.hpp`, `src/game/src/camera.cpp`,
`src/game/src/minimap.{hpp,cpp}`, the camera/minimap parts of `src/game/src/game_input.cpp` and
`src/game/src/match_screen.cpp`, `src/game/src/game_ui.cpp:242-263`, `src/ui/src/widgets.cpp:1385-1390`,
`docs/design/minimap.md`, ADR-0032, deviations #66, and Remake r16397 (`D:\Projekty\kam_remake_ref`, read only).

Owner target (not reviewed): the minimap frame has the whole map's aspect and is fixed for the whole match from
mission start (no growth; unexplored stays black; transparent bands); the camera follows Remake's zbFull applied to
that frame; the white rectangle is clipped to the drawn map area and never drawn outside it.

## Remake reference (r16397)

- **Observable** zbFull zoom floor: `min(viewW / (40 (MapX-1)), viewH / (40 (MapY-1+TopPad)))`, i.e. the whole map
  fits in both axes and one axis shows void (`src/gui/KM_Viewport.pas:132-136`). Zoom range 0.01..8 (`:120`).
- **Observable** zbFull position: per axis `tiles = min(halfView, mapSpan/2)`, centre clamped to
  `[tiles, Map-1-tiles]`, Y low bound `tiles - TopPad`; an axis whose view exceeds the map collapses to one point, the
  map centred and immovable (`KM_Viewport.pas:221-234`). TopPad = highest top hill + 0.75 (`:195-198`).
- **Observable** Window resize re-applies the zoom floor, position kept then clamped (`KM_Viewport.pas:156-167`,
  `:114-147`). The map size changing does not re-clamp the zoom (`:170-176`).
- **Observable** Wheel zoom pivots on the cursor tile, then the position is clamped (`src/gui/KM_InterfaceGame.pas:
  564-590`); our `zoomAround` + one clamp gives the same result on flat ground.
- **Observable** Minimap paint area has the map's aspect, longer side fills, offset `(size - paint) div 2`, paint
  side `Round(...)` (`src/controls/KM_ControlsMinimapView.pas:96-113`).
- **Observable** View rectangle: `GetMinimapClip` rounds the view to whole tiles and clamps it to `[1, MapX] x [1,
  MapY]` (`KM_Viewport.pas:281-287`); each of the four lines is drawn only if that view edge lies inside the map
  (`GetMinimapClipLines`, `:291-301`; drawing `KM_ControlsMinimapView.pas:269-298`). The N line counts TopPad as map
  (`:295`): with the camera at its top bound the N line is drawn along the minimap's top border.
- **Internal** Minimap click maps with `(MapX+1)/paintWidth` and truncates to a tile (`KM_ControlsMinimapView.pas:
  154-158`), while drawing uses `paintWidth/MapX` (`:161-166`): Remake's click and drawing use two different scales.
  Our single fixed-point mapping is better; keep it.
- **Observable** Mission start: the camera is centred on the local hand's `CenterScreen` (mission `!CENTER_SCREEN`,
  default the map centre) and the zoom reset to the default (`src/game/KM_Game.pas:800,816`, default `:1343`).

## Findings (most severe first)

### F1 [major] The camera bounds come from a frame that grows with exploration (reported bug 2)

`src/game/src/game_input.cpp:162-169` copies the minimap's current frame into `CameraMap.frame` every frame;
`camera.cpp:193-202` (`minZoom`) and `camera.cpp:59-67` (`clampCentre`) bind to it. The frame grows in
`minimap.cpp:101-139` whenever the explored box leaves it (fog reveal, every 10-tick rebuild,
`match_screen.cpp:735-750`).
- Scenario: zoomed out to the floor, the view wider than the frame on one axis, so `clampAxis` (`camera.cpp:54-57`)
  centres the camera on the frame on that axis. A unit explores past the frame edge; the next rebuild grows and
  re-centres the frame; next frame `syncCameraFrame` hands the new frame to `clampCamera`: the centre snaps to the new
  frame's centre (or to a clamp edge), the zoom floor drops (the player can suddenly zoom further out), and the minimap
  rescales so the white rectangle jumps and shrinks. A true zoom *increase* happens whenever the frame shrinks:
  hand change in replay/spectate or classic mode switched off (`minimap.cpp:577-579` resets the frame) and load (the
  frame is rebuilt from the current explored box, not the pre-save history).
- Cause: camera bounds depend on fog (presentation state derived from exploration) through a render artefact.
- Expected: the bounds are a function of the map, the top pad and the view size only; fog never moves the camera.

### F2 [major] The frame is read back from the last rendered image, one frame late, and only when a UI exists

`game_input.cpp:162-169` takes the frame from `m_minimapFit`, set at `match_screen.cpp:444` to `&m_minimap.fit()`,
which `render()` updates after input (`match_screen.cpp:743-748`). Before the first rebuild `imageSize == 0`, so the
first frame of a match/load clamps to the whole map (`game_input.cpp:98`) and the second frame to the cropped frame.
- Scenario: a save made at the frame's zoom floor restores fine, but a new mission whose start zoom is below the
  cropped frame's floor (large window) jumps zoom on frame 2; a headless or editor match (`m_ui == nullptr`) has
  different camera bounds than a UI match.
- Expected: camera bounds known at construction and identical with or without UI.

### F3 [major] Mission start camera is the map centre, not the hand's start (Observable deviation, made worse by the target)

`game_input.cpp:91-92` centres on `width/2, height/2`; `!CENTER_SCREEN` is not parsed
(`docs/recon/enemy-ai-recon/code-map.md:76-78`). Today the cropped frame hides this (the clamp pulls the camera into
the explored frame). With the target whole-map frame the camera opens on black unexplored ground in the middle of the
map. Expected (Remake `KM_Game.pas:816`): centre on the hand's `CenterScreen`, zoom `kDefaultZoom`; fallback the map
centre, as Remake's default.

### F4 [minor] Rectangle edge at an exactly fitting axis flickers (candidate for reported bug 1)

`minimap.cpp:199-216`: at the zoom floor the view equals the frame on one axis, but `visibleTiles` is float
(`camera.cpp:204-209`) and `fixed()` rounds (`match_screen.cpp:753-756`), so `x1` lands a few 1/65536 past the frame:
`lastPixel` gives `drawWidth` instead of `drawWidth-1`, `inX(right)` fails and the edge disappears; frames later it
returns. Same for `left` at `-1`. Expected: an edge within half a pixel of the drawn area border is snapped onto it.

### F5 [minor] Top line missing at the top bound (Observable difference)

`camera.cpp:64-66` lets the view top reach `-topPad`; `minimapViewEdges` then omits the top edge (`minimap.cpp:226`).
Remake counts TopPad as map for the N line (`KM_Viewport.pas:295`) and draws it at the minimap's top border.
Scenario: scroll to the top of the map: Remake shows a closed rectangle top, ours an open one. Expected: before
mapping, clamp the rectangle's top to `max(y0, frameTop)` when `y0 >= frameTop - topPad`.

### F6 [minor, uncertain] Reported bug 1 is not produced by `minimapViewEdges` as written

`minimap.cpp:191-234` clips every run to the drawn area on both axes and omits edges outside it; the test at
`tests/game/minimap_test.cpp:180-197` pins one partial case. By code reading no segment can leave
`[offset, offset+draw)`. Mechanisms that make the rectangle disagree with what the player reads as "the minimap
square": (a) with a cropped frame the rectangle is mapped into the frame, so on the axis where the camera sees beyond
the frame (F1) the edges vanish while the map image visibly continues in the panel's mental model; (b) F4 and F5
open the rectangle at the borders; (c) the vertical-flip bug being fixed in parallel: if the UI pass flips the
minimap texture but not the overlay boxes (or the hitboxes), image, rectangle and clicks stop agreeing. The mapping
functions here do not depend on that code path (they work in image pixels; `game_ui.cpp:242-255` converts to
logical px; `widgets.cpp:1386-1389` draws relative to the box), so the flip fix does not need to touch them, but
the by-hand check below must be repeated after it lands. **Check by hand**: on a non-square map, zoom to the floor at
1920x1080 and 4K, scale 100 % and 150 %, screenshot the minimap.

### F7 [minor] Classic mode toggles change the camera bounds mid-match

`match_screen.cpp:742` puts `classic` in the rebuild key; `minimap.cpp:577-582` resets the frame. Toggling in the
settings form changes the zoom floor and the centre (F1). Under the target the frame no longer depends on classic, so
the flag has nothing left to change (see Q2).

### F8 [minor] Two copies of the frame type and the fixed-point conversion

`CameraFrame` (`camera.hpp:48-54`, "x..x+width") and `MinimapFrame` (`minimap.hpp:21-27`, "x..x+width-1") describe
the same tile range with different wording, copied at `game_input.cpp:166-167`. The float->1/65536 conversion exists
twice: `game_input.cpp:358-366` (pointer) and `match_screen.cpp:753-756` (rectangle). Expected: one conversion and one
rectangle type, so draw and input cannot drift.

### F9 [minor] The view can collapse when the window is narrower than the panel

`match_screen.cpp:49-51` + `map_view.hpp:21-24` give a map view of width 0; `minZoom` returns `kMinZoomFloor`
(`camera.cpp:194-196`), so the zoom may fall to 0.01 and, when the window widens again, jumps up to the new floor.
Remake does the same with `fViewportClip` (Observable); acceptable, but the rule must say "an empty view keeps the
camera unchanged" so a minimise or tiny window does not wipe the zoom (`updateLayout` already skips a zero
framebuffer, `match_screen.cpp:671-673`, but not a zero *map view*).

### F10 [minor] Key zoom is not clamped until the end of the step

`camera.cpp:103-112` multiplies freely; `clampCamera` at `:246` repairs it. Harmless today; in the model all zoom
writes go through one `setZoom(zoom, anchor)`.

### F11 [minor] Minimap paint size rounds down, Remake rounds (Observable, 1 px)

`minimap.cpp:146-150` uses integer division; Remake `Round` (`KM_ControlsMinimapView.pas:102,108`). A 1 px band
difference on some aspects. Expected: round to nearest, offset `(size - draw) / 2`.

### Checked, no finding

- Determinism: the camera is `GameInput` state (`camera.hpp:29-46`), never read by `sim`; saved only in the session
  block of the save (`src/content/src/save_file.cpp:157-159,211-213`), not in world state; minimap orders go through
  an integer tile from the fixed-point mapping (`game_input.cpp:372-377`). The minimap reads `sim` only.
- Resize, maximise, UI scale: `updateLayout` runs before input each frame (`match_screen.cpp:321-324,669-680`), and
  every input path ends in `clampCamera` (`camera.cpp:246`, frozen path `game_input.cpp:153`): bounds are recomputed
  the same frame, the centre kept, the zoom raised only below the new floor, as Remake.
- Wheel zoom at the cursor near edges: same result as Remake (pivot, then clamp); the pivot drifts at a bound in both.
- Edge and key scrolling at bounds: clamp each frame, no overshoot accumulation (`camera.cpp:156-168`).
- Click on a band clamps to the drawn area, then to the map (`minimap.cpp:176-189`); click on unexplored ground is
  allowed (Remake allows it too).
- Very small maps / huge windows (view larger than the map on both axes): only when the fit exceeds `kMaxZoom` = 8
  (a map under about 12 tiles at 1080p); `clampAxis` centres both axes. Correct.

## Proposed model (rules stated once)

Assuming Q1 answer A (frame = whole map). Where B is chosen, replace "the map" with "the match frame F" in R1-R3.

- **R1 Bounds.** `CameraBounds { width, height, topPad }` is built from the terrain once per match (and again only when
  terrain heights change). No fog, no minimap, no UI input. `CameraMap.frame`, `workFrame`, `framePad` and
  `syncCameraFrame` are removed.
- **R2 Zoom floor.** `minZoom(bounds, view) = clamp(min(viewW/(40 W), viewH/(40 (H+topPad))), 0.01, 8)`; an empty
  view returns the camera unchanged (no clamp at all).
- **R3 Centre.** Per axis, the view's edges stay in `[0, W]` x `[-topPad, H]`; an axis whose view is larger is
  centred and fixed. One `clampCamera` after every write (input, minimap aim, notice/alert centring, resize, load).
- **R4 Start.** New mission: centre on the local hand's `CenterScreen` (map centre when absent), zoom `kDefaultZoom`.
  Load: the saved centre and zoom. Both then clamped by R2-R3 with the real view on the first frame.
- **R5 Minimap fit.** `MinimapFit` = map aspect in the square image (round to nearest, centred), the frame the whole
  map, fixed for the match; changes only with image size (UI scale/window). Classic mode no longer affects it.
- **R6 One mapping.** `tileToPixel` / `pixelToTile` are the only tile<->image mapping; one `toFixed(float)` helper
  converts both the pointer (logical px -> image px) and the view rectangle (tiles). Image px <-> logical px is the
  one `rasterFactor` division already in `game_ui.cpp`.
- **R7 Rectangle.** From `visibleTiles` (flat, as Remake's clip). Top: clamp `y0` up to 0 when `y0 >= -topPad`
  (pad counts as map, Remake). Then per edge: snap an edge within half a pixel of the drawn border onto it; an edge
  still outside is omitted; every run is clipped to the drawn area. Nothing is ever emitted outside it.
- **R8 Input.** Minimap left press/drag: pixel clamped to the drawn area, mapped by R6, camera centred, R3. Right
  press: same tile, integer. Bands: clamp, no other meaning.
- **R9 Separation.** Camera state never enters `sim`; the image rebuild key drops `classic` from the frame logic.

With R1 and R5 fixed per match, F1, F2, F7 disappear by construction; F3 by R4; F4-F5 by R7; F8 by R6.

## Fix slices

Fit per agent: 150k - 88k fixed - 40k build = ~22k for reading and writing (about 1,800 lines).

| # | Goal | Files (read / write) | Read / write lines |
|---|---|---|---|
| C1 | R1-R3, R5-R7 in `game` (whole-map frame fixed, camera bounds from terrain only, rectangle snap and top pad, one fixed-point helper), tests | read: `camera.hpp` 142, `camera.cpp` 255, `minimap.hpp` 1-100 + 175-223, `minimap.cpp` 1-234 + 553-601, `game_input.cpp` 89-170 + 328-371, `game_input.hpp` 200-261, `match_screen.cpp` 440-447 + 733-760, `camera_test.cpp` 1-150, `minimap_test.cpp` 1-200; write: those files | ~1,350 / ~200 (delete ~120 of frame growth code, `exploredBox` kept only if Q1=B) |
| C2 | R4 start camera: parse `!CENTER_SCREEN` per hand into mission data, `GameInput` start centre; scenario test | read: mission parser `original_map.{hpp,cpp}` command switch (~150), `shell.cpp` 800-830, `game_input.cpp` 89-99; write: parser, map struct, `game_input.cpp`, one scenario/parser test | ~450 / ~80 |
| C3 | Docs: minimap.md Frame and View rectangle sections, ADR-0032 status/consequences, deviations #66 (Polish, owner), remove `minimap.json` margin/minimum and the classic setting if Q2 says so | `docs/design/minimap.md`, `docs/decisions/0032-minimap.md`, `deviations.md:32`, `settings.{hpp,cpp}`, options page row | ~250 / ~60 |

C1 and C2 touch `game_input.cpp` at different lines (constructor vs update path) but must not run in parallel; C2
after C1. C3 is a `doc-writer` task after C1 (ADR status changes only by brief). If Q1=B, C1 grows by saving the frame
in the session block (`save_file.cpp`, save version bump) and needs `opus`; re-measure then.

## Critical tests (pure, no GL)

- `minZoom`: floor = min of both fits with the pad; empty view leaves the camera untouched; tiny map clamps to 8.
- `clampCamera`: edges inside `[0,W] x [-pad,H]`; larger axis centred; idempotent; independent of anything but
  map, pad and view (signature enforces it).
- Resize sequence: shrink then grow the view: centre kept, zoom raised only when below the new floor.
- `minimapViewEdges`: (a) every emitted segment lies inside the drawn area for a sweep of camera positions and zooms
  on square, wide and tall maps (property loop); (b) view exactly equal to the map on X -> left and right edges at
  the border, including inputs a few 1/65536 outside; (c) camera at the top bound -> top edge at the drawn top.
- Mapping: `pixelToTile(tileToPixel(p))` round trip within 1 px; pointer at the drawn corners -> map corners; band
  pixel -> nearest border tile; the same `toFixed` used for pointer and rectangle.
- `fitFrame`: rounding to nearest matches Remake for 3 aspects (e.g. 128x64, 100x250, 160x96).
- Start: `CenterScreen` parsed per hand; absent -> map centre (parser test or scenario).

## Open questions for the owner

1. **What is "fixed from mission start"?** A: the whole map (Remake; exploring only lights up black areas; camera
   bounds = the map; #66's "camera does not betray the map edges" is dropped). B: the explored frame computed at tick
   0, kept for the match; but units that walk out of it cannot be followed by the camera nor seen on the minimap, and
   after a load the tick-0 explored state is gone, so the frame must be saved. **Recommendation: A.**
2. **Classic minimap setting.** With A it changes nothing; remove the checkbox and the `minimapClassic` setting (or keep
   the row for a later own/ally/enemy colour mode). **Recommendation: remove.**
3. **Rectangle top at the top bound.** Remake draws the top line at the minimap border when the view shows the pad
   (F5). **Recommendation: as Remake.**
4. **Start camera.** Parse `!CENTER_SCREEN` and open on it, zoom 1 (Remake). **Recommendation: yes (C2).**
5. **Rectangle snapping.** Remake snaps the rectangle to whole tiles (`Round`); ours is continuous (smoother on a
   zoomed-in minimap). **Recommendation: keep continuous (Internal-quality improvement, same look at 1 px per tile).**
