# P9 mapping: minimap frame in map aspect, transparent bands, camera edges bound to the frame

Mapping on `main` after P0 (minimap is now a `ControlKind::Minimap` widget). Nothing built or run. Earlier excerpts
are in [diagnosis.md](diagnosis.md); this note refreshes them. Tags: Observable / Internal.

## 1. Spec (docs/status.md:56, owner-decided 09.12)

1. Frame (revealed cut-out) always has the whole map's aspect, grows only, stays inside the map. Square map: no bands.
   Non-square map: bands from the first frame equal those of the whole map, never change.
2. Bands always transparent (panel wood shows through), as classic `clearBands` and Remake.
3. Camera view edges (not centre) bound to the frame; a view larger than the frame on an axis is centred on it; zoom
   out never reveals beyond the frame; the white view rectangle never enters bands.

## 2. Current code (verbatim)

### 2.1 Frame rule: `src/game/src/minimap.cpp:26-54, 93-124`

```cpp
void centreAxis(std::int32_t low, std::int32_t high, std::int32_t length, std::int32_t mapSize,
                std::int32_t& start) noexcept {
    start = clampTo((low + high + 1 - length) / 2, 0, mapSize - length);
}
MinimapFrame frameAround(const ExploredBox& box, std::int32_t mapWidth, std::int32_t mapHeight,
                         const data::MinimapSettings& settings) noexcept {
    MinimapFrame frame;
    frame.width =
        std::min(std::max(box.x1 - box.x0 + 1 + 2 * settings.margin, settings.minimumSize), mapWidth);
    frame.height = std::min(std::max(box.y1 - box.y0 + 1 + 2 * settings.margin, settings.minimumSize),
                            mapHeight);
    centreAxis(box.x0, box.x1, frame.width, mapWidth, frame.x);
    centreAxis(box.y0, box.y1, frame.height, mapHeight, frame.y);
    return frame;
}
bool contains(const MinimapFrame& frame, const ExploredBox& box) noexcept { ... }
MinimapFrame join(const MinimapFrame& a, const MinimapFrame& b) noexcept {
    const std::int32_t x0 = std::min(a.x, b.x);
    const std::int32_t y0 = std::min(a.y, b.y);
    return {x0, y0, std::max(a.x + a.width, b.x + b.width) - x0,
            std::max(a.y + a.height, b.y + b.height) - y0};
}
...
MinimapFrame nextFrame(const std::optional<MinimapFrame>& current, const ExploredBox& box,
                       std::int32_t mapWidth, std::int32_t mapHeight,
                       const data::MinimapSettings& settings, bool wholeMap) {
    if (wholeMap) { return wholeMapFrame(mapWidth, mapHeight); }
    if (box.empty) {
        if (current) { return *current; }
        const std::int32_t width = std::min(settings.minimumSize, mapWidth);
        const std::int32_t height = std::min(settings.minimumSize, mapHeight);
        return {(mapWidth - width) / 2, (mapHeight - height) / 2, width, height};
    }
    if (current && contains(*current, box)) { return *current; }
    const MinimapFrame grown = frameAround(box, mapWidth, mapHeight, settings);
    return current ? join(*current, grown) : grown;
}
```

Note: `join` of two aspect-correct frames is NOT aspect-correct (union rectangle of offset frames). The new rule must
re-derive the aspect after the join (or grow from `current` directly).

### 2.2 Fit and bands: `minimap.cpp:114-124`, `minimap.hpp:61-70`

```cpp
MinimapFit fitFrame(const MinimapFrame& frame, std::int32_t imageSize) {
    ...
    const std::int32_t side = std::max({frame.width, frame.height, 1});
    fit.drawWidth = std::max(1, imageSize * frame.width / side);
    fit.drawHeight = std::max(1, imageSize * frame.height / side);
    fit.offsetX = (imageSize - fit.drawWidth) / 2;
    fit.offsetY = (imageSize - fit.drawHeight) / 2;
```
```cpp
// The frame fitted into a square image: aspect kept, the longer side fills it, the shorter is centred.
struct MinimapFit { MinimapFrame frame; std::int32_t imageSize; offsetX, offsetY, drawWidth, drawHeight; };
[[nodiscard]] MinimapFit fitFrame(const MinimapFrame& frame, std::int32_t imageSize);
```

Only caller: `minimap.cpp:559` (plus `tests/game/minimap_test.cpp:94,100`). Note `fitFrame` knows no map size; for
"bands equal the whole map's" it needs the map size (or the frame already has exactly the map aspect).

### 2.3 Bands painted black, classic clears: `minimap.cpp:316-324, 525-535, 546-575`

```cpp
std::vector<std::uint8_t> image(static_cast<std::size_t>(size) * size * 4, 0);
for (std::size_t i = 3; i < image.size(); i += 4) { image[i] = 255; }   // renderMinimap:321-324
...
void clearBands(std::vector<std::uint8_t>& image, const MinimapFit& fit) { ... fill_n(..., 4, 0) ... }  // 525-535
...
void Minimap::rebuild(...) {
    if (!m_key || m_key->hand != key.hand || m_key->classic != key.classic) {
        m_frame.reset(); // another hand explored other tiles; a frame of the old one could be too large
    }
    // A spectator sees everything; classic mode only widens the frame and keeps fog and object filters.
    const bool unfiltered = key.hand >= sim::kMaxPlayers;
    const bool wholeFrame = key.classic || unfiltered;
    const ExploredBox box = wholeFrame ? ExploredBox{} : exploredBox(world.fog().exploredBits(key.hand), seen.width, seen.height);
    m_frame = nextFrame(m_frame, box, seen.width, seen.height, m_settings, wholeFrame);
    m_fit = fitFrame(*m_frame, key.imageSize);
    ...
    m_image = renderMinimap(seen, looks, m_colours, {m_kindWater, fogLevels}, m_fit);
    if (key.classic) { clearBands(m_image, m_fit); }
    paintObjects(m_image, {world, seen, m_settings, m_fit, key.hand, unfiltered, playerColors}, m_layers);
```

Change: call `clearBands` always (drop the `if`), or let `renderMinimap` leave bands at 0. Spectator path today draws
black bands on a non-square map (`unfiltered` but not `classic`), so it changes too. `clearBands` is public in
`minimap.hpp:169`; a test exists? (Grep: none by name in minimap_test.cpp.)

### 2.4 Post-P0 draw and input

Image is the renderer's dynamic image over the widget box; edges are boxes in widget space
(`src/ui/src/widgets.cpp:1345-1350`):

```cpp
case ControlKind::Minimap:
    list.image({abs.x, abs.y, abs.width, abs.height});
    for (const Box& edge : m_minimapEdges.at(id)) {
        list.fillRect({abs.x + edge.x, abs.y + edge.y, edge.width, edge.height, UiColor{}});
    }
```
`src/game/src/game_ui.cpp:242-255` converts `MinimapSegment` (image px) to logical px (`edge->x0 / factor`...) and calls
`m_panel.setMinimapEdges`. `src/game/src/match_screen.cpp:677-685` pushes edges every frame:
```cpp
const VisibleTiles view = visibleTiles(m_input.camera(), m_map.size);
...
m_ui->setMinimapView(minimapViewEdges(m_minimap.fit(), {fixed(view.x0), fixed(view.y0)}, {fixed(view.x1), fixed(view.y1)}));
```
Image alpha 0 in bands: the widget draws the image over the panel wood (the classic path already relies on this).
No code change needed in `widgets.cpp`/`game_ui.cpp`/`match_screen.cpp` for the draw. Whether the image blend keeps
premultiplied alpha 0 transparent is already proven by classic mode (`minimap.cpp:530` comment); verify once in game.

Click/aim (`src/game/src/game_input.cpp:355-371`) uses `minimapAimTile(*m_minimapFit, ...)`, which clamps the pixel to
the drawn area (`minimap.cpp:148-161`); a press on a band already lands on the frame edge. With bands equal to the
whole map's, a press on a band clamps into the frame; unchanged.

View rectangle clipping: `minimapViewEdges` (`minimap.cpp:163-206`, quoted in diagnosis.md section 2) drops edges
outside the drawn area and clips runs to it. After the change drawn area = frame area (inside the bands), so the white
rectangle never enters bands, as spec 3 wants. With a view larger than the frame (centred), all four edges lie outside
the frame, so nothing is drawn except... nothing (open rectangle). Decision for the implementer, see 5.

### 2.5 Camera bound: `src/game/src/camera.cpp:38-60` and `game_input.cpp:162-169`

```cpp
// The centre stays inside the frame, edges included, ... The view may be larger than the frame; it is not centred.
// Then KaM Remake's zbFull: the view's edges stay on the map, so the centre keeps half a view from
// each edge (the top may show the pad above row 0); a view larger than the map is centred on it.
// Where the frame and the map disagree the map wins, so the camera never leaves the map.
void clampCentre(Camera& camera, const CameraMap& map, render::Viewport view) noexcept {
    if (map.frame.width > 0 && map.frame.height > 0) {
        const CameraFrame& frame = map.frame;
        camera.centreX = std::clamp(camera.centreX, static_cast<float>(frame.x), static_cast<float>(frame.x + frame.width));
        camera.centreY = std::clamp(camera.centreY, static_cast<float>(frame.y), static_cast<float>(frame.y + frame.height));
    }
    const float width = static_cast<float>(map.width);
    const float height = static_cast<float>(map.height);
    const float halfX = std::min(static_cast<float>(view.width) * 0.5F / camera.pixelsPerTile(), width * 0.5F);
    const float halfY = std::min(static_cast<float>(view.height) * 0.5F / camera.pixelsPerTile(), (height + map.topPad) * 0.5F);
    camera.centreX = std::clamp(camera.centreX, halfX, width - halfX);
    camera.centreY = std::clamp(camera.centreY, halfY - map.topPad, height - halfY);
}
```
`clampCamera` (`camera.cpp:203-206`) = `clampZoom` then `clampCentre`; every move (drag, wheel, keys, edge scroll, minimap
click via `centreCamera` `game_input.cpp:328-332`) goes through it. `CameraFrame`/`CameraMap` in
`src/game/include/kr/game/camera.hpp:49-64`; header doc of `clampCamera` at `camera.hpp:76-79` and of `CameraMap::frame`
(line 62) must change. `syncCameraFrame` copies `m_minimapFit->frame` into `m_cameraMap.frame` each update
(`game_input.cpp:162-169`, called at 108, 137, 159); no change needed except it keeps working.

New rule (per axis, half = half view in tiles): lo = frame.x + half, hi = frame.x + frame.width - half; if lo > hi the
centre is the frame centre `frame.x + frame.width / 2`, else clamp into [lo, hi]. The existing map zbFull clamp stays
but never fights (frame is inside the map), except the top pad (see 5). Remake zbFull reference
(`D:\Projekty\kam_remake_ref\src\gui\KM_Viewport.pas:221-234`): centre in [tilesX, fMapX-1-tilesX], Y low bound
`tilesY - TopPad`, `tilesX = Min(view/2/cell, (fMapX-1)/2)`.

`minZoom` (`camera.cpp:187-195`) limits zoom by the map, not the frame: zoom out beyond the frame is allowed, the
view then centres on the frame and shows (black or fogged) map around it. Spec 3 "zooming out never reveals beyond
the frame" is NOT satisfied by centring alone: a view larger than the frame necessarily shows tiles outside it. Read
as: the camera cannot move so that more than necessary is shown (centred, not drifting). The owner should confirm; if
they mean the zoom-out is also capped at the frame, `minZoom` needs the frame (frame `fitX/fitY` replacing the map's
when set) and `clampZoom` callers (`camera.cpp:35, 85, 93`) already pass `map`. Question 1.

## 3. Interactions

| Item | Finding | Source |
|---|---|---|
| margin 4, minimumSize 32 | Still the growth inputs. First frame = max(box+2*margin, min) per axis, then raise the other axis to the map aspect. Settings limits margin 0..64, minimumSize 1..1024: unchanged. | `assets_src/ui/minimap.json:2-3`, `src/data/src/minimap_settings.cpp:73-74` |
| Integer aspect | Exact map aspect in whole tiles needs w:h = W:H with w,h integers: steps of (W/g, H/g), g = gcd(W,H). Square: any size, g = W. KaM maps are square (Remake sizes 32..256). Non-square with big g (96x80: 6x5) ok; coprime dims (97x80) only the whole map. Options: (a) exact multiples, whole map when coprime; (b) frame = ceil dims on the longer-map axis, derive other axis by rounding up, draw area fixed from the whole map's aspect (`fitFrame` gets map size), accepting a per-axis pixel scale differing by under 1/frame side (about 3% at 32 tiles). Recommend (b): bands then exactly equal the whole map's (spec 1) at every size; `pixelToTile`/`tileToPixel` already use separate x and y ratios (`minimap.cpp:126-146`), so a non-uniform scale needs no change there. | `minimap.cpp:114-146` |
| Frame clamp | Grow keeps `x,y` inside the map: after growing the short axis, shift inward at the map border (as `centreAxis`); `join` replaced by "grown frame must contain the previous frame": grow the size to cover `current` and the box, re-derive aspect, shift in. Never shrink holds if the new frame is chosen as the smallest aspect-correct frame containing both. Frame never larger than the map. | `minimap.cpp:26-54` |
| Save / hash | Frame is not saved state: `Minimap::m_frame` is in `src/game/src/minimap.hpp:209` (UI side, `kr::game`, not `sim`); no save or hash code references Minimap (Grep of `src` save/snapshot/hash files: none); `docs/design/minimap.md:73` says classic is not saved. A loaded match rebuilds the frame from the explored plane: the frame can differ from before the save (grown history lost). Pre-existing; no format change. No determinism impact (renderer/UI only, ints). | `minimap.hpp:209`, `match_screen.cpp:105` |
| Spectator / classic | `wholeFrame` -> `wholeMapFrame` = whole map: already aspect-correct; with `clearBands` always on, a non-square spectator map gets transparent bands (was black). | `minimap.cpp:96-98, 554-558` |
| Frame reset | `m_frame.reset()` on hand or classic change: keeps working; first frame of a new hand is again aspect-correct. | `minimap.cpp:549-551` |
| Doc and deviations | `docs/design/minimap.md:19-20` ("bands are black") and 62-67 (rectangle, input "centres ... clamped to the map") and M8 row (line 90, "camera centre clamped to the frame ... bands excluded") and 98-100 need updating. Deviation #66 (`docs/design/deviations.md:32`, Polish): "Minimapa: przycięta do odkrytego obszaru gracza, drogi w neutralnym kolorze, cywile pominięci, kamera nie zdradza krawędzi mapy". Suggested wording: "Minimapa: przycięta do odkrytego obszaru gracza w proporcjach całej mapy (pasy przezroczyste jak w Remake), drogi w neutralnym kolorze, cywile pominięci, krawędzie widoku kamery trzymają się wycinka, więc kamera nie zdradza krawędzi mapy". ADR-0032 (`docs/decisions/0032-minimap.md`) probably states the black bands / centre binding: Grep it when editing (not read here). |  |
| Tests to change | `tests/game/minimap_test.cpp:46-91` (frame rule: `{46,46,48,48}` square case stays; corner `{0,0,32,32}` stays; `box(1,1,2,2)` 20x24 whole map stays; 128x96 empty -> `{48,32,32,32}` becomes 4:3 e.g. 32x24 or 43x32 by option), `:93-105` (`fitFrame` wide/tall cases with non-map-aspect frames), `:148-165` (view-edge clip). `tests/game/camera_test.cpp:108-125` asserts the old centre-only binding and "not centred": rewrite. New critical cases: aspect invariant and never-shrink under growth sequence (incl. non-square map), centred-on-frame when view > frame, edges bound when view < frame. Scenarios cannot express this (UI/camera), so C++ unit tests as now. |  |

## 4. Remake references (Observable unless noted)

- Bands: whole map, aspect kept, bands only on non-square maps (`D:\Projekty\kam_remake_ref\src\controls\KM_ControlsMinimapView.pas:97-113`:
  `fPaintWidth := Round(Width * fMinimap.MapX / Max(fMinimap.MapY, 1)); fLeftOffset := (Width - fPaintWidth) div 2;`);
  the control draws only the map texture, so bands show the panel (Internal).
- Camera zbFull: see 2.5.

## 5. Open questions for the owner (with recommendations)

1. "Zooming out never reveals beyond the frame": centring only, or also cap the zoom-out at the frame (`minZoom` from
   the frame)? A view larger than the frame must show tiles outside it, so only a zoom cap truly "never reveals".
   Recommend the cap is not added (spec row says centre, matches Remake-like zbFull); confirm.
2. Top pad: with the frame at row 0 the new edge binding removes the 0.75 tile pad that shows hills lifted over the top
   edge. Recommend keeping the pad allowance when `frame.y == 0` (`halfY - topPad`), i.e. the frame's top bound is
   `frame.y - topPad` if frame.y == 0.
3. Aspect rounding: option (a) exact multiples or (b) fixed draw rect with ceil'd frame (recommended, section 3).
4. View rectangle when the view exceeds the frame on an axis: both edges of that axis are outside the frame and not
   drawn (existing open-side behaviour). Recommend keep (it reads as "the whole cut-out is visible").

## 6. Size and model

Lines to read beyond the excerpts: `minimap.cpp` 1-215 + 515-577 (~290), `minimap.hpp` ~100, `camera.cpp` 1-60 + 183-206
(~90), `camera.hpp` ~60, `game_input.cpp` 160-170 + 355-375 (~40), `minimap_test.cpp` 1-165 (~165), `camera_test.cpp` 1-125
(~125), `docs/design/minimap.md` ~110, ADR-0032 ~100, deviations line: about 1100 lines. Write: `minimap.cpp` ~90 (new
frame rule with aspect, fit with map size, clearBands always), `minimap.hpp` ~15 comments, `camera.cpp` ~35 (+ header
~8), tests ~130, docs ~30: about 300 lines. With the fixed ~40k for build and tests this fits one agent in budget;
no split needed. If it must be cut: (a) frame + bands in `minimap.cpp` (~90/150 tests), (b) camera binding.

Size: `1100/300`. Model: `sonnet` (UI/game module, no `sim` state, no save change; integer geometry with clear
invariants to test).
