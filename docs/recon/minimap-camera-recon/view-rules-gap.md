# Dynamic view rules R1-R10 against `main` (read-only gap analysis)

Read on `main` (clean, 9baef11e). Sources: `c1d-details.md`, `c1b-map.md`, ADR-0032, deviations #66 (`deviations.md:32`),
`docs/design/minimap.md`, code. Facts are file:line; "Inference" is marked. Nothing was built or run.

## Current mechanism in one paragraph (verified)

Two coupled rectangles in `GameInput::syncCameraFrame` (`src/game/src/game_input.cpp:164-184`), run every update:
1. the **shown frame** `m_frame` = `nextFrame(...)` (`minimap.cpp:106-147`): explored bounding box (`exploredBox`,
   `minimap.cpp:70-104`) plus margin, minimum `minimumSize`, **widened to the whole map's aspect**, centred, whole
   tiles, never shrinks; it feeds the minimap (`match_screen.cpp:743`) and the zoom floor via `CameraMap::frame`;
2. the **reach frame** `m_reach` = `reachFrame(...)` (`camera.cpp:275-296`): shown frame joined with the previous reach,
   then **widened in whole tiles until the current view fits** (`widenAxis`, `camera.cpp:71-89`); it is
   `CameraMap::bound`, which `clampCamera` clamps the view's edges to (`camera.cpp:91-99`, `243-251`).
   `updateCameraStep` (`game_input.cpp:1121-1131`) = `moveCamera`, then `reachFrame`, then `clampCamera`.
Zoom floor in `clampCamera` is the whole map (`camera.cpp:247-249`); `playerZoom` (`camera.cpp:49-51`) uses the shown
frame's floor. Classic is `GameplaySettings::minimapClassic` (`settings.hpp:60`) forwarded by `shell.cpp:243` to
`GameInput::setMinimapClassic` (`game_input.hpp:137`), used at `game_input.cpp:168`.

## Table

| R | Status | What the code does now | What must change |
|---|--------|------------------------|------------------|
| R1 match rule "dynamic view" | **Missing** (C1c not started) | Still a per-player option: `settings.hpp:60`, `settings.cpp:86,144`, checkbox `options_page.cpp:101-102,176-177`, forward `shell.cpp:243`. Dynamic fog is the model: checkbox `single_map_page.cpp:137-140,329,494`, `menu.cpp:176`, `match_request.hpp:32`, `match_assembly.cpp:107`, `command_line.cpp:194`, `shell.cpp:133`, `application.hpp:51`. Not in the save: `kSaveContainerVersion = 7` (`save_file.hpp:25`), no `classicMinimap` field anywhere in `src/`. Inverted polarity (flag = classic, default cropped); name "dynamic view" needs new text (own texts / `ui_texts.json`, `own_texts.hpp`). | C1c as mapped in `c1b-map.md:102-229`, but flip to positive "dynamic view" (default on), add to `MatchRequest`/`MatchSetup`, session block of the save (container 7 to 8, new `kContainerVersions` row, `save_file_test.cpp:77-80`), restore on load (`shell.cpp:773-786`), remove from settings and options. World version stays 91 (presentation, not sim state; a rule shared by all players that never touches a tick). Open: command line option (map says none). |
| R2 area = map ∩ (explored box + 8) | **Different** | Margin 8 is right (`assets_src/ui/minimap.json:2`). But the area is the box+margin **widened to the map aspect and to `minimumSize` 32 tiles, centred** (`minimap.cpp:129-146`), then the camera bound is further widened to hold the view (`camera.cpp:80-88`). Camera and minimap use the same coupling. Off: whole map (`nextFrame` `wholeMap`, `minimap.cpp:109`) - works for classic. | Split into two rects: camera area = clip(box+8) with no aspect widening (new pure function, replaces `nextFrame` for the camera; keep `exploredBox`); minimap frame derived from it (R8). Spectator/hand >= kMaxPlayers keeps whole map (`game_input.cpp:168`). |
| R3 minimum = view at default zoom | **Different** | Minimum is a data constant `minimumSize` 32 tiles (`minimap.json:3`, `minimap.cpp:55-58`), independent of window/zoom. Camera zoom floor is the whole map (`camera.cpp:247-249`), so the game never forces zoom in on the camera only because the bound grows to hold the view (`widenAxis`). | Area minimum = visible tiles at `kDefaultZoom` (`camera.hpp:15`) for the current view size, clipped to the map, applied around the explored box. Depends on window size (see R10: area must grow on resize, never shrink). `minimumSize` data field becomes unused for the camera (maybe keep for the minimap or remove). |
| R4 area only grows | **Done** | Shown frame never shrinks (`nextFrame` unions with `current`, `minimap.cpp:135-140`); `m_reach` never shrinks (`camera.cpp:282-287`); both reset only on whole/cropped change (`game_input.cpp:169-173`). After a load the frame restarts from the explored plane (not saved; `c1b-map.md:63`), so it can be smaller than before the save (Inference: explored never shrinks, but the min-size part of R3 depends on the window, so a loaded game may differ slightly). | Keep the "grow-only" `std::optional` state; recompute from explored plane on load is acceptable (area is a function of explored + view minimum). |
| R5 four edges, block never push | **Different** | `clampAxis` (`camera.cpp:55-58`) clamps the **centre** to `[low+half, high-half]`; if the view is larger than the bound it centres on it (pushes the camera). The bound itself is widened to hold the view (`widenAxis`), so an edge outside the bound is never kept outside: the bound moves out to it instead. Result: "area" is not a fixed rule; a camera outside the area enlarges the area. | Replace centre clamp by per-edge rule: for each of 4 edges, moving outward past the boundary is blocked (edge stays), an edge already outside may only move inward; no pushing and no centring. Applies to pan, drag, minimap click (`centreCamera`, `game_input.cpp:343-347`; scroll-to-unit `:646-648`; ctor `:98`), edge scroll, wheel. Drop `widenAxis`/`reachFrame` as the bound-growing mechanism. Needs 4-edge (not centre) camera helper, tested as pure property tests in `tests/game/camera_test.cpp`. |
| R6 zoom-out toward free side, stop when both axes maxed | **Different** | Wheel zoom keeps the point under the pointer fixed (`zoomAround`, `camera.cpp:102-111`), key zoom around the view centre (`camera.cpp:136-145`); both then rely on the clamp (centre) and the widened bound. Zoom-out is limited by `playerZoom` to the shown frame's floor and `clampCamera` to the whole map's floor; the bound widens to follow, so the view can grow past the explored area up to the whole map (frame and bound grow with it). | New zoom rule: after a zoom-out, edges resting on the boundary stay, the free side grows; stop when edges rest on boundaries on both axes (or at the zoom range `kMinZoomFloor`..`kMaxZoom`, `camera.hpp:16-17`). `zoomAround` anchor semantics (pointer/centre) must be reconciled with "edge on boundary stays" (decision: pointer-anchored zoom first, then edge correction? owner to confirm). One axis maxed still allows zoom-out until the other is maxed (per-axis edge blocking). Also `minZoom` (`camera.cpp:226-235`) must be rebuilt around the area. |
| R7 exploring never moves/zooms camera | **Done (by a different mechanism)** | Reach frame holds the view, so a growing frame moves nothing (`c1d-details.md:4-10`; test in `minimap_test.cpp`, `camera_test.cpp`). | With R5 the property holds by construction (boundaries only move outward); keep the explore tests, rewrite them for the new rule. |
| R8 minimap = area expanded to full map aspect, inside map | **Partial** | Frame is already map-aspect, in-map, centred (`matchAspect`, `minimap.cpp:36-52,141-146`); bands transparent, plank shows (`clearBands`, `minimap.cpp:562-572`, `fitFrame` `:153-165`); a tall map is a tall rectangle in a square image. But the frame = camera bound base and includes the 32-tile minimum, and the area is expanded in the same step. | Derive the minimap frame from the new camera area by expansion to map aspect (keep `matchAspect` + `centreAxis`; the expansion must keep containing the area and stay inside the map). Because the camera area has no aspect, `nextFrame` takes the camera area as its input instead of the explored box; the frame's grow-only rule can stay. |
| R9 white rectangle read-only, clipped; click goes through R5 | **Done / Partial** | `minimapViewEdges` clips (clamps corners) to the drawn area, always closed (`minimap.cpp:204-243`); computed from `visibleTiles` and set per frame (`match_screen.cpp:754-756`); it changes nothing. Click: `minimapAimTile` (`minimap.cpp:189-202`) then `centreCamera` -> `clampCamera` (centre clamp). | Rectangle: nothing (re-check after R2/R8 since the view may now exceed the frame by more). Click: route through the new edge rule (R5), same function as pan. A band click (outside the drawn area) already clamps to it. |
| R10 edge cases | **Partial** | Start camera: ctor builds `cameraMap` without frame (`game_input.cpp:89-99`), so the first clamp is against the whole map; the first `syncCameraFrame` then creates the bound holding the view, so a start/loaded camera outside the explored area is kept and the area expands to it (`camera.cpp:80-88`). `!CENTER_SCREEN`: map centre (`game_input.cpp:91-92`); with `CENTER_SCREEN`: tile centre at default zoom (`shell.cpp:838-842`); loaded: saved centre and zoom (`shell.cpp:843-849`, `save_file.cpp:211`). Resize: `syncCameraFrame` takes the view each update, `reachFrame` widens on a larger window; UI-scale change re-keys the minimap image via `imageSize` (`match_screen.cpp:742`). | Under R5 an out-of-area start camera simply stays and may only move inward (needs no code beyond R5, but check the minimum area R3 contains the start view at default zoom when `CENTER_SCREEN` is used: area minimum is centred on the explored box, not on the camera). Resize: area minimum (R3) grows with the window; never shrinks (R4); a shrinking window must not move edges outward. Loaded camera outside area: stays (R5). Decide whether a camera far outside (e.g. old save) is fine; it is by R5. |

## Code sites a change would touch (lines estimated from the files read)

| Site | Change | ~Lines |
|------|--------|-------|
| `src/game/src/camera.cpp` + `camera.hpp` | Replace centre clamp, `widenAxis`, `reachFrame`, `boundFrame`, `minZoom`, zoom clamp with the 4-edge area rule; `CameraMap` gets an `area` instead of `frame`+`bound`; zoom-out edge rule | 120 removed, 150 added |
| `src/game/src/game_input.cpp` + `.hpp` | `syncCameraFrame`, `updateCameraStep`, ctor, `centreCamera`, scroll-to-unit; drop `m_reach`; `setMinimapClassic` becomes a match value | 60 |
| `src/game/src/minimap.cpp` + `.hpp` | `nextFrame` takes the camera area; minimum from view; keep `exploredBox`, fit, edges | 70 |
| `src/game/src/match_screen.*`, `shell.cpp`, `application.hpp`, `command_line.cpp` | Flag from setup/save instead of settings; key | 30 |
| Menu (`single_map_page.*`, `menu.cpp`, `options_page.*`), `own_texts.hpp`, `ui_texts.json` | Checkbox "dynamic view" next to dynamic fog; removed from options | 50 |
| `content`: `match_request.hpp`, `match_assembly.*`, `save_file.*` | Request, setup, session field, container 7 to 8 | 25 |
| `data/settings.*`, `minimap_settings.hpp`, `assets_src/ui/minimap.json` | Remove `minimapClassic`; `minimumSize` unused or reinterpreted | 15 |
| Tests: `tests/game/camera_test.cpp`, `minimap_test.cpp`, `tests/content/save_file_test.cpp`, `tests/data/settings_test.cpp` | Rewrite edge/zoom/explore properties; save round trip; settings obsolete key | 250 |
| Docs: `minimap.md`, ADR-0032, deviations #66, status | New rules | 100 |

Total roughly 700-800 lines, of which a camera rewrite plus tests are the heavy part. Inference for slicing: three slices
along seams that leave `main` green: (S-A) R1 match rule (this is C1c, a save slice, `opus`), (S-B) camera area and edge
rules R2-R7, R10 (camera + game_input + tests, ~400 lines, `opus` or heavy `sonnet`), (S-C) minimap frame from the area
R8/R9 and docs (~150). S-B is the risk: zoom/edge semantics need owner confirmation first (see questions).

## How C1c and C3 in `docs/status.md:54-55` relate

- **C1c** ("classic minimap as match rule", 330/80): matches R1 in structure and is **not started** (no code). It is
  fully mapped in `c1b-map.md:102-229`. It must be **re-specified** before queuing: the name becomes "dynamic view",
  polarity flips (on = cropped), and its settings/options removal stays. Its relation to R2-R7 is none technically; it
  could be implemented first as written (only polarity and the label change). The `c1b-map.md` size (80 write lines)
  stays valid.
- **C3** (docs: ADR-0032, minimap.md, deviations #66 to the state after C1d): is **superseded in part**: C1d's
  "reach frame holds the view" is replaced by R5, and "frame = explored rect + margin widened to aspect" by R2/R8.
  Writing it now would document a mechanism that R2-R7 remove. Recommendation: move C3 after S-B/S-C and rewrite
  its text to the dynamic-view rules; ADR-0032 line "classic mode shows the whole map" and `minimapClassic` setting
  (`0032-minimap.md:41`) become wrong after R1.

## Questions for the owner (with recommendation)

1. Zoom anchor under R6: keep zoom anchored at the pointer (wheel) with the edge correction applied afterwards, or
   anchor at the nearest resting edge first? Recommendation: pointer-anchored, then edge rule (keeps today's feel).
2. R3 and load: area minimum depends on window size, so saved frames are not stable across resolutions. Recommendation:
   do not save the area; recompute from the explored plane and the current window at load.
3. Command-line / scenario matches: dynamic view default on, no option (as in the C1c map).
4. R5 consequence: a camera outside the area (loaded, start) stays and can only move inward; a later window shrink
   never moves it. Confirm that no snap-back is wanted.
