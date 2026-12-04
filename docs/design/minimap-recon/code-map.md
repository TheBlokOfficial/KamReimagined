# Minimap code map

Pinned to commit 0ca8462. Our code only; Remake not read. Partial: the house footprint API, the owner-hand colour
accessors at runtime and the GameUi draw body were not read to the end (marked "not verified").

## 1. Left panel layout, drawing, input

`src/game/include/kr/game/panel_layout.hpp:15-35` (panel is 224 px wide; top image 407 covers y 0..200, swords 554 at
y 200; tab row at y 190 or 368)

```cpp
inline constexpr std::int32_t kPanelWidth = 224;
inline constexpr std::int32_t kSidebarTopSprite = 407;
inline constexpr std::int32_t kSidebarSwordsSprite = 554;
inline constexpr std::int32_t kSidebarSwordsY = 200;
```

Why: Remake's minimap area (10,10,176,176) lies inside the 407 image; no minimap control exists yet (grep "minimap"
in `src` finds only a comment).

`src/game/src/panel_ui.cpp:14-27` (the panel is a `ui::UiTree`; layers are added in draw order, so a minimap control
is added right after the 407 image, before the tabs)

```cpp
PanelUi::PanelUi(ui::UiAssets assets, data::LocalizedTexts texts)
    : m_tree(std::move(assets)), m_texts(std::move(texts)) {
    m_tree.addImage({0, 0, kPanelWidth, kSidebarSwordsY}, m_tree.gui(kSidebarTopSprite));
    m_swords = m_tree.addImage({0, kSidebarSwordsY, kPanelWidth, 168}, m_tree.gui(kSidebarSwordsSprite));
    m_bottom = m_tree.addImage({}, m_tree.gui(kSidebarBottomSprite));
```

Why: where a minimap control and its hit box would be created; coordinates are logical UI pixels (framebuffer * 100 /
scale).

`src/ui/include/kr/ui/widgets.hpp:78-93` (control kinds; `Chart` is the only one with custom geometry, drawn from
`UiTree::chart` state; there is no raster/texture kind)

```cpp
enum class ControlKind : std::uint8_t { Panel, Image, Button, Bevel, Label, PercentBar, ImageStack, Frame,
    TrackBar, ColumnList, Radio, Dropdown, Checkbox, Chart };
```

Why: a minimap needs a new kind or a draw hook; `Frame` (1 px outline, never takes the pointer) is reusable for the
view rectangle.

`src/game/src/panel_ui.cpp:644-668` (input routing: the whole x < 224 column is "captured", so the map never sees a
click there; clicks on controls come back as `UiClick` by control id)

```cpp
PanelUpdate PanelUi::update(const platform::Input& input, bool armyKeys) {
    const ui::UiUpdate update = m_tree.update(input);
    ...
    result.captured =
        update.captured ||
        (input.pointerInside() && input.pointer().x < static_cast<float>(kPanelWidth * m_scale / 100));
```

Why: minimap click or drag handling goes here or in a new `PanelUpdate` field (like `scrollClicked`); the pointer
reaches the tree mapped by the scale (`setScale` -> `setPointerScale`), so a drag needs the held-button state, not only
completed `UiClick`s.

`src/game/src/game_input.cpp:560-568` (existing "jump the camera" action from the panel: sets the centre and clamps)

```cpp
if (update.scrollClicked) {
    ...
    if (const auto point = session.unitMapPoint(shown)) {
        m_camera.centreX = point->first;
        m_camera.centreY = point->second;
        clampCamera(m_camera, m_cameraMap, map.size);
    }
}
```

Why: the pattern to copy for minimap clicks (a view action, not a command, so nothing enters the sim).

`src/render/include/kr/render/ui_draw_list.hpp:154-176` (the UI draw list: commands in order)

```cpp
using UiCommand = std::variant<UiRect, UiSprite, UiGlyph, UiLine, UiQuad, UiPushScissor, UiPopScissor>;
```

Why: everything the UI can draw; see section 2.

`src/game/src/game_ui.cpp:191-206` (frame draw: panel into a draw list, march image, then one `UiRenderer::draw`;
lines 191, 195, 196, 206 read, body between not verified)

```cpp
void GameUi::draw(render::Viewport framebuffer, const std::optional<MarchImage>& march) {
    m_panel.draw(m_list, height);
    ...
    m_renderer.draw(m_list, framebuffer, m_scale);
```

Why: the single place where a minimap texture could be drawn after the panel list, or a new command added to the list.

`src/game/src/match_screen.cpp:455-462` (world then UI, each with its own viewport; the world viewport is the map rect
right of the panel)

```cpp
m_session.draw(m_map, m_input.camera().terrainCamera(), ...);
// After the world, with its own whole-window viewport.
if (m_ui) { m_ui->draw({size.width, size.height}, m_input.march().image()); }
```

Why: the render order; a minimap refreshed every 10 ticks would be built in `GameSession` (it owns world, fog and
seen view) and handed to the UI.

`src/game/src/match_screen.cpp:45-49` and `:396-407` (layout per frame: `m_map` is the window minus `kPanelWidth *
scale / 100`)

```cpp
MapRect makeMapRect(platform::FramebufferSize framebuffer, bool hasUi, int scale) {
    return hasUi ? mapRect(framebuffer, kPanelWidth * scale / 100) : mapRect(framebuffer);
}
```

Why: line 362 is not a clip of the view but a comment above the alert-view rectangle computation (below); the minimap
area is not defined anywhere yet.

`src/game/src/match_screen.cpp:362-369` (the visible viewport in tile coordinates, flat, ignoring relief)

```cpp
const Camera& camera = m_input.camera();
const float halfWidth = static_cast<float>(m_map.size.width) * 0.5F / camera.pixelsPerTile();
const float halfHeight = static_cast<float>(m_map.size.height) * 0.5F / camera.pixelsPerTile();
const AlertView view{.x0 = camera.centreX - halfWidth, .y0 = camera.centreY - halfHeight,
                     .x1 = camera.centreX + halfWidth, .y1 = camera.centreY + halfHeight};
```

Why: the view rectangle for the minimap, ready-made (section 4).

## 2. Render API

No dynamic UI texture and no vertex-coloured UI mesh exist. Facts:

- `UiRenderer` samples only the atlas (`ui_renderer.hpp:35-38`, built once from RXX sprites); `UiQuad`/`UiRect` have one
  flat colour (`ui_draw_list.hpp:101-139`); `UiSprite` takes a texel rectangle and `lightness`/`teamColor`.
- Pixel-per-rect drawing would be 176x176 = 31k commands; not sensible. A raster needs a new command (RGBA image or
  texture id) in `UiDrawList` and `UiRenderer`.
- Precedents for the GL side: `glTextureSubImage2D` for partial uploads (`src/render/src/terrain_renderer.cpp:106`,
  `ui_renderer.cpp:492`) and an offscreen framebuffer for UI scaling (`ui_renderer.cpp:539-588`), i.e. both a
  CPU-filled texture and render-to-texture are already done in `render`.
- `TerrainRenderer` exposes `heightsTexture()` (R8UI per vertex) and `fogTexture()` (RG8, bilinear) for other passes
  (`terrain_renderer.hpp:117-130`); a GPU minimap pass could read both, but CPU fill is simpler and keeps the
  `SeenTerrainView` memory logic in one place.

`src/render/src/terrain_shaders.hpp:68-82` (relief light, shader only; no C++ copy)

```glsl
float lightAt(ivec2 vertex) {
    if (vertex.x == 0 || vertex.y == 0 || vertex.x == uMapSize.x || vertex.y == uMapSize.y) { return -1.0; }
    float slope = heightAt(vertex) - (heightAt(vertex + ivec2(0, 1)) + heightAt(vertex - ivec2(1, 0))) * 0.5;
    float light = clamp(slope / 37.4, -1.0, 1.0);
    if (isWater(vertex)) { light = clamp(light * 1.3 + 0.1, -1.0, 1.0); }
    return light;
}
```

Why: the formula to port to a CPU function (same inputs: vertex heights; border = -1). Then
`terrain_shaders.hpp:128-132` maps light to brightness: `clamp(round(floor(light*256) * 1.0625 - 16), 0, 255) / 255`.

`src/render/include/kr/render/terrain_appearance.hpp:52` (`baseTile(kind)` gives the tile id of a terrain kind;
`SeenVertex.kind` in `fog.hpp:96-102` is the remembered kind)

```cpp
[[nodiscard]] std::uint16_t baseTile(std::uint8_t kind) const noexcept { return entry(kind).tileId; }
```

Why: terrain kind -> tile id -> (sprite colour) for the per-corner colours.

## 3. Data sources

`src/game/src/seen_view.hpp:29-48` (the view the main map draws from: planes patched by the hand's memory)

```cpp
sim::TerrainView view(const sim::World& world) const;   // heights/kinds/objects/overlays/locks per tile or vertex
std::span<const sim::FieldEntry> fields(const sim::World& world) const;
```

Why: one source for heights, kinds, overlays (roads) and fields that matches the main view, live when the hand has no
entries (classic fog). `sim::TerrainView` is at `src/sim/include/kr/sim/terrain.hpp:123-150`: `heights`, `kinds`
(vertex arrays, `vertexIndex`), `objects`, `overlays`, `locks`, `tileBases`, `deposits` (tile arrays, `tileIndex`).

`src/sim/include/kr/sim/fog.hpp:139-158,175-198` (fog reads)

```cpp
[[nodiscard]] bool isExplored(std::uint8_t hand, TilePos tile) const noexcept;
[[nodiscard]] bool isVisible(std::uint8_t hand, TilePos tile) const noexcept; // classic: visible means explored
[[nodiscard]] bool isVertexLit(std::uint8_t hand, TilePos vertex) const noexcept;
std::span<const SeenHouse> seenHouses(std::uint8_t hand) const noexcept;  // other hands' houses, dynamic only
std::span<const SeenTile> seenTiles(std::uint8_t hand) const noexcept;
std::span<const SeenVertex> seenVertices(std::uint8_t hand) const noexcept;
```

Why: unexplored = black, remembered = grey, `SeenHouse{x, y, owner, type, buildState}` (`fog.hpp:57-71`) = enemy houses
from memory. Hand >= `kMaxPlayers` sees everything.

`src/sim/include/kr/sim/world.hpp:271-281` (`seenTile`, `seenVertex`, `playerTile` per hand/tile; `fog()` at :152)

Why: per-tile "what the hand believes", already blind-safe (no leak on unexplored tiles).

Enumeration (cheap, slot order, deterministic):

- Houses: `world.houses().forEachAlive([&](EntityId<House> id, const House& h){...})` (`pool.hpp:103-104,174-183`);
  `House{owner, x, y, type}` (`house.hpp:98-101`). Footprint cells come from the house type table
  (`data/house_types.hpp`); the exact footprint accessor was not verified.
- Units: `world.units().forEachAlive(...)`; `Unit{type, owner, tile, next, insideHouse}` (`unit.hpp:827-859`); animals are
  `owner == kNatureOwner` (255), `isAnimal(unit)` (`unit.hpp:35,949`); skip `insideHouse` and dying units
  (`isDeadOrDying`, :942). A unit is on a visible tile iff `fog().isVisible(hand, unit.tile)`.
- Cost: both pools are small next to the 1024x1024 maps; the per-pixel terrain fill dominates (up to 1M tiles, so
  refresh cost matters, see Design findings).

Colours:

- Hand colours: `std::array<data::Rgb8, kMaxPlayers>` in `ContentSession`-side structs (`match_assembly.hpp:24`,
  `original_map.hpp:160`, `save_file.hpp:45`); the match already carries them for flags and result charts
  (`ResultsCharts::colors`, `panel_ui.hpp:177`). Imported from `assets_src/players/player_colors.json`.
- Terrain "main colour": not present. `assets_src/terrain/terrain_kinds.json` has `baseTile` per kind but no colour;
  grep for mainColor/tileColor/animal colour in `src` finds nothing. Options: average of the 32x32 Tileset.rxx sprite
  pixels at load (`data::RxxSprite::rgba`, `rxx_file.hpp:47-59`, already loaded for `TerrainRenderer::create`), or an
  imported table. Animal minimap colours do not exist either (Remake `minimap.md:18` says animals have their own).

## 4. Camera

`src/game/include/kr/game/camera.hpp:29-46,65-67`

```cpp
struct Camera { float centreX, centreY; float zoom; ...; float pixelsPerTile() const noexcept; };
void clampCamera(Camera& camera, const CameraMap& map, render::Viewport view) noexcept;
```

Why: centre on a tile = set `centreX/centreY` (tile centre = `i + 0.5`, see `game_input.cpp:305-309`) then
`clampCamera(m_camera, m_cameraMap, map.size)`. Viewport in tiles = the rectangle at `match_screen.cpp:362-369` (flat,
without relief; `render::visibleTiles` at `terrain_renderer.hpp:67` is the relief-aware superset). The camera lives in
`GameInput` (`m_camera`, `m_cameraMap`), so a minimap click handler belongs there, next to `scrollClicked`.

## 5. Classic / alternative mode patterns

- Fog classic vs dynamic: `sim::FogMode` (`fog.hpp:20`), chosen per match by `MatchRequest::dynamicFog`
  (`match_request.hpp:32`, `match_assembly.cpp:101`), set by command line `--dynamic-fog` (`command_line.cpp:202`) and a
  Single Map checkbox (`menu/single_map_page.cpp:126-129`, `menu.cpp:149`). In classic fog `seenHouses`, `seenTiles`
  and `seenVertices` are empty and "visible means explored".
- Persistent player settings: `data::Settings` with `DisplaySettings`, `InputSettings`, `GameplaySettings{autosave}`,
  `AudioSettings` (`settings.hpp:28-92`); the in-match form is `PanelUi::attachSettings` over the same struct
  (`panel_ui.hpp:343`), written by the shell on close. A `minimapClassic` bool fits `GameplaySettings` (or `Display`)
  and one checkbox row in that form; it is a presentation setting, not sim state, so it needs no save/hash handling.
- Risk: the minimap "classic mode" (whole map as Remake) is a different axis than the fog mode; in classic fog the
  whole explored area is shown anyway.

## 6. Explored bounding box

Not tracked anywhere (grep for bbox/extent in `src/sim/src/fog.cpp` finds only unrelated view-extent comments). The
explored plane is one bit per tile per hand (`fog.hpp:251-252`), written in `FogState::apply/explore` and
`exploreAll`. Options:

- In sim, at reveal time: four ints per hand updated where bits are set (`apply` with `reveal`, `explore`, `exploreAll`,
  plus receivers' planes). Cheap, but it is new saved-or-derived state: it can be derived on load from the plane (never
  saved, like `viewers`), so no schema change; it must be rebuilt in `rebuildViewers`. Pure presentation need, so
  adding it to `sim` has to be justified under the contract's rule on new fields.
- In game, per refresh: scan the plane every 10 ticks; 1M tiles is ~125 KB of bits, an early-out per row keeps it
  cheap. Since the box only grows (explored is sticky), the game can also keep the last box and only extend it from
  `viewChanged(hand)` (`fog.hpp:195`, newly explored tile indices per update; a per-tick scratch, so game must read it
  every tick or rescan).

## Design findings

- Reuse: `SeenTerrainView` + `FogState` + `World::playerTile/seenVertex` already give exactly the "what the main map
  shows" data; no new sim query is needed for terrain, roads (`overlays`) or enemy houses (`seenHouses`).
- Gap: no UI raster path. `UiDrawList` has only flat-colour rects/quads and atlas sprites; the minimap needs one new
  command (RGBA image by id, or a texture owned by `render`) in `UiDrawList`/`UiRenderer`, plus a new control kind or
  draw hook in `ui`. `glTextureSubImage2D` and offscreen FBO precedents exist in `render`.
- Gap: terrain "main colour" per tile/kind does not exist; derive by averaging Tileset sprites at load (data is already
  loaded) or import a table; it is a content decision to settle in the design note.
- Reuse: the relief light formula (`terrain_shaders.hpp:68-82` plus the curve at :128-132) is shader-only; port it to a
  small C++ function over `SeenTerrainView` heights so minimap and map shade alike; per-corner smooth colours need the
  four vertex colours per tile (bilinear), i.e. render at more than one pixel per tile or accept the average.
- Gap: the explored bounding box is not tracked; compute it in `game` by extending the last box from
  `viewChanged(hand)` (sticky plane means it only grows) and rescan on hand change or load, rather than adding sim state.
- Reuse: camera jump = set `centreX/centreY` + `clampCamera` (`game_input.cpp:560-568` pattern); view rectangle = the
  `match_screen.cpp:362-369` computation; drag needs held-button pointer state in the panel update (only completed
  `UiClick`s exist today) and should not start a world press, since x < 224 is already captured.
- Risk: the panel's minimap area (10,10,176x176) sits inside the 407 background image; the minimap must be drawn above
  it and below the tab row, and in logical (scaled) pixels like every panel control; the scaled-UI path renders into an
  offscreen texture at factor 2, so check a minimap texture is sampled nearest there.
- Risk: refresh cost on big maps (1024x1024 = 1M tiles): the framed rectangle is scaled to 176x176, so fill only the
  176x176 output pixels (sampling per pixel), never per tile, every 10 ticks; this also decides whether per-corner
  smoothness is visible at all.
- Reuse: enumerate houses and units with `forEachAlive` (slot order, deterministic); enemy units drawn only where
  `isVisible(hand, unit.tile)`, skip `insideHouse` and dying; animals via `isAnimal`, with no colour defined yet.
- Pattern: a "classic minimap" bool fits `data::GameplaySettings` and the in-match settings form
  (`panel_ui.hpp:343`); it is presentation only (no sim state), independent of `FogMode`, which is match-level.
- Not verified: house footprint accessor for drawing house pixels (use `House::x/y` plus type footprint from
  `data/house_types.hpp`), and the middle of `GameUi::draw` (`game_ui.cpp:191-206`).
