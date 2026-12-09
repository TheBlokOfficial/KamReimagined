# C4 map: camera area, edge rule, zoom, minimap frame (read-only mapping on main a5ce7718)

Spec: ADR-0037 (`docs/decisions/0037-dynamic-view.md:15-34`) and rows R2-R10 of `view-rules-gap.md:25-33`. Settled by the
brief: zoom anchored at the pointer, then the edge rule; area not saved, recomputed on load; a start/loaded camera outside
the area stays and moves only inward; the on/off flag is still `m_minimapClassic` (C1c later). Nothing built or run.

## 1. Spec rows (what each must do)

| R | Rule (ADR-0037) | Site now |
|---|---|---|
| R2 | area = map ∩ (explored box + 8), no aspect | `nextFrame` `minimap.cpp:106-147` widens to map aspect + `minimumSize` |
| R3 | minimum = view at `kDefaultZoom` for the current window, clipped to map | `minimap.cpp:55-58`, `:117`, `:142` (`minimumSize` 32) |
| R4 | area only grows | `nextFrame` union with `current`; `m_reach` `camera.cpp:282-287` |
| R5 | 4 edges blocked outward, never pushed or centred; edge already outside moves only inward | `clampAxis` `camera.cpp:55-58` centre clamp; `widenAxis` `:71-89` |
| R6 | zoom at pointer, then edges; zoom-out keeps resting edges, grows free side; stop when both axes rest or at zoom limits | `zoomAround` `:102-111`, `playerZoom` `:49-51`, `minZoom` `:226-235`, `clampCamera` `:243-251` |
| R7 | exploring never moves/zooms the camera | holds by construction once area only grows outward |
| R8 | minimap frame = area widened to map aspect, whole tiles, in map, never shrinks | `nextFrame` (input becomes the area) |
| R9 | white rectangle read-only/clipped; click via edge rule | `minimapViewEdges` `minimap.cpp:204-243` (no change); click `game_input.cpp:381-384` -> `centreCamera` |
| R10 | start/loaded outside area stays; window resize grows area, never moves edges outward | ctor `game_input.cpp:89-99`; `shell.cpp:838-849` |

## 2. Code sites, verbatim

### 2.1 Camera types, `src/game/include/kr/game/camera.hpp`
`:48-68` (CameraFrame and CameraMap, to be reshaped: `frame`+`bound` -> one `area`):
```cpp
struct CameraFrame { std::int32_t x = 0; y = 0; width = 0; height = 0; friend bool operator==(...) = default; };
struct CameraMap {
    std::int32_t width = 0; // tiles
    std::int32_t height = 0;
    float topPad = kTopPadExtra; // tiles above row 0 that may be shown (cameraTopPad)
    CameraFrame frame = {};      // zero size: the whole map
    CameraFrame bound = {};      // zero size: the frame
};
```
Other declarations to rewrite with their comments: `minZoom` `:76-80`, `clampCamera` `:82-87`, `reachFrame` `:89-97`,
`moveCamera` `:146-150` ("without clampCamera, so the caller can widen the bounds"), `updateCamera` `:152-164`.
Constants kept: `kDefaultZoom` `:15`, `kMinZoomFloor` `:16`, `kMaxZoom` `:17`, `kTopPadExtra` `:19`.

### 2.2 Clamp, bound, zoom, `src/game/src/camera.cpp`
Centre clamp and bound growth, `:34-99` (all of `workFrame`, `framePad`, `playerZoom`, `clampAxis`, `boundFrame`,
`widenAxis`, `clampCentre` is replaced):
```cpp
void clampAxis(float& centre, float half, float low, float high) noexcept {
    centre = low + half > high - half ? (low + high) * 0.5F : std::clamp(centre, low + half, high - half);
}
...
void clampCentre(Camera& camera, const CameraMap& map, render::Viewport view) noexcept {
    const CameraFrame frame = boundFrame(map);
    const float pixels = camera.pixelsPerTile();
    clampAxis(camera.centreX, static_cast<float>(view.width) * 0.5F / pixels, static_cast<float>(frame.x), static_cast<float>(frame.x + frame.width));
    clampAxis(camera.centreY, static_cast<float>(view.height) * 0.5F / pixels, static_cast<float>(frame.y) - framePad(frame, map), static_cast<float>(frame.y + frame.height));
}
```
The pad above row 0 counts only where the area reaches `y == 0` (`framePad` `:43-45`): keep that.

Zoom, `:100-134`: `zoomAround(camera, zoom, anchor, view)` keeps the point under the anchor fixed (keep it; the edge rule runs after);
`applyWheelZoom` `:122-123`: `const float zoom = playerZoom(camera.zoom * wheelZoomFactor(notches, scrollSpeed), camera.zoom, map, view);`
then `zoomAround` at centre (`wheelAtCentre`, minimap wheel) or pointer. `applyKeyZoom` `:136-145` sets `camera.zoom = playerZoom(...)`
with no re-anchoring (the view centre is already fixed). Backspace `:300-302`: `camera.zoom = playerZoom(kDefaultZoom, camera.zoom, map, view);`.

`minZoom` `:226-235` (frame-based floor), `clampCamera` `:243-251`:
```cpp
// The whole map's floor, not the frame's: a frame that changes with the fog must never zoom the view.
const CameraMap wholeMap{map.width, map.height, map.topPad};
camera.zoom = std::clamp(camera.zoom, minZoom(wholeMap, view), kMaxZoom);
clampCentre(camera, map, view);
```
`reachFrame` `:275-296` (removed). Pipeline `:298-318`: `moveCamera` (zoom, drag, scroll) then `updateCamera` = `moveCamera` + `clampCamera`.
Pan/drag/edge-scroll write `centreX/centreY` directly (`:163-164`, `:199-200`); the edge rule must run after them, per update.

### 2.3 `src/game/src/game_input.cpp` and `.hpp`
Ctor `:89-99` (start/load camera, clamped against the whole map because `m_cameraMap` has no area yet):
```cpp
: m_options(options), m_cameraMap(cameraMap(terrain)) {
    m_camera.centreX = static_cast<float>(terrain.width) * 0.5F; ...
    if (options.startCamera) { m_camera.centreX = ...; m_camera.zoom = options.startCamera->zoom; }
    clampCamera(m_camera, m_cameraMap, map.size);
```
`onTerrainHeightChanged` `:156-162` copies `frame` and `bound` across a `cameraMap(terrain)` rebuild (topPad changes).
`syncCameraFrame` `:164-184` (rewrite): `whole = m_minimapClassic || hand >= sim::kMaxPlayers`; resets `m_frame`/`m_reach` when `whole` changes;
`box = whole ? ExploredBox{} : exploredBox(world.fog().exploredBits(hand), width, height)`; `m_frame = nextFrame(m_frame, box, width, height, m_frameSettings, whole)`;
`m_cameraMap.frame = {...}`; `m_reach = reachFrame(m_reach, m_camera, m_cameraMap, view); m_cameraMap.bound = *m_reach;`.
Called first in `update` `:104` (also while frozen). `updateCameraStep` `:1121-1131`:
```cpp
moveCamera(m_camera, input, std::min(seconds, kMaxCameraStepSeconds), m_cameraMap, map.size, placement, m_options.scrollSpeed);
// Widened to a zoom-out before the clamp, so the clamp never centres a view larger than the bound.
m_reach = reachFrame(m_reach, m_camera, m_cameraMap, map.size);
m_cameraMap.bound = *m_reach;
clampCamera(m_camera, m_cameraMap, map.size);
```
Direct moves that call `clampCamera` through `centreCamera` `:343-347` (also used by `:340` stats house, `:456` entrance,
`match_screen.cpp:278,382`) and scroll-to-unit `:646-648` (own `clampCamera`). Minimap click `:370-384`:
`minimapAimTile(*m_minimapFit, {...}, m_cameraMap.width, m_cameraMap.height)` then `centreCamera(tile.x / kOne, tile.y / kOne, map)`;
the order click `:385-` uses the same tile but does not touch the camera.
Header `game_input.hpp:134-143` (`setMinimapFrameSettings`, `setMinimapClassic`, `minimapFrame()` = `m_frame.value_or(whole map)`) and
members `:248-256` (`m_frameSettings`, `m_minimapClassic`, `m_frameWhole`, `m_frame`, `m_reach`; `m_reach` goes).
Note: `centreCamera` is a camera jump; under R5 the jump must go per edge (a jump target whose view crosses the boundary: edges blocked,
so the view is shifted only as far as the area allows, never pushed outward).

### 2.4 Minimap frame, `src/game/src/minimap.cpp` / `minimap.hpp`
`:16-66` helpers (`wholeMapFrame`, `centreAxis`, `ceilDiv`, `matchAspect`, `extent` using `minimumSize`, `containsWithMargin` using `settings.margin`),
`:106-147` `nextFrame(current, box, mapWidth, mapHeight, settings, wholeMap)`; excerpt of the part that changes (`:112-146`): empty box returns
`current` or the min-size frame; otherwise `x0 = box.x0 - margin` etc. unioned with `current`, then
`matchAspect(extent(x0, x1, settings), extent(y0, y1, settings), ...)` and `centreAxis`. Header comment `minimap.hpp:43-52`
(mentions `reachFrame`). Keep unchanged: `exploredBox` `:70-104`, `fitFrame` `:153-165`, `pixelToTile/tileToPixel` `:167-187`,
`minimapAimTile` `:189-202`, `minimapViewEdges` `:204-243`, `MinimapFit` `minimap.hpp:68-81`. Consumer `match_screen.cpp:743`:
`.frame = m_input.minimapFrame()`; rectangle `:753-756` unchanged.

### 2.5 Data
`assets_src/ui/minimap.json` (`margin` 8, `minimumSize` 32), `src/data/include/kr/data/minimap_settings.hpp:20-28`,
`src/data/src/minimap_settings.cpp:72-74` (key list + range 1..1024 for `minimumSize`). Margin stays. `minimumSize` is read only
by `nextFrame` (`minimap.cpp:57,117`) and tests; after R8 the minimap frame needs no minimum, so removing it touches the parser,
the json and `minimap_test.cpp:39,503-521` (parser test). Optional; may stay in the later half.

### 2.6 Start and load, `src/game/src/shell.cpp:832-850`
`inputOptions.startCamera` set from `startTile` (tile centre, default zoom, `:838-842`) or from the save (`restored->camera`, `:847-849`).
Nothing saved to change (area not saved). Classic flag forward `shell.cpp:243` unchanged (C1c).

### 2.7 Resize
No resize hook exists: `syncCameraFrame(world, map.size)` and `updateCameraStep` receive the view each update (`game_input.cpp:104,1124-1125`),
so the area minimum (R3) is recomputed from `map.size` each update; "grow only" needs state `std::optional<CameraFrame> m_area`.
Minimap image re-key on UI scale/window is `match_screen.cpp:736-743` (`MinimapRebuildKey`), unchanged.

## 3. Tests asserting old behaviour (must change or go)

`tests/game/camera_test.cpp` (352 lines read): all `kMap64/kMap128` clamps assume centre clamp and a zoom floor at the whole map.
| Lines | Test | Fate |
|---|---|---|
| 70-86 | `minZoom` fits the view / clamp floor | rewrite around the area (or keep `minZoom` for whole map only) |
| 99-108 | clamp keeps edges on map + top pad (`centreX == 8`, `centreY == 5.25`) | rewrite as per-edge: still true for whole-map area |
| 110-124 | zoom floor centres the axis with room to spare (`low.centreX == 64`) | wrong under R5 (no centring/pushing); rewrite |
| 126-163 | property test, "else centre on the middle", idempotence | rewrite: edge blocking property + idempotence |
| 165-172 | empty view leaves camera unchanged | keep |
| 174-191 | window shrunk/grown, floor raises zoom only below floor | rewrite: zoom no longer raised by a floor, edges never moved outward |
| 193-204 | frame bounds the centre; classic = whole map | rewrite as area vs whole map |
| 206-231 | growing frame through `reachFrame` | delete (reachFrame gone); replaced by area-grow property |
| 233-251 | frame smaller than view keeps zoom | rewrite |
| 253-352 | wheel factor, pointer anchor, `[minZoom, 8]`, fractional, focus, PageDown/Up, Backspace, `outside` camera `centreX == 8` (`:348-351`) | `:285-295` (floor `minZoom(kMap128,...)`) and `:348-351` (pushes an outside camera in) change; the rest keep if whole-map area defaults hold |
Pan/edge/drag tests `:354-` are not asserting a bound beyond kMap128; they use `updateCamera(..., kMap128, ...)` and keep if a zero area means the whole map.

`tests/game/minimap_test.cpp` (686 lines): `nextFrame` cases `:100-177`, `:673-685` (frame rule with `minimumSize`, aspect,
margin whole; change when `nextFrame` takes the area), `minimapViewEdges ... while the frame grows` `:245-266` (uses `nextFrame`),
the `ExploreRun` harness `:532-578` (calls `reachFrame`, `.bound`, `.frame`) and its three tests `:582-653` (exploring never moves camera; zoom-out then explore)
and classic `:655-671` (`reach == whole map`) - rewrite onto the area function. `fitFrame/pixelToTile/minimapAimTile/viewEdges`
`:179-243, 268-388` do not use the camera rule and stay. Settings parser `:501-530` changes only if `minimumSize` is removed.
Other test files: `game_input_test.cpp` (4 hits for `GameInput`, none for camera bound), `group_march_spec_test.cpp` and `rxx_reader_test.cpp` unaffected (no match for `reachFrame|bound|clampCamera|minZoom`).
`tests/CMakeLists.txt` only needs a change if a new test file is added.

## 4. Test kinds (CLAUDE.md "Tests")
- Camera and minimap frame are UI/presentation, not sim; a scenario file (ADR-0017) cannot express them (no camera vocabulary, nothing the sim sees).
  So the critical kind is a **unit test on the pure functions** in `tests/game/camera_test.cpp` (edge rule properties: outward blocked, inward free, no push,
  outside start stays, idempotent, area grows only, zoom-out stops when both axes rest, window grow never moves edges) and in `minimap_test.cpp`
  (frame from area: map aspect, contains area, in map, never shrinks).
- Determinism/save: no sim state or save field changes (area recomputed on load), so no determinism or save round-trip test. One critical
  property is "explore never moves/zooms the camera" (R7); keep it as the rewritten `ExploreRun` test.
- Not to add: constants, per-widget pixel tests, restatement of the algorithm.

## 5. Size (read/write)
Read beyond the excerpts: `camera.cpp` ~320, `camera.hpp` 166, `game_input.cpp` ~150 (ranges above plus click block), `game_input.hpp` ~25,
`minimap.cpp` ~220, `minimap.hpp` ~80, `camera_test.cpp` 352, `minimap_test.cpp` ~330 of the camera/frame parts, ADR + gap ~120: about **1750 lines**.
Write: camera.cpp/hpp ~150 added, ~130 removed; game_input ~50; minimap ~60; tests ~250 (camera ~160, minimap ~90); data (optional) ~15: about **520 added**
(plus ~250 deleted). Row size: **1750/520** (status row currently `~?/400`).

Fit: 150k with ~88k fixed and ~40k build leaves ~22k for lines; 1750 read lines (about 28k tokens) plus 520 written (about 9k) does not fit.
Proposal: split on a seam that keeps main green.

### Split
- **C4a, camera: area rule R2-R7, R10 and zoom.** New pure `cameraArea(previous, box, map, view)` in camera (area = clip(box+8), minimum = view at
  default zoom, grow-only, whole map when off/spectator), `CameraMap` gets `area`, per-edge clamp, zoom-out edge correction, remove `reachFrame`/`widenAxis`/`bound`,
  rewrite `syncCameraFrame`/`updateCameraStep`/ctor/`onTerrainHeightChanged`, and the camera tests plus the `ExploreRun` tests. The minimap frame keeps coming from the old
  `nextFrame` (own `m_frame`, still feeding only the minimap and no longer the camera); this is green because `nextFrame` and its tests are independent of the camera once `reachFrame`
  is gone (the explore test harness in `minimap_test.cpp:532-578` moves to the new area). Click goes through the edge rule automatically (`centreCamera`). Read ~1100, write ~340. Agent opus; budget fits only tightly.
- **C4b, minimap frame R8/R9:** `nextFrame` takes the camera area (not the explored box), drops `minimumSize` and the min-frame branch, remove the data field if wanted, tests for frame-from-area.
  Read ~600, write ~180. Sonnet is enough.
Alternative single-slice option: none; C4a alone is the heaviest piece, so if it still overruns, move the zoom-out rule (R6) to a C4a2 on top of the edge rule (the edge rule with a plain `playerZoom` clamp keeps main green).

## 6. Ambiguities in the rules
1. **Zoom floor.** ADR-0037 says zoom-out stops "when both axes rest on the boundary"; if the area is smaller than the view at the current size (window larger than the area) both axes can never rest, so the floor must be defined (for example zoom stops when the view equals the area on an axis, or the area minimum guarantees the view fits at default zoom only). Zoom-out from a view larger than the area (start outside) must either be blocked or only inward edges move: unspecified.
2. **Pointer anchor vs resting edge.** "Anchored at pointer, then the edge rule": if the anchored zoom-out pushes an edge outside the area, does the edge rule pull it back (shifting the pointer point) or does it only block outward edges at their old position? R6 text says "edges resting on the boundary stay, free side grows"; the combined result for an edge resting and the other not should be tested explicitly. Confirm that after the anchored zoom, an edge that moved outward is moved back to the boundary and the opposite edge is NOT then pulled in (view grows toward the free side).
3. **Area minimum vs `kMaxZoom` and zoom.** R3 says "view at default zoom"; if the player is zoomed out (view larger than the area) is the area minimum computed at `kDefaultZoom` (zoom-independent, as written) or at the current zoom? As written: default zoom; the area never grows by zooming out. Confirm.
4. **Where the minimum area sits.** The minimum is "around the explored box"; with an off-centre box near a map edge, clipping to the map changes the size. The gap analysis (R10) already notes a `CENTER_SCREEN` start camera can lie outside it; unspecified if the minimum is centred on the box, on the camera, or grown on the free side only.
5. **Top pad.** The pad above row 0 counts only when the area reaches y = 0; the ADR does not mention it. Assumed kept (as `framePad`); confirm. `onTerrainHeightChanged` can raise `topPad` while an edge rests at it (edge then sits inside, fine).
6. **`centreCamera` jumps** (minimap click, alerts, scroll-to-unit, house centre): "per-edge blocked" for a jump that moves both edges of an axis: each edge clamped separately shifts the view rather than centring; since the view is wider than the area on an axis this can leave it stranded: define the jump as moving the view toward the target by the largest displacement that does not push an in-area edge out, i.e. one clamp per axis on the shift.
7. **Grow-only state and load.** After a load the area is recomputed from explored + current window, so the first area after load can be smaller than the one before the save; with R5 the camera may then sit outside it (kept). Fine, but means "area only grows" holds per session, not across save.
8. **Spectator/hand >= kMaxPlayers and classic switch:** area resets when the flag toggles (existing `m_frameWhole` logic); the whole-map case needs `area` = map (zero-size area meaning whole map would do).
9. **`minimumSize` data field:** ADR leaves open whether it stays; recommendation: remove it in C4b with the parser and its test.
