# Map for minimap slices M2b, M7, M8 (main, after M1-M6)

Verified against current main. Paths relative to the repo root unless `D:\Projekty\kam_remake_ref`.

## M2b Sharp pixels

**Status of the repo.** `docs/design/minimap.md:94` says session 150 "replaced the bilinear raster with M2b", but the code is still bilinear: `renderMinimap` below. M2b is not implemented.

**How the colour is computed now** (`src/game/src/minimap.cpp`):

- `meanTileColors` (205-226): per `Tileset.rxx` sprite, mean RGB (rounded) over all pixels, index = sprite.index-1 = 0-based tile id. Called once at startup (`startup_assets.cpp:167`), sprites are not kept for the minimap.
- `kindColors` (228-237): per terrain kind, `tileColors[baseTiles[kind].tileId]`: one colour per kind (the kind's base tile), not per tile.
- `renderMinimap` (263-319): clears to opaque black (267-270), then per pixel bilinear mix of 4 vertex colours:

```cpp
// minimap.cpp:277-291
// Light, then fog, per vertex; the bilinear mix below blends the shaded colours.
const auto vertexColor = [&](std::int32_t x, std::int32_t y) {
    ...
    const std::uint8_t kind = terrain.kinds[index];
    const bool edge = x == 0 || y == 0 || x == terrain.width || y == terrain.height;
    const bool water = kind < shading.kindWater.size() && shading.kindWater[kind] != 0;
    const float light = edge ? render::kEdgeLight
                             : render::vertexLight(heightAt(x, y), heightAt(x, y + 1), heightAt(x - 1, y), false, water);
    const data::Rgb8 colour = kind < colors.size() ? colors[kind] : data::Rgb8{};
    return shadeVertexColour(colour, light, index < shading.fogLevels.size() ? shading.fogLevels[index] : 255);
};
```

- `shadeVertexColour` (247-261): `lightColour` (+round(light*64) per channel, 239-245) then `render::fogShade` for the grey level. Fog levels per vertex come from `buildFogVertices` in `Minimap::rebuild` (489-497); `rebuild` runs `renderMinimap(seen, m_kindColors, {m_kindWater, fogLevels}, m_fit)` then `paintObjects` (498-499).
- Signature doc `minimap.hpp:115-120` ("bilinear blend ... bands black") and `MinimapShading` (`minimap.hpp:102-106`) must change with M2b.

**Per-tile mean colour: where tile identity lives.**

- Tileset sprites: `data::readRxx(kamDir/data/Sprites/Tileset.rxx)` in `startup_assets.cpp:157-163`; `StartupAssets` keeps `tileset` (sprites, moved into the renderer) and `kindColors` (`startup_assets.cpp:172-178`). `meanTileColors` already gives a per-tile-id colour table; only `kindColors` collapses it. No import-time table exists (ADR-0003 shortcut: reads the .rxx at startup).
- The tile a pixel shows is not in `sim::TerrainView`: it has per-vertex `kinds` and `tileBases` (per tile: `kTileBaseNone` or an override) (`src/sim/include/kr/sim/terrain.hpp:123-132`). The look is `data::TileLook {baseTile, rotation, blendingLvl, layers[3]{kind, maskImage, rotation, corners}}` (`src/data/include/kr/data/tile_look.hpp:20-37`), computed by the renderer:

```cpp
// src/render/include/kr/render/terrain_appearance.hpp:113-121, 135-139
// Effective look of tile (x, y): the saved look while the 4 corner kinds equal the snapshot, otherwise the computed one. ...
[[nodiscard]] data::TileLook tileLook(const sim::TerrainView& view, const TerrainStyle& style,
                                      const data::SavedTerrainLook& saved, std::int32_t x, std::int32_t y,
                                      std::uint64_t mapSeed) noexcept;
void computeTileLooks(const sim::TerrainView& view, const TerrainStyle& style,
                      const data::SavedTerrainLook& saved, std::uint64_t mapSeed, TileRect rect,
                      std::span<data::TileLook> out) noexcept;
```

- The renderer's effective looks are private: `src/render/src/terrain_renderer.cpp:185-188` (`saved`, `fieldGrounds`, `looks`) in `Impl`; `terrain_renderer.hpp` has no accessor. `GameSession` moves `look` into the renderer (`game_session.cpp:26`) and keeps no copy. The minimap has neither `TerrainStyle`, `saved` look nor `mapSeed`.
- Remake's transition: `TileLook` has up to 3 layers drawn through masks over the base; the mean of the composed tile is not any single sprite. Plain mean of `baseTile` ignores layers. "Transition tiles give the transitions" needs either layer-weighted colour (mask image mean alpha: needs the mask sprites, `maskImageTiles`, `startup_assets.cpp:149`) or a mean taken from the layer owning most corners. Open question.

**Remake** (read-only, Observable vs Internal):

- Observable: the minimap tile colour is the mean colour of the tile's base-layer sprite plus light, per tile, flat. `D:\Projekty\kam_remake_ref\src\minimap\KM_MinimapGame.pas:130-138`:

```pascal
if isBorder then light := 255 - fow
else light := Round(gTerrain.LandExt[MY,MX].RenderLight * 64) - (255 - fow);
col := gRes.Tileset[landPtr.BaseLayer.Terrain].MainColor;
fBase[tileID] := Byte(EnsureRange(col.R + light, 0, 255)) or ... shl 8 ... shl 16 or $FF000000;
```

  `KM_MinimapMission.pas:89-91` does the same for the mission preview (`Tileset[TileID].MainColor + light`).
- Internal: `MainColor` is filled once at load from `GetAverageSpriteColors(TILES_CNT)` (`src\res\KM_Resource.pas:187-188`, `KM_ResTileset.pas:342-349`): rounded mean RGB of each Tileset sprite (`src\res\KM_ResSprites.pas:1234-1261`). Remake's `BaseLayer.Terrain` is a tile id that can itself be a transition tile; transition layers (`Layer[]`) are ignored, so transitions show only through such ids. Our `meanTileColors` already equals `GetAverageSpriteColors`.

**Remembered terrain (fog memory).** The minimap reads `m_session.seenTerrain()` (`game_session.hpp:108`, `match_screen.cpp:474`), i.e. `SeenTerrainView::view`: live planes patched by the hand's memory (`src/game/src/seen_view.hpp:22-28`). Memory holds per-tile `SeenTile{object, overlay, lock, deposit, field*}` and per-vertex `SeenVertex{height, kind}` (`src/sim/include/kr/sim/fog.hpp:78-102`); "Tile bases stay live" (seen_view.hpp:28). So remembered vertex kinds and heights are in `seen`, but remembered tile look is not stored: it is recomputed from the remembered corner kinds by `computeTileLooks` (as the main renderer does, `game_session.cpp:97,189`), so a per-tile colour from `computeTileLooks(seenTerrain(), ...)` keeps the tile look of remembered terrain by construction. `tileBases` overrides (fields, deposits via `tileBaseOf`) stay live and leak, as in the main view. Fields: `render::applyFieldGrounds` (terrain_appearance.hpp:157) replaces the look; the minimap ignores it unless called.

**Design findings M2b.**

- Cheapest data path: `Minimap` gets the tile look source. Option A (recommended): `TerrainRenderer` exposes `std::span<const data::TileLook> looks()`, effective (field grounds included, same as the main view), and the minimap reads it; but the renderer looks follow the seen view only after `m_terrainRenderer.update(seenView, ...)` (`game_session.cpp:92-97, 172-189`), consistent with remembered terrain. Option B: keep `style`, `saved`, `mapSeed` in `GameSession` and call `render::computeTileLooks` in `Minimap::rebuild` (duplicate work, new constructor arguments, no field grounds).
- Colour table: `meanTileColors` result (per tile id) must reach `Minimap` (today only `kindColors` does: `startup_assets.hpp:32`, `match_screen.hpp:59`, `Minimap` ctor `minimap.hpp:162`). Add `tileColors` there.
- Mean-colour rule for a look: `baseTile` colour with rotation irrelevant. Layers: decision needed (see questions).
- Light per tile instead of per vertex: Remake uses `RenderLight` of the tile; ours uses `render::vertexLight` per vertex (minimap.cpp:285-287). A flat tile needs a single light: mean of its 4 corners, or the tile's NW vertex. Fog: `fogLevels` per vertex (needs one per tile: min or mean of 4 corners; Remake `fow` is per tile).
- Water: tile mean already contains water; `kindWater` only feeds `vertexLight`'s `water` flag.
- `renderMinimap` rewrite replaces the per-pixel bilinear loop by `fillTile` (already exists, minimap.cpp:323-353, in an anonymous namespace after `renderMinimap`; move it up) per tile of the frame: also fixes edge tiles drawn per frame pixel rounding (same helper as objects, so tile squares and object squares align).
- Tests: `tests/game/` minimap tests that assert bilinear pixels (grep `renderMinimap` in `tests/`) will change; not examined here.

## M7 Classic mode, spectator whole map

Excerpts of `m5-m7-map.md:196-290` re-verified:

- **Still holds, lines unchanged:** `GameplaySettings` (`src/data/include/kr/data/settings.hpp:54-58`, `autosave` only, member at :84); read `settings.cpp:81`, write `settings.cpp:129-131`; form rows `options_page.cpp:94-99` (`m_autosave` at :95), handler `options_page.cpp:161-162`, member `options_page.hpp:48`; own texts last id `kOwnTextBase + 7` (`own_texts.hpp:26`), next free `+8`; `Shell::currentFrame` pushes live settings `shell.cpp:195-199` (`setScrollSpeed` at :198); `GameUi::draw` `m_list.image(...)` now `game_ui.cpp:196`.
- **Changed lines:** `MatchScreen` key now `match_screen.cpp:461-468` (`.wholeMap = false` at :468); `rebuild` now `minimap.cpp:479-501`: `whole = key.wholeMap || key.hand >= sim::kMaxPlayers` at :484 (was 334), frame reset on hand or wholeMap change :481-483, fog levels only when `!whole` :491-493; `renderMinimap` black clear now :267-270 (alpha 255).

```cpp
// minimap.cpp:481-493
if (!m_key || m_key->hand != key.hand || m_key->wholeMap != key.wholeMap) { m_frame.reset(); }
const bool whole = key.wholeMap || key.hand >= sim::kMaxPlayers;
const ExploredBox box = whole ? ExploredBox{} : exploredBox(world.fog().exploredBits(key.hand), seen.width, seen.height);
m_frame = nextFrame(m_frame, box, seen.width, seen.height, m_settings, whole);
m_fit = fitFrame(*m_frame, key.imageSize);
FogBuffers fog;
if (!whole) { buildFogVertices(world.fog(), key.hand, seen.width, seen.height, fog); }
```

- **Resolved (was "not verified"): transparent bands blend.** The UI image is a premultiplied textured run: `src/render/src/ui_renderer.cpp:111-112` (`fragColour = vec4(image.rgb * image.a, image.a)`) and `:279` (`textured(RunBlend::Premultiplied, ..., kImage, ...)`), blend ONE, ONE_MINUS_SRC_ALPHA (:611). So alpha 0 in the bands shows the sidebar texture through; no UI change.
- **New dependency with M2b/M8:** classic ("frame = whole map" with bands) vs fog: `rebuild` conflates `whole` (frame) with "no fog" and "unfiltered objects" (`paintObjects` gets `whole` as `unfiltered`, :499). Classic must keep fog and object filters; spectator (hand >= kMaxPlayers) must drop both. Separate two flags: `frameWhole` and `unfiltered`. Also `m_frame.reset()` keyed on `wholeMap` only.
- **Spectator** unchanged: only `localHand >= sim::kMaxPlayers` (`game_input.cpp:354` uses the same test for M6; `minimap.cpp:484`). No flag exists.
- **Transparent bands, where alpha lives:** `renderMinimap` pre-fills alpha 255 over the whole image (267-270); bands = pixels outside `[offset, offset+draw)` (`fitFrame` 112-122). Set alpha 0 for them. In classic mode with a non-square map, bands exist too.
- Setting plumbing unchanged: `data::GameplaySettings` + `settings.cpp` read/write + `options_page.{hpp,cpp}` row + own text + `ui_texts.json` + `Shell::currentFrame` push + `MatchScreen::setMinimapClassic` + `key.wholeMap` (or a new `classic` key field).

## M8 Camera bound to the frame

**Current clamp** (`src/game/src/camera.cpp:38-57`, `200-203`; used `game_input.cpp:98, 313, 609`, `updateCamera` `camera.cpp:236`):

```cpp
// camera.cpp:38-57
// Half the shown extent along one axis, in tiles: half the view, or half the map when it fits.
float halfExtent(int viewPixels, float pixelsPerTile, float mapTiles) noexcept {
    return std::min(static_cast<float>(viewPixels) * 0.5F / pixelsPerTile, mapTiles * 0.5F);
}
void clampCentre(Camera& camera, const CameraMap& map, render::Viewport view) noexcept {
    const float pixelsPerTile = camera.pixelsPerTile();
    const auto width = static_cast<float>(map.width);
    const auto height = static_cast<float>(map.height);
    const float halfX = halfExtent(view.width, pixelsPerTile, width);
    const float halfY = halfExtent(view.height, pixelsPerTile, height + map.topPad);
    camera.centreX = clampAxis(camera.centreX, halfX, width - halfX);
    camera.centreY = clampAxis(camera.centreY, halfY - map.topPad, height - halfY);
}
// camera.cpp:200-203
void clampCamera(Camera& camera, const CameraMap& map, render::Viewport view) noexcept {
    camera.zoom = clampZoom(camera.zoom, map, view);
    clampCentre(camera, map, view);
}
```

- `CameraMap {width, height, topPad}` (`camera.hpp:49-53`), `GameInput::m_cameraMap` (`game_input.hpp:239`), built `game_input.cpp:90` and refreshed by `onTerrainHeightChanged` (:149-151). `minZoom` (`camera.cpp:184-192`) also uses map and topPad: zoom unchanged per spec, so leave it on the whole map.
- The current clamp bounds the whole view to the map (view edges stay inside, map centred when it fits); M8 changes it to bounding only the **centre** to the frame: `centreX in [frame.x, frame.x + frame.width]`, same for Y. Edge: the view may then show space past the map edge, which is already black (below). Whether the bound is inclusive of the frame's far edge (tile coordinates are tile units, frame is `[x, x+w)`) and the topPad rule for the top edge must be decided.
- Caution: `halfExtent` is used only in `clampCentre`; replacing it with a frame-based clamp removes `topPad` from the clamp (still needed in `minZoom`).

**Frame rect.** `Minimap::m_frame` / `fit().frame` (`MinimapFrame{x,y,width,height}` in tiles, `minimap.cpp:20-22,91-110`), recomputed only in `Minimap::rebuild`, itself triggered by key changes: 10-tick bucket, hand, fog mode, UI scale, window size, image size (`match_screen.cpp:461-469`), so it lags the explored area by up to 10 ticks and is not available before the first rebuild in `GameInput` constructor. `GameInput` already holds a pointer to the fit: `setMinimapFit(const MinimapFit*)` (`game_input.hpp:131-133`, set in `match_screen.cpp:215`; `m_minimapFit` `game_input.hpp:272`; null until set, `imageSize > 0` check at `game_input.cpp:337`). So the camera can get the frame: pass `std::optional<MinimapFrame>` into `clampCamera` (new parameter or a `CameraMap` frame field `{x0,y0,x1,y1}` set per frame from `m_minimapFit->frame` before `updateCamera`; `game_input.cpp:1083`). `camera.cpp` must not include `minimap.hpp` (game_input.hpp does): add a plain rect to `CameraMap` or a new `CameraBounds` struct.
- Frame growth is monotone (`nextFrame` joins `current` with the grown frame, `minimap.cpp:105-109`), so the limit never shrinks; reset only on hand or wholeMap change (:481-483), plus whole-map: frame = `{0,0,w,h}`.

**Band click clamp** (`minimap.cpp:146-159` `minimapAimTile`, used `game_input.cpp:340-353`):

```cpp
// minimap.cpp:146-159: pixel clamped into the drawn area [offset, offset+draw), then tile clamped to the map
const MinimapPoint tile = pixelToTile(fit, {clampPixel(pixel.x, fit.offsetX, fit.drawWidth),
                                            clampPixel(pixel.y, fit.offsetY, fit.drawHeight)});
return { std::clamp<std::int64_t>(tile.x, 0, mapWidth << bits), std::clamp<std::int64_t>(tile.y, 0, mapHeight << bits)};
```

  So a band click aims at the nearest frame edge, in tile units `[frame.x, frame.x+width) - 1/65536`. `centreCamera` (`game_input.cpp:310-314`) then calls `clampCamera` (the whole-view clamp today). M8's centre clamp to the frame agrees with it: the aim point is inside the frame by construction, so the minimap click is no longer overridden by the view-extent clamp. The right-click walk uses the same aim, clamped to the map tile range (:354-359).

**Main view beyond the map edge.** `MatchScreen::render` clears the framebuffer to opaque black `glClearColor(0,0,0,1); glClear` (`match_screen.cpp:442-443`) and the terrain renderer draws only the uploaded map quads (`TerrainRenderer::draw`, terrain_renderer.hpp:132-134); so off-map is black, as unexplored (matches the owner's test noted in `minimap.md:90`). With the centre clamp, tiles beyond the map edge simply stay black. Objects (units, houses, trees) beyond the edge do not exist. Selection frames, decals and UI do not need changes. Check: the fog texture past the map edge (vertex size only), edge-scroll and drag use `clampCamera` (`camera.cpp:236`), so one change covers them. Fog "unexplored" is drawn black by the shader (`fog_shading.hpp`, not read).
- The minimap view rectangle already clips to the drawn area: `minimapViewEdges` (`minimap.cpp:161-204`), fed `visibleTiles` (`match_screen.cpp:478-484`).
- Wheel zoom around the pointer keeps the point under the pointer (`zoomAround`, `camera.cpp:59-70`) then `clampCamera`.

**Design findings M8.**

- Order problem: `MatchScreen::render` rebuilds the minimap after `GameInput::update` of the same frame (render happens after update), so the frame used in `updateCamera` is the previous rebuild's; one-frame/10-tick lag in the limit is invisible (the frame is monotone) but the first frame has no fit: fall back to the whole-map bound.
- With the whole view no longer bounded, `minZoom` (whole map fits the view) still prevents zooming out beyond the whole map, but at max zoom-out the map is not centred any more when the frame is the whole map: the centre clamp to `[0, w]` and the view bigger than the map shows the map off-centre. Decide: keep the centre clamp only (spec) or also centre when the map fits (old behaviour).
- Ties M2b/M7: classic and spectator pass the whole-map frame; M7's `frameWhole` flag decides.
- Tests: `tests/game/camera*` cases of `clampCamera` change (grep before editing).

## Open questions

1. M2b layers: colour a transition tile by base tile only (Remake-like, simplest) or composite the mean with the layers' kind colours (mask coverage needed)?
2. M2b: expose `TerrainRenderer::looks()` (render module change, GL-free accessor) or recompute via `computeTileLooks` in game (needs style, saved look and seed passed into the match)?
3. M2b: per-tile light and fog from the 4 corners (mean? min for fog?) since `buildFogVertices` is per vertex.
4. M8: far-edge inclusion and the topPad (hills lifted above row 0) in the centre bound; keep the map centred when the view exceeds the map?
5. M7/M8: new `frameWhole` and `unfiltered` flags split in `Minimap::rebuild`, as M7 needs fog in classic.

## Slices

| Slice | Files | Lines | Overlaps |
|---|---|---|---|
| M2b | `src/game/src/minimap.{hpp,cpp}`, `terrain_renderer.{hpp,cpp}` (looks accessor) or `game_session`, `startup_assets.{hpp,cpp}`, `match_screen.{hpp,cpp}` (colours/looks into Minimap) | ~100 | M7 (`renderMinimap` band alpha, `rebuild`), M8 none |
| M7 | `data/settings.hpp`, `settings.cpp`, `own_texts.hpp`, `assets_src/texts/ui_texts.json`, `menu/options_page.{hpp,cpp}`, `game/shell.cpp`, `match_screen.{hpp,cpp}`, `minimap.cpp` | ~60-80 | M2b (`renderMinimap`, `rebuild`), M8 (whole-map frame) |
| M8 | `game/src/camera.cpp`, `camera.hpp`, `game_input.{hpp,cpp}`, `match_screen.cpp`; terrain render unchanged | ~50-70 | M7 (frame = whole map), `tests/game` camera cases |
