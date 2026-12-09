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

## C1c map

Mapped by the C1c mapper from the Scope addition above. Every excerpt below was read by this mapper; the save path
(fog, world save, container) was read in this pass, so the earlier "not verified" items are now verified.

### Verified facts on the save path

- Dynamic fog is sim state. `FogState::m_mode` (`src/sim/include/kr/sim/fog.hpp:275`), set by `startFog` from the
  match request through `buildWorld` (`src/content/src/match_assembly.cpp:106-107`). It is written and read in
  `FogState::visit` (`src/sim/src/fog.cpp:813-816`: `ar.value(self.m_mode)`, `ar.check(self.m_mode <= FogMode::Dynamic)`),
  which `World::visit` calls (`src/sim/src/world_save.cpp:461`, `FogState::visit(ar, self.m_fog)`). The same template is
  instantiated for `HashArchive` (`src/sim/src/fog.cpp:848`), so the mode is part of the state hash.
- Consequence: dynamic fog needs no session field. A loaded world carries its own fog mode; the menu flag is needed only
  to build the world.
- World save version: `kWorldSaveVersion = 91` (`src/sim/include/kr/sim/world_save.hpp:20`); a mismatch is
  `UnsupportedVersion`, with no migration before the first release (`world_save.hpp:27-28`).
- Container (the file the player sees): `kSaveContainerVersion = 7` (`src/content/include/kr/content/save_file.hpp:25`).
  `readPreamble` rejects any other version as `Incompatible` (`src/content/src/save_file.cpp:326-327`). The session block
  is encoded in `encodeSession` (`save_file.cpp:133-179`) and decoded in `decodeSession` (`save_file.cpp:181-`), field by
  field in a fixed order. The layout is pinned by `kContainerVersions` (`tests/content/save_file_test.cpp:77-80`),
  append-only, one row per version; `CHECK(kContainerVersions.back().fingerprint == fingerprint)` at
  `save_file_test.cpp:152-153`.
- The session block already holds match-level values that are not sim state: `seed`, `localHand`, `mode`, `campaignId`,
  `campaignMission`, `camera`, `notices` (`save_file.hpp:60-75`). Save writes them from the menu setup at
  `src/game/src/shell.cpp:684-700`; load reads them back at `shell.cpp:773-786` and passes `localHand` to `enterMatch`.

### Spec rows

| # | Row | Source |
|---|-----|--------|
| S1 | Setup panel: checkbox "Classic minimap" (`data::kTextClassicMinimap`, existing own text) beside "Dynamic fog", Metal font, unchecked by default (cropped), reset to unchecked with the page reset, getter `selectedClassicMinimap()` | `single_map_page.cpp:126-129`, `:317`, `:423-425`; `single_map_page.hpp:49`, `:91`; `own_texts.hpp:27` |
| S2 | `MatchRequest::classicMinimap` (default false) set from the setup in `menu.cpp` next to `dynamicFog` | `menu.cpp:176`; `match_request.hpp:31-32` |
| S3 | `MatchSetup::classicMinimap` copied from the request in `assembleMatch` (the flag does not go into `buildWorld`) | `match_assembly.hpp:21-33`; `match_assembly.cpp:112-121` |
| S4 | Save: `SaveSession::classicMinimap = false`, appended after `noticesUnseen`; written in `encodeSession` after `noticesUnseen`, read in `decodeSession`; set into the save template from the setup | `save_file.hpp:74`; `save_file.cpp:177`, `:223-`; `shell.cpp:684-700` |
| S5 | Load: `enterMatch` gets the flag from `save.session` and passes it to the match screen | `shell.cpp:773-786`; `shell.hpp:78-82`; `shell.cpp:800-` |
| S6 | Match screen: `MatchScreen::setMinimapClassic` is replaced by a value set at match start from the setup/save (no live change, so no rebuild key entry) | `match_screen.hpp:97-99`, `:168`; `shell.cpp:242` (removed) |
| S7 | Settings: remove `GameplaySettings::minimapClassic`, its `readBool` and its `writer.addBool`; the options checkbox, its control id, its change handler and its forwarding go | `settings.hpp:60`; `settings.cpp:86`, `:144`; `options_page.cpp:100-103`, `:177-178`; `options_page.hpp:54`; `shell.cpp:242` |
| S8 | Obsolete key: the loader reads each key by name and has no unknown-key check, so a file that still has `"minimapClassic"` loads; the key is dropped on the next write | `settings.cpp:60-90` (only named keys read; grep finds no unknown/strict check in `settings.cpp`) |
| S9 | Container version 7 to 8 (new session field); a new row with the new fingerprint is appended to `kContainerVersions` | `save_file.hpp:25`; `save_file_test.cpp:76-80` |
| S10 | World version unchanged (91): the flag is not sim state and is not in `World::visit` | `world_save.hpp:20` |
| S11 | Dynamic fog path unchanged (request, world, save, hash) | `fog.cpp:815-816`, `:848`; `world_save.cpp:461` |

### Where the minimap display rule lives, and why

The classic/whole-map choice is a presentation rule: it changes only how the minimap frame is drawn and which
rectangle the minimap click maps to (C1b). The sim never reads it, and CLAUDE.md keeps the sim free of renderer and UI
state. So it does not go into the world save: putting it there would bump `kWorldSaveVersion` (91) and change the world
hash for a flag that changes no tick. It goes into the save's session block, beside `seed`, `localHand`, `mode` and
`campaignId`, which already hold the match-level values the menu chose and the shell restores on load. The
`MatchRequest`/`MatchSetup` carry it from the setup panel (the same route as `dynamicFog` and `localHand`).

### Critical tests

- **T1 save round trip of the flag** (`tests/content/save_file_test.cpp`, the sample save at `:88-123` where session fields
  are set): set `session.classicMinimap = true` in the sample, write, read, `CHECK` the value; also the default false. Add
  the new `kContainerVersions` row (8, the new fingerprint) and set `kContainerVersion` expectation. This is the only
  place the flag is persisted, so the round trip is the test that matters.
- **T2 settings file with the obsolete key** (`tests/data/settings_test.cpp`): a file holding
  `{"gameplay": {"minimapClassic": true, "autosave": false}}` loads without error and `autosave` is read as false; the
  saved file afterwards has no `minimapClassic`. Replace the round trip at `:46` (it sets `minimapClassic = true`) and
  delete the test at `:60-67` (its subject is removed).
- Not needed: a sim hash test (no sim change); the default-cropped rule (a constant, not tested per CLAUDE.md).

### Lines to read beyond the excerpts (for the implementer)

| File | Range | Why |
|------|-------|-----|
| `src/menu/include/kr/menu/single_map_page.hpp` | 40-95 | getter, member, control-id block |
| `src/menu/src/single_map_page.cpp` | 300-330 | page reset (`:317` pattern) |
| `src/menu/src/options_page.cpp` | 92-108, 170-182 | section layout (comment at `:100-101` about the full section), handler |
| `src/menu/include/kr/menu/options_page.hpp` | 48-58 | control id |
| `src/game/src/shell.cpp` | 575-612, 800-830 | save session writes; `enterMatch` body |
| `src/game/src/match_screen.cpp` | MatchScreen constructor (search `MatchScreen::MatchScreen`) | where the flag is set |
| `src/content/src/save_file.cpp` | 214-240 | `decodeSession` tail |
| `src/content/include/kr/content/save_file.hpp` | 60-75 (read), 120-125 | `SaveFile` |
| `tests/content/save_file_test.cpp` | 40-123 | sample builder and round trip |
| `tests/data/settings_test.cpp` | 1-70 | round trip and the test to delete |

Total to read beyond excerpts: **about 330 lines**. Total to write: **about 80 lines** (headers 2-6 lines each; `.cpp` edits
of 2-15 lines; the new test cases about 25 lines; the removed settings lines about 8).

### Files to write

- `src/menu/include/kr/menu/single_map_page.hpp` (+3: getter already exists, member, control id)
- `src/menu/src/single_map_page.cpp` (+10: checkbox, reset, handler, text id)
- `src/menu/src/menu.cpp` (+1, `request.match.classicMinimap`)
- `src/menu/include/kr/menu/options_page.hpp` (-1)
- `src/menu/src/options_page.cpp` (-6, checkbox and handler, plus the `:100-101` comment)
- `src/content/include/kr/content/match_request.hpp` (+2)
- `src/content/include/kr/content/match_assembly.hpp` (+2)
- `src/content/src/match_assembly.cpp` (+1)
- `src/content/include/kr/content/save_file.hpp` (+4: field, version 8)
- `src/content/src/save_file.cpp` (+3: encode and decode)
- `src/data/include/kr/data/settings.hpp` (-1)
- `src/data/src/settings.cpp` (-2)
- `src/game/src/shell.cpp` and `shell.hpp` (+5, -1 at `:242`; `enterMatch` parameter)
- `src/game/src/match_screen.hpp` (+1, -2; setter replaced by a value set at start) and `match_screen.cpp` (+2, if the flag is kept as a member)
- `tests/content/save_file_test.cpp` (+8: row, field in sample, round-trip check)
- `tests/data/settings_test.cpp` (+10 new test, -10 deleted tests)
- `docs/status.md` row C1c (size filled, this mapping only)

### Versions

- Container: **bump needed**, 7 to 8 (`save_file.hpp:25`), plus one appended `kContainerVersions` row. Any other save
  layout change made in the same slice (for example the C1b frame, see Questions) shares this bump.
- World: **no bump** (91 stays).
- Settings file: no version field; the obsolete key is ignored (S8).

### Questions

1. Should the C1b question 1 (save the frame on load) go into this same container bump? It costs no extra bump, so the
   recommendation is yes if the owner wants it; otherwise keep the pre-C1 behaviour.
2. The new checkbox position: recommended directly under "Dynamic fog" (`kFogY = 405`, `single_map_page.cpp:33`), at about
   `kFogY + 24`; the owner checks it by eye. No new graphics.
3. Command line: no classic-minimap option exists (`command_line.cpp:194` has only the fog flag). Recommended: none,
   so command-line and scenario matches stay cropped.
4. Scenario saves: `shell.cpp:684` builds the session template only for a menu match (`fromMenu`), and a scenario has no
   setup, so its flag is the default (cropped). How a scenario save writes its session is not verified in this pass.

### Deviations

- The C1c mapper did not run the build or tests (mapping only).
- Row size in `docs/status.md` for C1c filled as `330/80`.

### Fit

Slice size per the agent budget: about 330 lines read and 80 written, plus the fixed ~88k and build ~40k at 150k.
Headroom is ~20k, so **it fits in one opus agent without a split**. The slice is a save slice, so `opus` (per contract).
