# C5 map: only the classic minimap

Mapped at commit `e9e5a17d6f5a39d86d5d5d76994ede7f64c1c265` (main, clean), 2026-12-09. Paths relative to the repo.
Size for the status row: **read/write = ~550/~730** (write counts about 610 deleted lines, mostly code and tests, and
about 120 written). Fits one agent only tightly; a two-slice split is proposed below.

## 0. Findings in short

- The "classic" path already exists and is exactly the target: `syncCameraFrame` with `whole == true` sets the area to
  the whole map, the frame to the whole map, and `CameraMap::area` to the whole map (same as the zero-size fallback in
  `workFrame`). After C5 this is the only path.
- "Dynamic view" is not a match rule in code: no `dynamicView` symbol anywhere in `src/`, `tests/`, `assets_src/`
  (the match rule of ADR-0037 was never wired). `dynamicFog` (`MatchRequest`, `FogMode::Dynamic`) is a different
  feature and stays.
- Nothing in `sim` depends on what is removed. `Fog::exploredBits` (`src/sim/include/kr/sim/fog.hpp:159`) is read
  by `GameInput::syncCameraFrame` and by `tests/sim/fog_test.cpp:176,278`; it stays (sim untouched).
  `PendingPlans::revealed`, `WorldBuildInputs::revealed`, `FogTexture`, `buildFogVertices` are unrelated and stay.
- No scenario file, tool, CMake list or save format touches the option or the area (grep over `tests/data`,
  `tools`, `cmake`, `assets_src` found only `assets_src/texts/ui_texts.json:9` and `assets_src/ui/minimap.json:2`).
  The camera area is not saved (ADR-0038 "Consequences"), so no save version change.

## 1. Removed or changed, with excerpts

### 1.1 Setting (module `data`)

`src/data/include/kr/data/settings.hpp:58-63`
```cpp
    struct GameplaySettings {
        bool autosave = true;        // Remake's default; interval and count are kr::game constants for now
        bool minimapClassic = false; // minimap frame = whole map, transparent bands (docs/design/minimap.md)

        bool operator==(const GameplaySettings&) const = default;
    };
```
Remove the field and its line. `src/data/src/settings.cpp:86` `readBool(gameplay, "minimapClassic", settings.gameplay.minimapClassic);`
and `:144` `writer.addBool("minimapClassic", settings.gameplay.minimapClassic);` go.

`src/data/include/kr/data/own_texts.hpp:27` `inline constexpr std::uint32_t kTextClassicMinimap = kOwnTextBase + 8;`
goes; `kTextDeveloperMode = +9` keeps its number (a gap at 10008 is fine; ids are file keys).
`assets_src/texts/ui_texts.json:9` `"10008": { "eng": "Classic minimap", "pol": "Klasyczna minimapa" },` goes.

### 1.2 Options page (module `menu`)

`src/menu/include/kr/menu/options_page.hpp:54` `ui::ControlId m_minimapClassic = ui::kNoControl;` goes.
`src/menu/src/options_page.cpp:98-103`
```cpp
        gameplaySection.checkbox(texts.text(1221), false);
        gameplaySection.checkbox(texts.text(1429), false);
        // The section is full at 768 px: the classic minimap takes the place of the last unused Remake row.
        m_minimapClassic =
            gameplaySection.checkbox(texts.text(data::kTextClassicMinimap), true, gameplay.minimapClassic);
        const ui::Box gameplayBox = gameplaySection.end();
```
Remove the comment and the 2-line checkbox; the section becomes one row shorter (rows 1221 and 1429 are Remake's
disabled rows and stay). `:176-177`
```cpp
            } else if (change.control == m_minimapClassic) {
                settings.gameplay.minimapClassic = change.checked;
```
goes. `tests/menu/options_layout_kam_remake_test.cpp` has no gameplay or checkbox check (grep empty); layout of the
sections below the gameplay section (replays at `bottomOf(gameplayBox)`, developer-mode row) shifts up by one row.

### 1.3 Wiring (module `game`)

`src/game/src/shell.cpp:243` `m_match->setMinimapClassic(m_settings.gameplay.minimapClassic);` goes.
`src/game/src/match_screen.hpp:97-98`
```cpp
        // Classic minimap (whole-map frame instead of the explored area), set live from the settings.
        void setMinimapClassic(bool classic) noexcept { m_input.setMinimapClassic(classic); }
```
goes. `src/game/src/match_screen.cpp:158` `m_input.setMinimapFrameSettings(host.minimapSettings);` goes;
`:743` `.frame = m_input.minimapFrame()};` goes (the key ends at `.imageSize`; `:742` loses its comma).
`MatchHost::minimapSettings` (`match_screen.hpp:61`) stays: `Minimap` still takes it for `roadColor`/`animalColors`.

`src/game/src/game_input.hpp:134-144`
```cpp
        // The camera area's margin.
        void setMinimapFrameSettings(const data::MinimapSettings& settings) { m_frameSettings = settings; }
        // Classic minimap: the camera area and the frame are the whole map. A change starts the area anew at
        // the next update.
        void setMinimapClassic(bool classic) noexcept { m_minimapClassic = classic; }
        // The frame the minimap shows, as of the last update(): the camera area widened to the map's aspect
        // (minimapFrameOfArea), the whole map in classic mode, for a spectator and before the first update.
        // Display state, not saved: after a load the first update derives it from the fog.
        [[nodiscard]] MinimapFrame minimapFrame() const noexcept {
            return m_frame.value_or(MinimapFrame{0, 0, m_cameraMap.width, m_cameraMap.height});
        }
```
all goes. `:222` `void syncCameraFrame(...)` declaration goes. `:252-258`
```cpp
        data::MinimapSettings m_frameSettings;
        bool m_minimapClassic = false;
        bool m_frameWhole = false; // the rule m_area grew under
        // The camera area (cameraArea): grows with the explored tiles and the window; the minimap frame and
        // the camera's bounds both come from it.
        std::optional<CameraFrame> m_area;
        std::optional<MinimapFrame> m_frame; // minimapFrameOfArea of m_area, joined with itself
```
all goes.

`src/game/src/game_input.cpp:105` `syncCameraFrame(session.world(), map.size);` goes. `:157-192`
```cpp
    void GameInput::onTerrainHeightChanged(const sim::TerrainView& terrain) noexcept {
        const CameraFrame area = m_cameraMap.area;
        m_cameraMap = cameraMap(terrain);
        m_cameraMap.area = area;
    }

    void GameInput::syncCameraFrame(const sim::World& world, render::Viewport view) {
        ... (:163-192, 30 lines: whole/m_frameWhole reset, exploredBox, cameraArea,
             minimapFrameOfArea, m_cameraMap.area = {m_frame->x, ...})
    }
```
`syncCameraFrame` is deleted whole; `onTerrainHeightChanged` becomes `m_cameraMap = cameraMap(terrain);`. Comment at
`:98` ("A start or loaded camera outside the area stays where it is; only the zoom range applies") stays true (edge
rule keeps an edge already outside the map); edit "area" to "map" only if the function is touched.
`m_cameraMap.width/height` uses at `:355,387,397-399,1132` stay unchanged.

### 1.4 Camera bounds (`src/game/include/kr/game/camera.hpp`, `src/game/src/camera.cpp`)

`camera.hpp:48-66` `CameraFrame` and `CameraMap::area`:
```cpp
    struct CameraFrame { std::int32_t x = 0; y = 0; width = 0; height = 0; friend bool operator== ... };
    struct CameraMap {
        std::int32_t width = 0; // tiles
        std::int32_t height = 0;
        float topPad = kTopPadExtra; // tiles above row 0 that may be shown (cameraTopPad)
        CameraFrame area = {};       // zero size: the whole map
    };
```
Recommended: `CameraMap` keeps `width,height,topPad`; `CameraFrame` and `area` go (tests below use the aggregate
`CameraMap{w,h,pad}`; positional 4th initialisers in tests must go). Rewrite the `:57-60` comment to "the camera's
bounds: the whole map [0,width] x [0,height] in tiles; the top may show the pad above row 0".
`camera.hpp:74-81` `cameraArea` declaration (and `camera.cpp:240-268`, 29 lines) deleted. `camera.cpp:87-96` `growAxis`
deleted. `camera.cpp:34-45` `workFrame` and `framePad` become unnecessary: the bounds are `{0, 0, map.width,
map.height}` and the pad always applies (frame.y == 0). They are used in `zoomFloor` (`:54-59`), `minZoom`
(`:227-230`), `clampCamera` (`:279-285`); replace by the map's fields, formulas unchanged:
```cpp
        // zoomFloor (:56-59)
        const float spanX = std::max(static_cast<float>(frame.x + frame.width), seen.x1) - std::min(static_cast<float>(frame.x), seen.x0);
        const float spanY = std::max(static_cast<float>(frame.y + frame.height), seen.y1) - std::min(static_cast<float>(frame.y) - framePad(frame, map), seen.y0);
```
Alternative with fewer edits (acceptable): keep `workFrame` returning `{0,0,w,h}` as a private helper. Implementer's
choice; behaviour is identical. `clampAxis`, `zoomAround`, `playerZoom`, `minZoom`, `clampCamera` logic is unchanged
(edge rule and zoom-out limit of ADR-0037 with the map as the area).

### 1.5 Minimap (`src/game/src/minimap.hpp`, `minimap.cpp`)

Removed: `minimap.hpp:29-41` `ExploredBox` + `exploredBox` decl (`minimap.cpp:50-84`, 35 lines); `minimap.hpp:43-50`
`minimapFrameOfArea` decl (`minimap.cpp:86-109`, 24 lines); `minimap.cpp:22-24` `wholeMapFrame`, `:26-28` `ceilDiv`,
`:30-46` `matchAspect` (only used by `minimapFrameOfArea`); `#include <bit>` (used only by `exploredBox`: verify).
`minimap.hpp:193-194`
```cpp
        // The tiles to show (GameInput::minimapFrame, the camera's bounds too); a zero size is the whole map.
        MinimapFrame frame;
```
goes from `MinimapRebuildKey`. `minimap.cpp:547-552` becomes
```cpp
        // A spectator sees everything; classic mode only widens the frame and keeps fog and object filters.   <- delete the 2nd clause
        const bool unfiltered = key.hand >= sim::kMaxPlayers;
        const MinimapFrame frame = key.frame.width > 0 && key.frame.height > 0 ? key.frame : MinimapFrame{0, 0, seen.width, seen.height};
        m_fit = fitFrame(frame, key.imageSize, seen.width, seen.height);
```
i.e. `m_fit = fitFrame({0, 0, seen.width, seen.height}, key.imageSize, seen.width, seen.height);`.

**Survives** (decision): `MinimapFrame`, `MinimapFit` (with `.frame`), `fitFrame`, `pixelToTile`, `tileToPixel`,
`minimapAimTile`, `minimapViewEdges`, `clearBands` and their tests. They are generic over a frame and correct for the
whole-map frame; dropping `.frame` would rewrite ~15 tests for no behaviour gain. Doc comments in `minimap.hpp:65-67`
("the bands are those of the whole map and never change as the frame grows") should be reworded when touched.
Recommend: keep, and list "simplify `MinimapFit` to whole map" as a possible later cleanup (owner not needed).

### 1.6 Minimap data (`margin`)

`assets_src/ui/minimap.json:2` `"margin": 8,`; `src/data/include/kr/data/minimap_settings.hpp:14-15,20,27`
(comment "the margin around the explored tiles and the smallest frame", `std::int32_t margin = 8;`);
`src/data/src/minimap_settings.cpp:72-73`
```cpp
            !checkKeys(root, {"margin", "roadColor", "animalColors"}, error) ||
            !readIntegerMember(root, "margin", result.settings.margin, error, 0, 64) ||
```
become `checkKeys(root, {"roadColor", "animalColors"}, ...)` and the `margin` read is dropped.
`src/game/src/startup_assets.cpp:87` message `"the minimap frame uses its default margin and size"` -> "the minimap uses its
default colours"; `startup_assets.hpp:54` comment "Minimap margin and minimum size" -> colours. The minimap file is
shipped game data (copied from `assets_src` to the data dir), strict parser, no user copy: parser and json change
together, no compatibility issue. `tests/game/minimap_test.cpp:501-520` (`margin` in 5 literals, `:505` check) must be
updated in the same step as the parser.

## 2. Spec rows (what the result does)

| # | Behaviour | Source |
|---|---|---|
| 1 | Camera bounds = the whole map [0,w] x [0,h]; the top may show the pad above row 0 (`cameraTopPad`) | ADR-0037 with the map as area; `camera.cpp:42-45` |
| 2 | Edge rule: the boundary blocks a view edge moving outward, never pushes or centres; an edge already outside stays and may only move inward; an unmoved camera is untouched | `camera.hpp:90-98`, `clampAxis` `camera.cpp:72-85` (unchanged) |
| 3 | Player zoom-out stops when the view covers the map plus whatever of the view is already outside; a zoom already below (window grew) is not raised; clampCamera keeps only 0.01..8 | `zoomFloor`, `playerZoom`, `camera.hpp:83-88` (unchanged) |
| 4 | Minimap shows the whole map: longer side fills the image (176 px at 100 %), shorter side rounded and centred, bands transparent; fog and object filters stay as before for the local hand; spectator unchanged (whole map, unfiltered) | `fitFrame`, `clearBands`, `minimap.cpp:547-564` |
| 5 | Minimap press aims through the fit, clamped to the map; view rectangle clipped to the drawn area | `minimapAimTile`, `minimapViewEdges` (unchanged) |
| 6 | Options page: no "Classic minimap" checkbox in the gameplay section; no setting is read or written | sections 1.1-1.2 |
| 7 | Rebuild key has no frame; the image is rebuilt on tick bucket, hand, fog mode, UI scale, window size, image size | `minimap.hpp:185-196` |
| 8 | Whole map never changes during a match, so the camera bounds are the same before and after load; nothing new to save | ADR-0038 Consequences |

Behaviour change the owner chose: default is now the former "classic on" (previously off). Starting camera outside the
map stays as it is (row 2), same as the former classic path.

## 3. Settings-file compatibility

`readSettings` (`src/data/src/settings.cpp:36-115`) is lenient, not strict: it quarantines to `.bad` only a file that
fails JSON parse or whose root is not an object (`:44-54`); every field is read with `root.find(...)`/`readBool`, an
unknown key is never looked at (`tests/data/settings_test.cpp:133` "missing and unknown keys, bad values" covers this
in general). There is no version key. So after the change an old file with `"gameplay": {"minimapClassic": true}`
loads normally, the key is ignored, and the next `writeSettings` (`:117-164`, which writes a fixed key set) drops
it. **Recommend: tolerate** (it is already the behaviour; no code). The strict parsers are `parseMinimapSettings`
(shipped json, section 1.6) and scenario files, not user settings.

## 4. Tests to delete or adjust

`tests/data/settings_test.cpp`: `:46` `settings.gameplay = {.autosave = false, .minimapClassic = true};` -> 
`{.autosave = false}`; delete the case at `:60-69` ("the classic minimap is off unless the file says so"). Optionally
add one line to the unknown-keys case (`:133`) with a stale `"minimapClassic": true` and assert the other keys load
(parser rule "tolerate stale key"; recommended, ~4 lines).

`tests/game/camera_test.cpp` (315+ lines, `[game][camera]`):
- `:15` `using kr::game::cameraArea;` delete; `:75-92` case "cameraArea is the explored tiles ..." delete (18 lines).
- `:155-187` "clampCamera never moves an edge outward ...": list `:158` drops the 3rd map
  `CameraMap{100, 250, 0.75F, {20, 30, 40, 50}}`, `:159-161` `bound`/`top` become `{0,0,map.width,map.height}` and
  `-map.topPad`; keep the rest (edge-rule property test stays).
- `:245-256` "the camera area bounds the edges; without one the whole map does": delete or reduce to the `whole`
  half (`:253-255`, whole map, centre 12/6 at zoom 2).
- `:258-276` "a growing area never moves or zooms the camera": delete (no growing area).
- `:278-297` "an area smaller than the view keeps the camera ...": rewrite on a small map: map 20x12 tiles
  (smaller than the 48x27 view at 1920x1080) instead of `map.area`, same asserts (zoom below the floor stays, zoom-out
  stops where it is, zoom-in works), or delete. Keep one such case: it pins the window-grew rule.
- `:298-315` "zooming out goes on past one axis covering the area": rewrite with `CameraMap{200, 40, 0.75F}` (a wide
  short map: height covered first) instead of `{200,120,0.75F,{0,40,200,40}}`; asserts with `coversHeight` use
  `(40 + 0.75)`-style pad now that the area reaches row 0 (recompute: pad applies); or delete.
`tests/game/minimap_test.cpp` (685 lines):
- delete helpers `:21-33` (`box`, `plane`), `:35-40` (`kSettings`), `:42-46` (`frameOf`); `:236-240` `clampFromCentre`
  stays only if a kept test uses it.
- delete cases `:92-103` (exploredBox), `:105-120`, `:122-153`, `:155-166` (frame of area; read these ranges to
  find case ends), `:244-266` (view edges while the frame grows), `:529-685` (ExploreRun helper and the 5 explore
  cases: "exploring never moves...", "after a zoom-out to the floor...", "classic mode binds ...", "the camera reaches
  every tile of the minimap frame").
- keep `:167-231` (fit/aim/edges on a non-whole frame: still valid generic math) and `:268-499`.
- update `:501-520` (`margin` in parser literals, `:505` check; the "missing key" literal at `:512` becomes
  `R"({})"` or a roadColor-only file) and `:522-527` stays.
- `#include <kr/game/camera.hpp>` stays if `clampFromCentre`/`visibleTiles` remain used by kept tests; else drop.
Add (critical, ~25 lines, optional): one `[game][camera]` case in camera_test that a fresh whole-map camera can zoom
out to `minZoom` and pan to all four map edges (rows 1-3); the existing cases cover most of it, so skip if budget is
short.
No scenario files and no `tests/CMakeLists.txt` change (no file added or removed).

## 5. Documents touching the topic (for the doc step, not the implementer)

`docs/decisions/0037-dynamic-view.md`, `0038-camera-area-is-minimap-frame.md` (new ADR supersedes; only a brief
changes status), `docs/decisions/README.md` (2 refs), `0032-minimap.md` (2), `docs/design/minimap.md` (lines 13-18, 33,
71-72, 87, 97-102 describe the frame/margin/classic checkbox), `docs/design/deviations.md` (#66 lines 10 and 32),
`docs/design/ingame-menu.md` (1 ref, option listing), `docs/handoff.md` (5), `docs/status.md` (C5 row; C1c).
Recon files under `docs/recon/minimap-camera-recon/` are pinned history and stay.

## 6. Size and fit

Read beyond the excerpts (~550 lines): `camera_test.cpp` 1-100 and 155-315 (~260, to rewrite), `minimap_test.cpp`
`105-166` and `529-571` skim (~100), `game_input.hpp` 60-135 context (~60), `options_page.hpp` (~60), `minimap.hpp`
comments, `match_screen.hpp` 55-100 (~45), `settings_test.cpp` 128-155 (~30).
Write/delete (~730): source about 280 deleted + 60 edited; tests about 330 deleted + 60 written/rewritten.
Budget: 150k - 88k fixed - 40k build/test/fix = 22k tokens for lines. Estimate: (550 + 730) lines x ~12 tokens
= 15k, plus this map (~5k) = 20k. It fits with about 2k to spare; deleting by `Edit` needs the deleted text in
`old_string`, so the 610 deleted lines cost output twice. **Proposed split along a seam that keeps main green:**

- **C5a (wiring and UI, sonnet, ~300/~230):** sections 1.1-1.3 and 1.5 key/rebuild only: delete the setting, text, checkbox,
  `setMinimapClassic`, `setMinimapFrameSettings`, `syncCameraFrame` and its members, `minimapFrame()`, `key.frame`;
  `m_cameraMap` stays whole (area zero). Library functions `cameraArea`, `exploredBox`, `minimapFrameOfArea` and their
  tests are still compiled and green (now unused by the game). Tests: settings_test edits only.
- **C5b (library and tests, sonnet, ~400/~500):** sections 1.4, 1.5 rest, 1.6, and section 4 camera/minimap tests:
  delete `cameraArea`, `growAxis`, `CameraFrame`, `CameraMap::area`, `ExploredBox`/`exploredBox`,
  `minimapFrameOfArea`, `matchAspect`, `margin`; rewrite the tests. Also green on its own.
Order C5a then C5b. If the owner prefers one slice, it fits but without slack; a `partial` would leave the tree
mid-edit, which is why the split is recommended.

## 7. Recommendation and open questions

Model: **sonnet** (no `sim`, no save, no format touched; `Fog::exploredBits` stays).
Versions: none (settings file has no version key; save unaffected).

1. After removing the checkbox the gameplay section is one row shorter and the sections below shift up. Recommend:
   accept the shift (the removed row was our own addition; Remake's rows 1221/1429 stay), no reflow work.
2. `Fog::exploredBits` has no production reader after C5 (only `fog_test`). Recommend: keep (sim API, owner said
   fog tracking stays; removing it touches `sim`).
3. `MinimapFit.frame`/`fitFrame(frame, ...)` stay generic though only the whole-map frame is used. Recommend: keep
   now (saves ~15 test rewrites), cleanup later if the owner wants zero generality.
4. The 8-tile `margin` goes out of `minimap.json`. Recommend: remove (nothing else reads it).
5. Stale `minimapClassic` key in a user's `settings.json`: tolerated and dropped on next save (section 3).
