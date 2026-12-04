# Minimap M3 and M4 code map

Pinned to HEAD `8bdedbb` (main). Excerpts are verbatim, trimmed. Paths relative to the repo root.

## M3 topics

### Minimap public API

`src/game/src/minimap.hpp:49-73,102-123` (fixed point 1/65536; pixel centre = index + 0.5; not clamped, the caller clamps)

```cpp
inline constexpr std::int32_t kMinimapFractionBits = 16;
struct MinimapPoint { std::int64_t x = 0; std::int64_t y = 0; };
struct MinimapFit { MinimapFrame frame; std::int32_t imageSize = 0;
    std::int32_t offsetX = 0; /* drawn area inside the image, px; the rest is band */ std::int32_t offsetY = 0;
    std::int32_t drawWidth = 0; std::int32_t drawHeight = 0; };
[[nodiscard]] MinimapPoint pixelToTile(const MinimapFit& fit, MinimapPoint pixel) noexcept;
[[nodiscard]] MinimapPoint tileToPixel(const MinimapFit& fit, MinimapPoint tile) noexcept;
class Minimap { ...
    [[nodiscard]] const MinimapFit& fit() const noexcept { return m_fit; }
    [[nodiscard]] std::span<const std::uint8_t> rgba() const noexcept { return m_image; } };
```

Pixels are image pixels (imageSize = 176 * rasterFactor), not logical. The fit exists only after the first `rebuild`
(`m_fit` default: imageSize 0).

### Draw: where the overlay goes

`src/game/src/game_ui.cpp:191-208` (`m_list` is a `UiDrawList`, logical pixels; `GameUi::draw` has no minimap input today)

```cpp
m_list.clear();
const std::int32_t height = framebuffer.height * 100 / m_scale; // logical, the UI's pixels
m_panel.relayout(height);
m_panel.draw(m_list, height);
m_list.image({kMinimapX, kMinimapY, kMinimapSize, kMinimapSize});
if (march) { ... m_list.sprite(image); }
m_renderer.draw(m_list, framebuffer, m_scale);
```

The overlay goes right after `m_list.image(...)`, before the march sprite. Primitives exist
(`src/render/include/kr/render/ui_draw_list.hpp`): `fillRect(UiRect{x,y,width,height,UiColor,UiBlend})`,
`line(UiLine{x0,y0,x1,y1,color,blend})` (:115), `pushScissor/popScissor`. `widgets.cpp:1289-1299` draws a 1 px Frame
as four `fillRect(..., 1, color)`; the same works for the rectangle. All logical px (1 logical = 1 image px at
scale 100, 2 at >100, so the rectangle is drawn at logical resolution, edges at most 0.5 image px off).
`GameUi` (`game_ui.hpp:88-93`) needs a setter such as `setMinimapView(optional<rect>)` or a `draw` parameter; the rect
in image pixels is converted to logical by `/ rasterFactor(m_scale)`.

`MatchScreen::render` (`src/game/src/match_screen.cpp:461-476`) owns the `Minimap` (`m_minimap`, member
`match_screen.hpp:145`, ctor `match_screen.cpp:84`) and is the only caller:

```cpp
if (m_minimap.needsRebuild(key)) {
    m_minimap.rebuild(world, m_session.seenTerrain(), key);
    m_ui->setMinimapImage(key.imageSize, m_minimap.rgba());
}
m_ui->draw({size.width, size.height}, m_input.march().image());
```

The rectangle must be computed here every frame (after `m_session.draw`, with `m_input.camera()` and `m_map`), outside
the `needsRebuild` branch, and pushed to `m_ui` before `draw`.

### Camera: visible tile rect

`src/game/include/kr/game/camera.hpp:31-46` (`centreX/centreY` in tile units, `pixelsPerTile()`; no visible-rect function
exists). The only precedent for the flat view rect, `src/game/src/match_screen.cpp:364-370` (alerts; "hills lifting tiles
into view are not counted"):

```cpp
const float halfWidth = static_cast<float>(m_map.size.width) * 0.5F / camera.pixelsPerTile();
const float halfHeight = static_cast<float>(m_map.size.height) * 0.5F / camera.pixelsPerTile();
const AlertView view{.x0 = camera.centreX - halfWidth, .y0 = camera.centreY - halfHeight,
                     .x1 = camera.centreX + halfWidth, .y1 = camera.centreY + halfHeight};
```

`m_map.size` is the map view in framebuffer px (`map_view.hpp:15-18`, `MapRect{x, Viewport size}`). The rectangle uses the
same formula (a shared helper would serve both; M3 may add it to `camera.hpp`).

### Camera: centring on a tile

No public API; `GameInput::camera()` is `const` (`game_input.hpp:127`). The precedent writes the member and clamps,
`src/game/src/game_input.cpp:305-309`:

```cpp
// A tile i spans [i, i + 1), so its centre is i + 0.5.
m_camera.centreX = static_cast<float>(entranceX) + 0.5F;
m_camera.centreY = static_cast<float>(entry.pos.y) + 0.5F;
clampCamera(m_camera, m_cameraMap, map.size);
```

`clampCamera(Camera&, const CameraMap&, render::Viewport)` (`camera.hpp:67`) clamps zoom, then the centre
(`camera.cpp:49-57`: each axis keeps the view on the map plus `topPad`; a map that fits is centred). A new
`GameInput::centreCamera(float x, float y, const MapRect&)` is the natural seam; the minimap converts the click to a
tile position first and clamps it to the map (`0..width`, `0..height`) before the camera clamp.

### Input path and capture

`GameInput::update` (`src/game/src/game_input.cpp:101-129`) -> `updateUi` (:312-) -> `panel->update(input, ...)`
(:331), `m_wheelOnMinimap = update.overMinimap` (:332). `updateWorld` and the world pick run only with
`!mouseCaptured`. `PanelUpdate` (`src/game/include/kr/game/panel_ui.hpp:57-62`):

```cpp
bool captured = false;     // pointer over a control or in the panel column (x < 224), or a press that began on a control
bool overMinimap = false;  // captured, but the wheel still belongs to the map zoom
```

`PanelUi::update` (`src/game/src/panel_ui.cpp:644-677`): the whole x < 224 column is captured, so a press on the minimap
never reaches the world. `overMinimap` is computed in framebuffer px with `factor = m_scale / 100`:

```cpp
result.overMinimap = input.pointerInside() &&
                     pointer.x >= static_cast<float>(kMinimapX) * factor &&
                     pointer.x < static_cast<float>(kMinimapX + kMinimapSize) * factor && ... (same for y)
```

`PanelUi` has no held-pointer state of its own. Models for a drag:
- `UiTree::update`, `src/ui/src/widgets.cpp:537-561` (track bar): press in the strip sets `m_pressed`, then
  `input.wasPressed(Left) || input.isDown(Left)` updates the value every frame; `m_pressed` is dropped on
  `input.focusLost()` (:526-528) and on release; the logical pointer is `floor(pointer) * 100 / m_pointerScale` (:533).
- Input edges (`src/platform/include/kr/platform/input.hpp:118-137`): `isDown/wasPressed/wasReleased(MouseButton)`; a tap
  shorter than a frame reports pressed and released while `isDown` is already false (press must act on `wasPressed`).

So M3 needs: `PanelUpdate` fields (e.g. `minimapPress`/`minimapHeld` with the pointer in image px, or a
`std::optional<MinimapPoint>`), a `bool m_minimapDrag` in `PanelUi` or `GameInput` (start on `wasPressed(Left)` over the
image, keep while `isDown(Left)` even when the pointer leaves it, clear on release/`focusLost`), and the conversion in
`GameInput`, which owns the camera and the `Minimap` fit would reach it via a parameter (`Minimap` lives in
`MatchScreen`).

### Paused

`match_screen.hpp:98-115`: `PauseSource::Key` (P) stops the sim but does not block input (`blocksInput(Key)` is false), so
`GameInput::update` runs fully: panel, click and drag work, and the camera moves. `Hold` and `Results` freeze input:
`GameInput::update` (`game_input.cpp:104-107`) calls `updateFrozen`:

```cpp
void GameInput::updateFrozen(const platform::Input& input, float seconds, const MapRect& map, PanelUi* panel) {
    if (panel != nullptr) { static_cast<void>(panel->update(input, false)); } // its buttons ... order nothing
    ... m_camera.dragging = false; ...
    // The pointer is over the pause overlay, and the overlay is not the map's edge: no edge panning.
    updateCameraStep(input, seconds, map, true, std::nullopt);
}
```

The overlay is drawn from `render()` every frame regardless, so the rectangle follows the camera in both. In `updateFrozen`
the panel result is discarded, so no minimap click acts there (a popup is open; consistent with "its buttons order
nothing"). The M-slice decision is only whether a click acts in frozen mode; the natural answer is no.

## M4 topics

### Light formula (GLSL)

`src/render/src/terrain_shaders.hpp:68-82` (vertex stage; the C++ twin takes `heights`, the map size and a water flag)

```glsl
float lightAt(ivec2 vertex) {
    if (vertex.x == 0 || vertex.y == 0 || vertex.x == uMapSize.x || vertex.y == uMapSize.y) { return -1.0; }
    float slope = heightAt(vertex) - (heightAt(vertex + ivec2(0, 1)) + heightAt(vertex - ivec2(1, 0))) * 0.5;
    float light = clamp(slope / 37.4, -1.0, 1.0);   // 22 * 17 / 10 (ADR-0004 point 10)
    if (isWater(vertex)) { light = clamp(light * 1.3 + 0.1, -1.0, 1.0); }
    return light;
}
```

`isWater(vertex)` (:64-66) reads the water bit of the **tile look's base tile** with that vertex as the tile's NW corner:
`tileInfo(texelFetch(uAppearance, tile, 0).r & 0x3FFu) & 1u`. The fragment stage maps light through `lightCurve`
(:128-132, multiplicative, deviation #8) which the minimap does not use; the minimap adds `round(light * 64)` per channel
(design, Remake `MG:133`).

### Fog shade (GLSL string)

`src/render/src/fog_shading.hpp:15-25` (a `std::string` function, `kFogGreyLevel` from `terrain_renderer.hpp:33` = 128)

```cpp
return "const float kFogGrey = " + std::to_string(static_cast<int>(kFogGreyLevel)) + ".0 / 255.0;\n"
       "const float kFogGreyBrightness = 0.6;\n"
       "const float kFogGreySaturation = 0.5;\n"
       "vec3 fogShade(vec3 colour, float explored, float visible) {\n"
       "    float luma = dot(colour, vec3(0.299, 0.587, 0.114));\n"
       "    vec3 grey = mix(vec3(luma), colour, kFogGreySaturation) * kFogGreyBrightness;\n"
       "    float share = explored > 0.0 ? clamp(visible / explored, 0.0, 1.0) : 0.0;\n"
       "    return explored * mix(grey, colour, share);\n}\n"
```

### Shader assembly: can constants come from C++?

Yes, already done. `src/render/src/terrain_renderer.cpp:44-53` builds a preamble with `std::to_string` consts
(`kTileTexels`, `kTexelsPerHeight`, ...) prepended to every stage, and :324-328 links
`{preamble, kTileInfo, kTerrainVertex}` / `{preamble, kTileInfo, fogShading, kTerrainFragment}`
(`sprite_renderer.cpp:427` also uses `fogShadingGlsl()`). The light function is a raw string `kTerrainVertex`
(`inline constexpr const char*`); `37.4`, `1.3`, `0.1` and `-1.0` are literals there. To share: a public header in
`src/render/include/kr/render/` with `constexpr` constants/functions (light, `fogShade` on `float`) plus a
`lightGlsl()`/`fogShadingGlsl()` that formats the same constants into the string (precedent above); `game` links `render`
(`fog_texture.cpp:2` includes `kr/render/terrain_renderer.hpp`). Edits: `fog_shading.hpp` (move constants out, keep the
GLSL body), `terrain_shaders.hpp` (the literals become named consts from the preamble or a new string), `terrain_renderer.cpp`
preamble. The GLSL `fogShade` takes explored/visible coverages 0..1; for a vertex level L (0, 128, 255) the C++ twin uses
`explored = L > 0`, `visible = L == 255`, or the `corners` mix used in `fogAtPoint` (`fog_shading.hpp:31-33`).

### Per-vertex data for the light

- Height: `sim::TerrainView::heights`, per vertex, row-major `(W+1)*(H+1)`, 0..255 (`terrain.hpp:123-150`); the minimap
  already receives the hand's view `seen` (`SeenTerrainView::view`, which overlays remembered `SeenVertex{vertex, height,
  kind}`, `fog.hpp:96-102`), so remembered height needs no extra work. `renderMinimap` uses `terrain.vertexIndex(x, y)`;
  the neighbours of an interior vertex `(x,y+1)`, `(x-1,y)` are always valid, edge vertices return -1 before reading.
- Water: no flag is in `TerrainView`. Options: per-kind `water` from `data::TerrainKindInfo::water`
  (`src/data/include/kr/data/terrain_kinds.hpp:38`, indexed by kind, `assets.sim.terrainKinds` lives for the whole run)
  as a vector like `kindColors`; exact parity needs the tile look base (see findings).
- Edge: vertex `x == 0 || y == 0 || x == width || y == height`.

### Fog per vertex for the local hand

`src/game/include/kr/game/fog_texture.hpp:11-25` / `src/game/src/fog_texture.cpp:9-46`:
`buildFogVertices(const sim::FogState&, std::uint8_t hand, width, height, FogBuffers&)` fills `vertices` (RG8, R =
level 0 unexplored / `kFogGreyLevel` explored not visible / 255 visible, per vertex, minimum over the touching tiles, :35-45).
It is called by `GameSession::updateFog` (`game_session.cpp:146-157`) into private `m_fog`; no public accessor, and the
buffers then go through the fog animation (`m_fogShown`). The minimap can call `buildFogVertices(world.fog(), hand, ...)`
itself in `rebuild` (cost: `isVisible` + `isExplored` per tile, W*H, plus four reads per vertex, once per 10 ticks), or
`GameSession` can expose `fogBuffers()`. Classic mode: `isVisible` means explored, so no grey. A hand >= `kMaxPlayers`
is all visible (`fog_texture.hpp:23`).

Note: the header comment (:21-23) says "highest level"; the code takes the **minimum** (`std::min`, :40).

### Where shading goes in `renderMinimap`

`src/game/src/minimap.cpp:175-218`: `vertexColor(x, y)` (:185-190) returns the kind colour of one vertex; the per-pixel
loop (:193-216) bilinear-mixes four `vertexColor`s with 8-bit weights `fx, fy`. Shading per vertex has two places:
- per vertex before mixing: `vertexColor` returns `colour + round(light(x,y) * 64)`, then fog-shaded by that vertex's
  level, so the existing bilinear mix blends lit colours (smooth, matches Remake's per-tile light and the main view's
  corner lights); or
- after mixing, applying light and fog interpolated per pixel (as the main view does for fog).

The first is smaller and keeps the loop. It needs new inputs: fog levels (vector, `(W+1)*(H+1)`), a per-kind water flag, and
the height span (already in `terrain`). `renderMinimap(terrain, kindColors, fit)` (`minimap.hpp:85-87`) gets a shading
parameter struct; `Minimap::rebuild` (:228-240) builds the fog levels from `world.fog()` and `key.hand`; the ctor
(`minimap.hpp:104`) takes the water flags (`MatchScreen` host, `match_screen.cpp:84` passes `host.kindColors`;
`startup_assets.hpp:30` is where `kindColors` is stored).

## Design findings

- **Water parity.** The shader's water flag is the water bit of the tile's *look base tile* (layered/combo tiles pick the
  lowest-order corner kind, `terrain_appearance.cpp`), not of the vertex's kind. A per-kind flag differs only on shore
  transition tiles (a vertex of kind water whose tile base is another kind and vice versa). Exactness would need `tileLook`
  per tile (render + saved looks) in `game`, which is heavy; the kind flag is a close approximation. A test pinning
  "C++ light against the shader's numbers (edge, water)" (design, Tests) can only pin the formula, with the water flag as
  input. Decision for the orchestrator: accept kind-level water.
- **Edge light vs Remake ring.** Design: map edge -1 as in the main view. Remake's outer ring is black (`fow` is 0 outside
  1..map-1, research minimap.md:70-72), not "colour - 64". With -1 we show the ring darker, not black; minor, and it follows the
  main view as the design says. Unexplored ring tiles are black anyway via fog.
- **Light curve differs.** The main view applies `lightCurve` multiplicatively (deviation #8), the minimap additively
  `round(light * 64)` (Remake). Only the *light value* and `fogShade` are shared, not the curve; the shared header must
  not pull `lightCurve` in. Design wording ("the light formula") already means the value.
- **Fog is the animated texture in the main view, discrete in the minimap.** Main view shows `m_fogShown` (animation,
  `game_session.cpp:162`); the minimap rebuilt every 10 ticks uses the discrete levels. Close enough, remembered grey and
  visible plain match at rest. Rebuild key already covers the tick bucket; under dynamic fog the 10-tick image lags 0..9 ticks.
- **`fogShade` signature.** The GLSL form takes coverages 0..1, with `explored * ...` (black at 0). A C++ twin takes the
  level (0/128/255) and maps as above; the grey look is `kFogGreyBrightness 0.6`, `kFogGreySaturation 0.5`, both floats in
  the GLSL string, and `kFogGreyLevel` lives in `terrain_renderer.hpp`, so the shared header must also own or include that.
- **P pause does not freeze input** (`blocksInput(Key)` false): minimap click and drag act while paused by P, and the camera
  moves. Only the popup and results pause use `updateFrozen`, where the panel result is dropped.
- **No camera centring API**; `GameInput::camera()` is const. M3 adds a `GameInput` method (precedent :305-309) and a
  visible-rect helper (precedent `match_screen.cpp:364-370`). The flat rect ignores hill lift, as the alerts do.
- **Overlay resolution.** The list is logical px, the image is `176 * rasterFactor` px; the 1 px rectangle is a logical pixel
  (2 physical at scale 200). Edges clip with a scissor to the 176x176 box if the rectangle is partly outside the frame.
  The design says an outside edge is not drawn, so per-edge tests against the fit's drawn area are needed rather than a scissor.
- **Panel capture.** The press/drag is already captured by the x < 224 column, so no change to `captured`; the pointer to
  image-pixel conversion must use the same `factor` as `overMinimap` (`m_scale / 100`, framebuffer px) and `imageSize / 176`.
- **No tests of PanelUpdate through input exist for minimap yet**: `tests/game/panel_ui_test.cpp` and
  `group_panel_spec_test.cpp` mention `PanelUpdate`; the click-to-tile mapping (pixel to tile, clamped, bands) fits a pure
  function test beside `fitFrame` tests.

## Files per slice

- **M3**: `src/game/src/minimap.{hpp,cpp}` (optional helper: pointer to clamped tile, rect mapping),
  `src/game/include/kr/game/panel_ui.hpp` + `src/game/src/panel_ui.cpp` (press/held fields), `src/game/src/game_input.{hpp,cpp}`
  (centre method, drag state, routing), `src/game/src/game_ui.{hpp,cpp}` (overlay draw + setter),
  `src/game/src/match_screen.cpp` (rect per frame, fit to input), `src/game/include/kr/game/camera.hpp` + `camera.cpp` (visible
  rect helper, optional), `tests/game/minimap_*_test.cpp`.
- **M4**: new public header in `src/render/include/kr/render/` (light and fog constants/functions), `src/render/src/fog_shading.hpp`,
  `src/render/src/terrain_shaders.hpp`, `src/render/src/terrain_renderer.cpp` (preamble), possibly
  `src/render/src/sprite_renderer.cpp` (uses `fogShadingGlsl`), `src/game/src/minimap.{hpp,cpp}`,
  `src/game/src/match_screen.{hpp,cpp}` / `startup_assets.{hpp,cpp}` (water flags), `src/render/CMakeLists.txt` if headers are
  listed, `tests/render` or `tests/game` for the light function.
- Overlap: `src/game/src/minimap.{hpp,cpp}` and `match_screen.cpp` in both; run M3 and M4 sequentially.
