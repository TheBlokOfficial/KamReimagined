# C1b mapping: minimap explored-area crop comes back

Slice C1b, mapped on top of C1 (commit 7605b71c, merged 5e735c53). Camera bounds stay terrain-only.
Removed code is read from the pre-C1 worktree `D:\Projekty\KamReimagined\.claude\worktrees\agent-aec9a183744afe764`
(a checkout at the commit before C1; `git show <pre-C1>:path` gives the same text). No `git show` was run here:
the shell tool was not available to this mapper, so the removed code is taken from that worktree's files.

## Spec rows

| # | Row |
|---|-----|
| S1 | Default mode: minimap shows the explored box (bounding box of the hand's explored tiles plus `margin`, at least `minimumSize`, widened to the whole map's aspect, whole tiles, inside the map). Frame changes only when the box leaves it; growth never shrinks (Remake-free owner rule, docs/design/minimap.md:13-24). |
| S2 | Drawn area stays the whole map's aspect, fixed per match, centred in the image; the frame is stretched to it (rounding under a tile). Bands transparent. (C1 `fitFrame` rounding kept.) |
| S3 | Classic mode and spectator / hand >= kMaxPlayers: whole-map frame. Classic toggle and hand change reset the frame (otherwise a whole-map frame would never shrink back). |
| S4 | White view rectangle: mapped through the frame (`tileToPixel`), clipped to the drawn area, always closed (C1 corner clamp kept). |
| S5 | Click/drag on the image: `minimapAimTile` through the same frame mapping (band press clamps to drawn area first, then to the map). |
| S6 | Frame growth never changes the camera: `CameraMap` has no frame (camera.hpp:51-55). |
| S7 | Frame is not saved: game-layer cache, not sim state (see Save/load). |
| S8 | `MinimapRebuildKey` gets `classic` back, so a live toggle triggers a rebuild. |

## Current code to change

- `src/game/src/minimap.hpp:20-57`: `toMinimapFixed` comment (30-32) stays; `MinimapFit` (34-45) has no frame; `fitFrame` decl (46) takes no frame; `pixelToTile/tileToPixel` comments (48-50) say "whole map"; `minimapAimTile` comment (54-55). Restore the frame member and comments.
- `src/game/src/minimap.hpp:152-162` `MinimapRebuildKey`: add `bool classic = false;` (absent now).
- `src/game/src/minimap.hpp:185-191` `Minimap` private members: add `std::optional<MinimapFrame> m_frame;`.
- `src/game/src/minimap.cpp:1-12` includes: add `<bit>` (old `exploredBox` uses `countr_zero`/`bit_width`).
- `src/game/src/minimap.cpp:27-39` `fitFrame(imageSize, mapW, mapH)`: becomes `fitFrame(frame, imageSize, mapW, mapH)`, stores `fit.frame`, keeps C1 rounding and whole-map draw size (`side = max(mapW, mapH)`).
- `src/game/src/minimap.cpp:41-57` `pixelToTile/tileToPixel`: map drawn area to the frame (old formulas, see below).
- `src/game/src/minimap.cpp:453-472` `Minimap::rebuild`: frame reset on hand or classic change; `wholeFrame = key.classic || unfiltered`; box scan; `nextFrame`; `fitFrame(*m_frame, ...)`.
- `src/game/src/match_screen.cpp:735-741` key: add `.classic = m_minimapClassic`.
- `src/game/src/match_screen.hpp:97-99`: comment says "stored only, no effect": rewrite (one comment, the classic flag now picks the whole map).
- `src/game/src/game_input.cpp:343-363`: NO change. The pointer already calls `minimapAimTile(*m_minimapFit, ...)`, which maps through the fit's frame once `pixelToTile` does.
- `tests/game/minimap_test.cpp:49-70` fitFrame cases (add frame argument), `:71-90` pixelToTile/tileToPixel, `:91-110` minimapAimTile, `:111-168` minimapViewEdges (use a frame in the fit; keep closed-rectangle checks, `checkClosedInside` at 31-45).

## Removed code to restore (pre-C1 worktree)

- `...\agent-aec9a183744afe764\src\game\src\minimap.hpp:20-41`: `MinimapFrame`, `ExploredBox`, `exploredBox` decl.
- same file `:43-50`: `nextFrame` decl and doc.
- same file `:62-75`: `MinimapFit` with `MinimapFrame frame` and `fitFrame(frame, ...)` decl.
- same file `:187`: `bool classic = false;` in the key. `:216`: `m_frame`.
- `...\minimap.cpp:14-24` (namespace helpers: `clampTo`, `wholeMapFrame`), `:26-34` (`centreAxis`, `ceilDiv`), `:36-52` (`matchAspect`), `:54-58` (`extent`), `:59-62` (`contains`).
- `...\minimap.cpp:66-99` `exploredBox` (bit scan with early exit per row).
- `...\minimap.cpp:101-139` `nextFrame`. Logic: wholeMap -> whole frame; empty box -> keep current or minimum frame centred; box inside current -> keep; else box + margin, union with current, `matchAspect`, `centreAxis`.
- `...\minimap.cpp:141-152` `fitFrame(frame, ...)`: old used `imageSize * mapW / side` (integer division); C1 changed it to rounding (F11): keep C1's rounding.
- `...\minimap.cpp:154-174` old `pixelToTile`/`tileToPixel` against `fit.frame`:
  `pixelToTile`: `frame.x<<16 + (pixel.x - offsetX<<16) * frame.width / drawWidth` (y likewise);
  `tileToPixel`: `offsetX<<16 + (tile.x - frame.x<<16) * drawWidth / frame.width` (y likewise). Keep the `max(…,1)` guards.
- `...\minimap.cpp:565-603` rebuild: lines 577-579 reset rule; 582-586 `wholeFrame`, `box`, `nextFrame`.
- Tests: `...\tests\game\minimap_test.cpp:15-31` helpers `box`, `plane` (bit plane builder), `kSettings` (margin 4, minimum 32);
  `:33-44` exploredBox; `:46-64` nextFrame margin/minimum/clamp; `:66-80` grows only when box leaves, never shrinks;
  `:82-86` whole map; `:88-91` no explored tile; `:93-122` aspect kept, in map, never shrinks (200 x 120 sequence).

## Critical tests (pure, `tests/game/minimap_test.cpp`)

1. **Frame growth**: restore old `:33-122` as they are (exploredBox bounding box across byte borders; margin and minimum; grows only when box leaves; never shrinks; whole map on full explore or classic; aspect kept within a tile and inside the map over a growing sequence).
2. **Rectangle clipped to the frame**: for a frame F inside the map and views (a) inside F, (b) larger than F, (c) partly outside F, (d) fully outside F: every emitted pixel lies inside the drawn area (= frame pixels); four edges when the view overlaps; no edges when it does not. Reuse `checkClosedInside`.
3. **Click mapping through the frame**: `minimapAimTile` maps the drawn corners to frame corners (`frame.x`, `frame.x + frame.width`); a band press clamps to the drawn area, then to the map.
4. **Camera bounds unchanged by frame growth**: structural. `CameraMap` (camera.hpp:51-55) has no frame and `cameraMap()` takes only terrain, so a test would be tautological. Recommend no new test; the C1 property loop in `tests/game/camera_test.cpp` (clampCamera bounds, idempotence) covers it. Owner or orchestrator may decide otherwise.
5. Not unit-tested (needs a World): frame reset on hand/classic change and the `Minimap::rebuild` path. Option: a scenario in `tests/data/scenarios/` if the vocabulary can express an explored-box check; otherwise by hand in the owner check.

## Save and load, hand change

- **Save/load**: the frame is NOT saved, and was not saved before C1. `Minimap` lives in the game layer; `src/` has no save or sim reference to it (grep for `minimap|Minimap` under `src/` lists only game, ui, data, render, menu, app). `MatchScreen` owns `m_minimap` (match_screen.cpp:152), so a loaded match starts with no frame and the first rebuild derives it from the explored plane. Inference: after load the frame can be smaller than in a continuous run (it never shrinks in-session). Not sim state, so determinism is unaffected. Recommendation: keep as pre-C1 (no save version change). Listed as a question below.
- **Hand change**: `rebuild` resets `m_frame` when `key.hand` changes (old `:577-579`). Classic change resets too (needed: a whole-map frame would otherwise never shrink back).

## Lines to read beyond the excerpts (per file)

- `src/sim/include/kr/sim/fog.hpp:157-162`: `exploredBits` accessor (kept by C1; the scan uses it).
- `src/data/include/kr/data/minimap_settings.hpp:14-30`: `margin`, `minimumSize` (still parsed; now used again).
- `src/game/src/startup_assets.cpp:85-92`: the minimap.json warning text (still valid).
- `tests/game/camera_test.cpp` (grep TEST_CASE): no edit; read only if the camera test in item 4 is chosen.

## Size (read/write, lines)

- Read: current `minimap.hpp` 20-57 and 149-192 (~82), `minimap.cpp` 1-57 and 444-475 (~90), `match_screen.cpp` 735-749 (~15), `match_screen.hpp` 97-99 (3), `minimap_test.cpp` 1-170 (~170); pre-C1 `minimap.hpp` 20-75 (~56), `minimap.cpp` 14-152 and 565-603 (~180), `minimap_test.cpp` 15-122 (~110); beyond: ~50. **Total read ~750 lines (~9k tokens).**
- Write: `minimap.hpp` ~50, `minimap.cpp` ~170, `match_screen.*` ~8, `minimap_test.cpp` ~200. **Total write ~430 lines (~5k tokens).**
- Fit: ~14k of the ~22k the slice has after the fixed ~88k and build ~40k at 150k. **Fits; no split needed for C1b alone.**

## Scope addition (owner, mid-task): classic setting as a match rule

Owner decision: classic/whole map is a match rule (set in the single-game setup, next to dynamic fog, carried in the match request and the save, restored on load). Default cropped. Dynamic fog path mapped so far (verified by grep):

- UI checkbox: `src/menu/src/single_map_page.cpp:126-129` (added, Metal font, value 1), `:317` (reset value), `:423` (change handler); getter `src/menu/include/kr/menu/single_map_page.hpp:49`, control id `:91`.
- Request: `src/menu/src/menu.cpp:176` (`request.match.dynamicFog = m_singleMap.selectedDynamicFog()`), field `src/content/include/kr/content/match_request.hpp:32`.
- Match: `src/content/src/match_assembly.cpp:107` (`request.dynamicFog ? FogMode::Dynamic : Classic` into the world's fog).
- Command line / skirmish: `src/game/src/command_line.cpp:194`, `src/game/src/shell.cpp:132` (`.dynamicFog = options.dynamicFog`), `src/game/src/application.hpp:49-51`.
- Save: fog mode is in `src/sim/src/fog.cpp:816` (`ar.check(mode <= Dynamic)`), fog state visited at `:834-841`. The save version and where the mode is written were NOT verified (the shell cannot be read further in this budget); the save-version bump question is open.
- Classic minimap setting path today: `src/data/src/settings.cpp` and `settings.hpp` (`minimapClassic`), `src/menu/src/options_page.cpp:100` (checkbox), `src/game/src/shell.cpp:242` (`setMinimapClassic`), `match_screen.hpp:97-99`. All of it to move.

**Split recommendation.** C1b (crop restore, minimap + tests + the `classic` key and `setMinimapClassic` forwarding kept for now) fits. C1c (move the flag to the setup panel, match request, match assembly, save, options and settings removal) is a save-format slice: it needs `opus` (a save slice) and its size is not measured here (the save path in `fog.cpp`/world save was not read). Do C1c mapping separately before queuing it.

## Questions

1. Frame not saved on load (pre-C1 behaviour, recommended): keep, or save the frame in the match save (save bump, C1c)?
2. Camera test item 4: no new test (recommended), or a test anyway?

## Deviations

- Pre-C1 `fitFrame` integer division is replaced by C1's rounding (kept; F11).
- `minimapAimTile` keeps `mapWidth/mapHeight` parameters (C1 deviation kept).
