# Minimap M1 and M2 code map

Pinned to HEAD `f9bfc27482f5c48c3640eb249b5a646f1fb8dfc0` (main). Re-checked against the code map at 0ca8462; lines below
are read at HEAD. Excerpts are verbatim, trimmed.

## M1 topics

### UI draw list: command types

`src/render/include/kr/render/ui_draw_list.hpp:57-77,101-110,141-176` (a new image command is a new `struct` plus a
member of the variant and a `UiDrawList` method)

```cpp
struct UiSprite { UiSpriteId sprite = kNoUiSprite; std::int32_t x, y, drawWidth, drawHeight; std::optional<UiTexelRect> source;
                  bool tiled = false; std::int32_t width, height; float lightness = 0.0F; bool enabled = true;
                  std::optional<data::Rgb8> teamColor;
                  friend bool operator==(const UiSprite&, const UiSprite&) = default; };
struct UiRect { std::int32_t x = 0; std::int32_t y = 0; std::int32_t width = 0; std::int32_t height = 0;
                UiColor color; UiBlend blend = UiBlend::Alpha;
                friend bool operator==(const UiRect&, const UiRect&) = default; };
struct UiPushScissor { std::int32_t x, y, width, height; ... };
struct UiPopScissor { ... };

using UiCommand = std::variant<UiRect, UiSprite, UiGlyph, UiLine, UiQuad, UiPushScissor, UiPopScissor>;

class UiDrawList {
public:
    void clear() noexcept;
    void fillRect(const UiRect& rect);
    void sprite(const UiSprite& sprite);
    void glyph(const UiGlyph& glyph);
    void line(const UiLine& line);
    void quad(const UiQuad& quad);
    void pushScissor(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height);
    void popScissor();
    [[nodiscard]] std::span<const UiCommand> commands() const noexcept { return m_commands; }
    [[nodiscard]] std::size_t scissorDepth() const noexcept { return m_scissorDepth; }
private:
    std::vector<UiCommand> m_commands;
    std::size_t m_scissorDepth = 0;
};
```

Commands are in logical UI pixels. `ui` draws controls into this list: `src/ui/src/widgets.cpp:1289-1299` (the switch
over `ControlKind`; a new kind or a hook goes here, `ControlKind` enum at `src/ui/include/kr/ui/widgets.hpp:78-93`,
`Chart` last; `addFrame(Box, parent)` at :315 is the 1 px outline for the view rectangle later)

```cpp
        case ControlKind::Chart:
            drawChart(list, m_charts.at(id), abs);
            break;
        case ControlKind::Frame: {
            const UiColor color = colorOf(c.frameColor);
            list.fillRect({abs.x, abs.y, abs.width, 1, color});
            ...
```

### UI renderer: consuming the list

`src/render/include/kr/render/ui_renderer.hpp:14-65` (public API; `setFontPages` is the precedent for handing CPU
pixels to the renderer: `UiFontPageImage{width, height, span<const uint8_t> rgba}`, straight alpha, row-major)

```cpp
struct UiFontPageImage { std::int32_t width = 0; std::int32_t height = 0; std::span<const std::uint8_t> rgba; };
class UiRenderer {
    [[nodiscard]] static UiRendererCreateResult create(std::span<const data::RxxSprite> gui, std::span<const data::RxxSprite> houses,
                                                       std::span<const data::RxxSprite> guiMain = {}, std::int32_t pageSize = 2048);
    [[nodiscard]] const UiAtlasMap& atlas() const noexcept;
    void setFontPages(std::span<const UiFontPageImage> pages);
    // ... The list's pixels are logical: each covers `percent` / 100 framebuffer pixels. 100 samples the atlas by texel
    // straight into the framebuffer; above it the list is drawn at a whole factor 2 into an offscreen texture that is
    // filtered linearly onto the framebuffer (sharp bilinear), alpha-blended over what is there.
    void draw(const UiDrawList& list, Viewport framebuffer, std::int32_t percent = 100) const;
```

`src/render/src/ui_renderer.cpp:122-139,145-163,384-403` (shader modes, vertex, run state, `Impl`)

```cpp
enum Mode : int { kSolid = 0, kSpriteMode = 1, kGlyphMask = 2, kGlyphMultiply = 3, kBevelEdge = 4, kSpriteLight = 5 };
struct Vertex { float x, y; float u, v; float r, g, b, a; float teamR, teamG, teamB, teamOn; float page, mode;
                float clipX0, clipY0, clipX1, clipY1; };               // 18 floats, static_assert tight
enum class RunBlend : std::uint8_t { Premultiplied, Bevel, Additive };
struct Run { std::size_t first = 0; std::size_t count = 0; RunBlend blend = RunBlend::Premultiplied;
             std::optional<std::uint32_t> fontPage; std::optional<ScreenRect> scissor; };
struct FontPage { GlTexture texture; std::int32_t width = 0; std::int32_t height = 0; };

struct UiRenderer::Impl {
    GlProgram program; GlVertexArray vao; GlBuffer vertices; SpriteAtlasTextures atlas; SpriteAtlasLayout layout;
    std::optional<UiAtlasMap> map; std::vector<FontPage> fonts; GLint viewportLocation = -1;
    GlProgram compositeProgram; GlVertexArray emptyVao; GlTexture offscreen; GlFramebuffer offscreenFrame;
    std::int32_t offscreenWidth = 0; std::int32_t offscreenHeight = 0;
    std::vector<Vertex> batchVertices; std::vector<Run> batchRuns;
};
```

Fragment shader, `ui_renderer.cpp:76-119` (all textures read with `texelFetch`, i.e. nearest by construction; the glyph
path is the closest template for a new "image" mode: unit 2 `sampler2D uFont`, `texelFetch(uFont, texel, 0)`, mode 3
multiply):

```glsl
layout(binding = 2) uniform sampler2D uFont;
...
    ivec2 texel = ivec2(floor(vUv));
    ...
    } else {
        vec4 glyph = texelFetch(uFont, texel, 0);
        if (vMode == 2) { float alpha = glyph.a * vColour.a; fragColour = vec4(vColour.rgb * alpha, alpha); }
        else { vec4 colour = glyph * vColour; fragColour = vec4(colour.rgb * colour.a, colour.a); }
    }
```

Batch: `emit(const UiGlyph&)` at `ui_renderer.cpp:247-263` calls `textured(RunBlend::Premultiplied, glyph.page, mode, x, y, w, h,
{srcX, srcY, srcX+w, srcY+h}, 0, color, {})`; `beginRun` (:362-374) merges runs with equal blend, scissor and font page.
Draw loop, `ui_renderer.cpp:501-600` (key parts):

```cpp
Batch batch(impl.layout, impl.fonts, impl.batchVertices, impl.batchRuns);
for (const UiCommand& command : list.commands()) { batch.add(command); }
...
const std::int32_t logicalWidth = framebuffer.width * 100 / std::max(percent, 100);
const std::int32_t logicalHeight = framebuffer.height * 100 / std::max(percent, 100);
const bool offscreen = percent > 100;
const std::int32_t scale = offscreen ? 2 : 1;
const std::int32_t targetWidth = logicalWidth * scale;   // offscreen texture is GL_LINEAR, RGBA8, 2x logical
...
glBindTextureUnit(0, impl.atlas.atlas.get());
glBindTextureUnit(1, impl.atlas.masks.get());
for (const Run& run : batch.runs) {
    ... if (run.fontPage) { glBindTextureUnit(2, impl.fonts[*run.fontPage].texture.get()); }
    glDrawArrays(GL_TRIANGLES, static_cast<GLint>(run.first), static_cast<GLsizei>(run.count));
}
if (offscreen) {   // composite: viewport = framebuffer, glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA), 3-vertex triangle
    glBindTextureUnit(0, impl.offscreen.get()); glDrawArrays(GL_TRIANGLES, 0, 3); }
```

### GL texture precedents

`src/render/src/ui_renderer.cpp:476-499` (create RGBA8 texture, nearest, upload; `GlTexture` RAII at
`src/render/src/gl_handles.hpp:59`, `using GlTexture = GlHandle<&deleteTexture>`, `.reset(name)`, `.get()`)

```cpp
GLuint name = 0;
glCreateTextures(GL_TEXTURE_2D, 1, &name);
glTextureStorage2D(name, 1, GL_RGBA8, image.width, image.height);
glTextureParameteri(name, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
glTextureParameteri(name, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
glTextureSubImage2D(name, 0, 0, 0, image.width, image.height, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
m_impl->fonts[i].texture.reset(name);
```

`src/render/src/terrain_renderer.cpp:85-109` (sub-rectangle upload helper, anonymous namespace there, not shared)

```cpp
glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
glPixelStorei(GL_UNPACK_ROW_LENGTH, rowLength);
glTextureSubImage2D(texture, 0, x0, y0, x1 - x0, y1 - y0, format, type, data + offset);
glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
```

### Panel layout and input

`src/game/include/kr/game/panel_layout.hpp:15-35`: `kPanelWidth = 224`, `kSidebarTopSprite = 407` (covers y 0..200),
`kSidebarSwordsSprite = 554`, `kSidebarSwordsY = 200`.

`src/game/src/panel_ui.cpp:14-27` (a minimap control is added right after the 407 image, line 27, before swords/tabs)

```cpp
PanelUi::PanelUi(ui::UiAssets assets, data::LocalizedTexts texts)
    : m_tree(std::move(assets)), m_texts(std::move(texts)) {
    m_tree.addImage({0, 0, kPanelWidth, kSidebarSwordsY}, m_tree.gui(kSidebarTopSprite));
    m_swords = m_tree.addImage({0, kSidebarSwordsY, kPanelWidth, 168}, m_tree.gui(kSidebarSwordsSprite));
```

`src/game/src/panel_ui.cpp:644-668` (whole x < 224 column captured; `m_scale` is percent; the tree gets the pointer in
logical pixels via `setScale`/`setPointerScale`)

```cpp
PanelUpdate PanelUi::update(const platform::Input& input, bool armyKeys) {
    m_tree.setHintsEnabled(armyKeys);
    const ui::UiUpdate update = m_tree.update(input);
    ...
    PanelUpdate result;
    result.captured =
        update.captured ||
        (input.pointerInside() && input.pointer().x < static_cast<float>(kPanelWidth * m_scale / 100));
```

### Wheel capture (the design's "falls through to map zoom")

`src/game/src/game_input.cpp:101-120` (`mouseCaptured` = `PanelUpdate.captured`, passed to the camera step)

```cpp
const bool mouseCaptured = updateUi(input, seconds, map, panel, session);
updateWorld(input, terrain, map, mouseCaptured, session);
...
updateCameraStep(input, seconds, map, mouseCaptured, screen);
```

`src/game/src/game_input.cpp:1037-1042` and `src/game/src/camera.cpp:23-32,72-86` (wheel zoom conditions; zoom only
with the pointer over the map view)

```cpp
void GameInput::updateCameraStep(const platform::Input& input, float seconds, const MapRect& map,
                                 bool mouseCaptured, const std::optional<ScreenPointer>& screen) {
    const CameraPlacement placement{map.x, mouseCaptured, screen};
    updateCamera(m_camera, input, std::min(seconds, kMaxCameraStepSeconds), m_cameraMap, map.size, placement, m_options.scrollSpeed);

bool pointerOverView(const platform::Input& input, int viewX, render::Viewport view) noexcept {
    const platform::PointerPosition pointer = viewPointer(input, viewX);     // pointer.x - viewX, pointer.y
    return input.focused() && input.pointerInside() && pointer.x >= 0.0F && pointer.y >= 0.0F &&
           pointer.x < static_cast<float>(view.width) && pointer.y < static_cast<float>(view.height);
}
void applyWheelZoom(Camera& camera, const platform::Input& input, const CameraMap& map, render::Viewport view,
                    const CameraPlacement& placement, float scrollSpeed) noexcept {
    camera.wheelCarry += input.scroll().y;
    ...
    if (placement.mouseCaptured || !pointerOverView(input, placement.viewX, view)) {
        return; // KaM Remake zooms only with the pointer over the map
    }
    const float zoom = clampZoom(camera.zoom * wheelZoomFactor(notches, scrollSpeed), map, view);
    zoomAround(camera, zoom, viewPointer(input, placement.viewX), view);
}
```

`src/game/include/kr/game/camera.hpp:96-102`: `struct CameraPlacement { int viewX; bool mouseCaptured; std::optional<ScreenPointer> screen; }`.

### Where `game` builds the panel each frame

`src/game/src/game_ui.cpp:191-207` (read in full at HEAD; `m_scale` is the UI scale percent, `m_list` a member
`UiDrawList`; the test pattern is supplied here, between `m_panel.draw` and `m_renderer.draw`, or via a setter before it)

```cpp
void GameUi::draw(render::Viewport framebuffer, const std::optional<MarchImage>& march) {
    m_list.clear();
    const std::int32_t height = framebuffer.height * 100 / m_scale; // logical, the UI's pixels
    m_panel.relayout(height);
    m_panel.draw(m_list, height);
    if (march) {
        ... m_list.sprite(image);
    }
    m_renderer.draw(m_list, framebuffer, m_scale);
}
```

`src/game/src/match_screen.cpp:396-407` (UI scale per frame, panel gets it) and `:461`
(`m_ui->draw({size.width, size.height}, m_input.march().image());`, where `size` is the framebuffer):

```cpp
void MatchScreen::updateLayout() {
    ...
    if (m_ui) {
        m_uiScale = m_ui->frameScale(framebuffer, m_window.contentScale());
        m_ui->panel().setScale(m_uiScale);
        m_ui->panel().relayout(framebuffer.height * 100 / m_uiScale);
    }
    m_map = makeMapRect(framebuffer, m_ui != nullptr, m_uiScale);
}
```

`GameUi::frameScale` (`game_ui.cpp:209-217`) sets `m_scale`.

## M2 topics

### Explored plane in `FogState`

`src/sim/include/kr/sim/fog.hpp:248-252,139-142` (private; no span accessor exists; the accessor goes next to `isExplored`
at :141)

```cpp
std::int32_t m_width = 0;
std::int32_t m_height = 0;
FogMode m_mode = FogMode::Classic;
std::array<std::vector<std::uint8_t>, kMaxPlayers>
    m_explored;                        // per hand, a bit per tile; empty = none
...
[[nodiscard]] FogMode mode() const noexcept { return m_mode; }
// Both true for a hand >= kMaxPlayers; false off the map. Classic: visible means explored.
[[nodiscard]] bool isExplored(std::uint8_t hand, TilePos tile) const noexcept;
```

Bit layout, `src/sim/src/fog.cpp:126-136` (bit i of the plane: byte `i >> 3`, bit `i & 7`, `i = y * width + x`; the plane
of `hand` is complete without feeders because reveals OR into receivers' planes, fog.hpp:225; empty plane = nothing
explored; hand >= kMaxPlayers = everything)

```cpp
bool FogState::isExplored(std::uint8_t hand, TilePos tile) const noexcept {
    if (hand >= kMaxPlayers) { return true; }
    ...
    const std::vector<std::uint8_t>& plane = m_explored[hand];
    const std::size_t index = tileIndex(tile);
    return !plane.empty() && ((plane[index >> 3U] >> (index & 7U)) & 1U) != 0;
}
```

Fog reads reachable from `World`: `world.fog()` (`world.hpp:152`), width/height are `TerrainView::width/height`.

### `SeenTerrainView` and `TerrainView`

`src/game/src/seen_view.hpp:29-48` (class is in `game`, not public header; `view(world)` returns live planes when the hand has no
entries)

```cpp
Change update(const sim::World& world, std::uint8_t hand);
[[nodiscard]] sim::TerrainView view(const sim::World& world) const;
[[nodiscard]] std::span<const sim::FieldEntry> fields(const sim::World& world) const;
```

`src/sim/include/kr/sim/terrain.hpp:123-150`

```cpp
struct TerrainView {
    std::int32_t width = 0;                  // in tiles
    std::int32_t height = 0;
    std::span<const std::uint8_t> heights;   // per vertex, 0..255 (Terrain::kMaxHeight), row-major (W+1)*(H+1)
    std::span<const std::uint8_t> kinds;     // per vertex, TerrainKind values
    std::span<const std::uint8_t> objects;   // per tile
    std::span<const std::uint8_t> overlays;  // per tile: TileOverlay values
    std::span<const std::uint8_t> locks;     // per tile
    std::span<const std::uint8_t> tileBases; // per tile: kTileBaseNone or a base override
    std::span<const std::uint8_t> deposits;  // per tile
    constexpr std::int32_t vertexWidth() const noexcept { return width + 1; }
    constexpr std::size_t vertexIndex(std::int32_t x, std::int32_t y) const noexcept;  // y*(width+1)+x
    constexpr std::size_t tileIndex(std::int32_t x, std::int32_t y) const noexcept;    // y*width+x
};
```

Kind to base tile: `src/render/include/kr/render/terrain_appearance.hpp:52` `std::uint16_t TerrainStyle::baseTile(std::uint8_t kind)`;
the plain data source is `data::TerrainKindTable::baseTiles()` (`src/data/include/kr/data/terrain_kinds.hpp:24-58`:
`TerrainBaseTile{std::uint16_t tileId; std::int16_t order;}`, indexed by kind number; tileId is 0-based = Tileset sprite index - 1).
`SeenVertex{vertex, height, TerrainKind kind}` at `fog.hpp:96-102`.

### Tileset load path (CPU pixels)

`src/game/src/startup_assets.cpp:144-159` (the tileset is read here as `std::vector<data::RxxSprite>`, pixels on the CPU)

```cpp
const std::filesystem::path tilesetPath = kamDir / "data" / "Sprites" / "Tileset.rxx";
auto tileset = data::readRxx(tilesetPath, data::RxxLayout::Standard);
...
auto baseTiles = simData.data->terrainKinds.baseTiles();   // "Taken before the terrain kinds move into the assets."
StartupAssets assets{.sim = std::move(*simData.data), .baseTiles = std::move(baseTiles), .importData = ...,
                     .maskTiles = ..., .tileset = std::move(tileset.file.sprites), .overlays = std::nullopt, ... .gui = {}};
```

`src/game/src/startup_assets.hpp:19-39` (`StartupAssets`: `content::SimData sim; std::vector<data::TerrainBaseTile> baseTiles;
... std::vector<data::RxxSprite> tileset; ...`; aggregate initialised with designated initialisers, so a new field needs a slot there)

`src/data/include/kr/data/rxx_file.hpp:47-65`

```cpp
struct RxxSprite {
    std::int32_t index = 0;   // 1-based
    bool present = false;     // false: empty slot, every other field stays zero / empty
    std::uint16_t width = 0; std::uint16_t height = 0;
    ...
    std::vector<std::uint8_t> rgba;   // width * height pixels, row-major, 4 bytes each: R, G, B, A (straight alpha)
    bool hasMask = false; std::vector<std::uint8_t> mask;
};
```

`src/game/src/application.cpp:139-159` (the tileset and baseTiles are handed to `TerrainRenderer::create` and then freed; mean RGB must
be computed before :152, e.g. in `loadStartupAssets` right after reading the tileset, from `tileset.file.sprites` and
`assets.sim.terrainKinds` which stays alive for the whole run)

```cpp
auto terrainRenderer = render::TerrainRenderer::create(assets->tileset, render::TerrainStyle(std::move(assets->baseTiles), ...), ...);
...
// The sprites now live on the GPU; the game data (sim, importData) stays for the whole run.
assets->tileset = {};
assets->maskTiles = {};
assets->overlays.reset();
assets->baseTiles = {};
...
Shell shell(options, settings, music.get(), std::move(*created.window), std::move(*assets), std::move(ui), ...);
```

`data::Rgb8{uint8 r, g, b}` at `src/data/include/kr/data/color.hpp:8-14`.

### Data file loading pattern

`src/game/src/startup_assets.cpp:71-104` (our own data files: parse from `options.dataDir / "terrain" / ...`; absent only warns, broken is fatal)

```cpp
template <typename Result>
bool acceptDataFile(const std::filesystem::path& path, const Result& result, const char* consequence, std::string& error) { ... }

bool loadOptionalGameData(const ApplicationOptions& options, StartupAssets& assets, std::string& error) {
    const auto overlaysPath = options.dataDir / "terrain" / "overlays.json";
    auto overlays = data::readTileOverlayRules(overlaysPath);
    if (!acceptDataFile(overlaysPath, overlays, "roads and dig stages are not drawn", error)) { return false; }
    if (overlays.ok()) { assets.overlays = overlays.rules; }
    return true;
}
```

Parser precedent (`src/data/include/kr/data/terrain_kinds.hpp:60-70`): `struct XResult {X table; JsonError error; bool ok() const}`,
`[[nodiscard]] XResult parseX(std::string_view json);` and `readX(const std::filesystem::path&)` (error's `file` set).
Existing files in `assets_src/`: `terrain/{terrain_kinds,terrain_transitions,overlays,deposits}.json`, `players/player_colors.json`,
`maps.json`, ... No file fits margin/minimum; the nearest in subject is none of them (no UI or view-settings file exists), so a new
small file (e.g. `assets_src/ui/minimap.json`) with a `data` parser is the pattern. The game dir option is `ApplicationOptions::dataDir`.

### Hand, tick and change signals in `game`

- Tick: `World::tickCount()` returns `std::uint32_t` (`src/sim/include/kr/sim/world.hpp:244`); `GameSession` calls
  `AfterTick = std::function<void(std::uint32_t tick)>` after every tick (`src/game/src/game_session.hpp:44-46`, `advance` at :65),
  so a rebuild "every 10 ticks" must test `tickCount() / 10` changes per frame (several ticks may run per frame). `MatchScreen`
  also has `m_tickCount` (std::int64_t, in `TitleStats`, display only).
- Local hand: `GameInput::localHand()` (`game_input.hpp:125`, from `m_options.localHand`), `GameSession::setLocalHand` (`game_session.hpp:111`, set once
  at `match_screen.cpp:89`); a spectator/replay uses hand >= `kMaxPlayers`.
- Fog mode: `world.fog().mode()` (`fog.hpp:139`), fixed per match.
- UI scale: `MatchScreen::m_uiScale` (`match_screen.hpp:142`, percent), refreshed per frame in `updateLayout()` (`match_screen.cpp:396-407`); window size
  from `m_window.framebufferSize()` (same function), `m_map` from `makeMapRect`.
- Camera view rect (for later): `match_screen.cpp:362-369`, `halfWidth = m_map.size.width * 0.5F / camera.pixelsPerTile()`, etc.

### House footprint accessor (for M5)

`src/data/include/kr/data/house_footprint.hpp:27-40`

```cpp
// Calls visit(FootprintTile, HousePlanTile) for each non-empty plan tile, row by row, then column.
template <typename Visitor>
constexpr void forEachFootprintTile(const HouseTypeDefinition& type, int x, int y, Visitor&& visit);
```

Type from `data::HouseTypeTable::types[house.type]` (`house_types.hpp:167-173`); `footprintBounds(type, x, y)` gives the rectangle.

## Design findings

- **Offscreen pass / double resampling.** At UI scale S > 100 the list is drawn at a fixed factor 2 into an offscreen RGBA8 texture of
  `2 * (framebuffer * 100 / S)` and then linearly filtered onto the framebuffer. So a minimap drawn through the list always passes the
  linear stage; a 176 * S/100 physical image is resampled twice (image to offscreen 2x nearest, offscreen to framebuffer linear), and
  at 100 not at all. Ways: (a) draw the image with the list at exact logical size 176x176 (1 texel = 1 logical pixel): sharp at 100,
  the usual sharp-bilinear at >100, same treatment as every panel sprite; the image would then not be "physical size". (b) a physical-size
  image (176*S/100) and a draw after the composite pass would avoid the second resample but needs a second command stage in
  `UiRenderer::draw` (the composite blit is the last operation). Recommendation for M1: (a) with texel size 176*2 = 352 for S > 100 is
  pointless (the offscreen is 2x logical, a 352 px image fills it 1:1 and only the final downscale remains, one resample). So the image size
  that avoids resampling twice is `176 * 2 = 352` when S > 100, `176` at 100; to decide before M1, since it determines the builder's size
  (M2 takes the size as a parameter, so M2 is unaffected). Note that the design text says "176 x UI scale"; that does not match the renderer
  (the intermediate is 2x, not S).
- **Wheel capture contradicts "falls through".** Today the wheel over the panel does nothing: `PanelUpdate::captured` is true for the whole
  x < 224 column, and in addition `applyWheelZoom` requires `pointerOverView` (pointer inside the map rect, which starts at x = 224 * S/100), so
  even an uncaptured pointer over the panel never zooms. "Falls through to map zoom" therefore needs both a non-captured minimap area (a separate
  `captured` rule or `PanelUpdate` field) and a zoom path that accepts a pointer outside the map rect and decides the anchor (the map view
  centre is the natural one, since `zoomAround` expects an anchor in view coordinates). This is a small change in `camera.cpp` /
  `CameraPlacement`; it touches the camera, a file neither slice lists. Wheel carry already accumulates regardless (`camera.wheelCarry`).
- **Tileset pixels are on the CPU at load.** `StartupAssets::tileset` holds `RxxSprite::rgba` until `application.cpp:152` frees it. The
  mean-RGB table fits `loadStartupAssets` (after the `readRxx`, before the move into `StartupAssets`) with `assets.sim.terrainKinds` for kind to
  tileId; it then lives in a new `StartupAssets` field and in `Shell`. Alpha: terrain sprites are opaque in practice (not verified); average over
  all pixels ignoring alpha. Tile ids past the tileset size have no sprite (zero rgba = skip).
- **No explored accessor yet; the plane is plain bits** (layout above). A read-only `std::span<const std::uint8_t> exploredBits(std::uint8_t hand)`
  returning an empty span for a hand >= kMaxPlayers or an empty plane is enough; the callers treat hand >= kMaxPlayers as all explored.
- **Fog change signal.** `FogState` has no stamp that says the explored plane changed; M2 rebuilds on the 10-tick timer and rescans, as the design says.
- **No view-settings data file exists**; M2 introduces one (parser in `data`, read in `loadOptionalGameData` pattern or a required load;
  a missing file falling back to margin 4 / minimum 32 matches the optional-file policy).

## Files per slice

- M1 touches: `src/render/include/kr/render/ui_draw_list.hpp`, `src/render/src/ui_draw_list.cpp` (the new command method), `src/render/include/kr/render/ui_renderer.hpp`,
  `src/render/src/ui_renderer.cpp`, `src/ui/include/kr/ui/widgets.hpp`, `src/ui/src/widgets.cpp` (control kind or hook), `src/game/src/panel_ui.cpp`,
  `src/game/include/kr/game/panel_ui.hpp`, `src/game/src/game_ui.cpp`/`game_ui.hpp` (texture upload and test pattern), and for the wheel
  `src/game/src/game_input.cpp`, `src/game/src/camera.cpp`, `src/game/include/kr/game/camera.hpp`.
- M2 touches: new `src/game/src/minimap*.{hpp,cpp}`, `src/sim/include/kr/sim/fog.hpp` (+ `fog.cpp` only if the accessor is out of line),
  `src/game/src/startup_assets.{hpp,cpp}`, `src/game/src/application.cpp` only if the colour table must be freed/handed (not needed if kept in
  `StartupAssets`), a new `src/data/include/kr/data/minimap_settings.hpp` + `src/data/src/minimap_settings.cpp` (name free), `assets_src/ui/minimap.json`,
  `src/game/CMakeLists.txt` and `src/data/CMakeLists.txt` if sources are listed, `tests/game/minimap_*_test.cpp` and `tests/CMakeLists.txt`.
- Disjoint: yes. The only shared files are CMake lists and `tests/CMakeLists.txt` (merge conflicts trivial) and, if M2 adds its table to
  `StartupAssets`, nothing M1 touches (`game_ui.cpp` and `panel_ui.cpp` are M1 only). Wiring of M2's builder into M1's texture comes later.
