# Overlay (gizmo) module: research for the design note

Pinned to commit `d03b9000`. Queue item 20. Binding decisions: `docs/design/editor-generator.md:36-43`. Remake inventory: `docs/research/kam-remake/debug-tools.md` (not repeated here). "Inference" marks what was not measured or run.

## 1. What exists today (replace or reuse)

No overlay, passability, route or AI drawing exists, and no debug panel in the OpenGL UI. Nothing below needs to be deleted for the module.

| What | Where | Verdict |
|---|---|---|
| Terrain heights as a GPU texture, meant for passes that lift geometry | `src/render/include/kr/render/terrain_renderer.hpp:120-122` | Reuse |
| Thick tile outlines following heights (CPU projected) | `terrain_renderer.hpp:143-147`, `render/include/kr/render/tile_outline.hpp:58-60`, `terrain_renderer.cpp:562` | Reuse idea; one colour per call, too weak for layers |
| Dashed line in lifted texel coordinates (rally line) | `terrain_renderer.hpp:149-154`, `terrain_renderer.cpp:622` | Not enough (one line per draw call) |
| Tile and vertex highlight under the pointer | `terrain_renderer.hpp:139-141`, shader `terrain_shaders.hpp:324-373` | Stays |
| Instanced ground decals lifted by heights, fogged | `render/include/kr/render/sprite_renderer.hpp:226-231` | Pattern for the field pass; draws sprites only |
| Screen-space rects, quads, glyphs; lines axis-aligned only | `render/include/kr/render/ui_draw_list.hpp:101-139` | Reuse glyphs for labels; lines unusable over terrain |
| Text layout | `src/ui/include/kr/ui/text_layout.hpp:97` | Reuse for labels |
| Dynamic RGBA image for the minimap | `render/src/ui_renderer.cpp:544-565`, `game/src/game_ui.cpp:265-269` | Reuse unchanged |
| Minimap raster, object passes, layer bit mask | `game/src/minimap.hpp:123-159`, `:188`, `minimap.cpp:421`, `:474` | Add one tint pass |
| Checkbox widget and change reports | `ui/include/kr/ui/widgets.hpp:236-239`, `:298`, `:469` | Reuse for the toggle panel |
| Map draw order: terrain, decals, rally line, sprites, outlines, hover | `game/src/game_session.cpp:360-375` | Insertion points |
| Temporary fog animation panel (title text, F9-F11) | `game/src/match_screen.cpp:715-728`, `fog_debug_animation.hpp` | Unrelated, do not absorb; it holds keys F9-F11 |
| Dev-only F12 return; speed keys F5-F8 | `match_screen.cpp:729-735` | Keys taken |
| `--terrain-editor`: flag, option, gate that turns it off with other machines | `game/src/command_line.cpp:205-208`, `game/include/kr/game/application.hpp:75-77`, `game/src/match_launcher.cpp:581-585` | Template for the overlay flag |
| Editor screen | `game/src/editor_screen.hpp:17-21` | A placeholder: no map view, no document. Nothing to host overlays yet |

Name clash: "overlay" already means road and dig stages (`sim::TileOverlay`, `sim/include/kr/sim/terrain.hpp:23-31`), has a data file and `render/tile_overlays.hpp`, and `ui` has `HaltOverlay`.

## 2. Data per layer and public reads

`PlayerView` (`sim/include/kr/sim/player_view.hpp:25-96`) serves **none** of the layers: it has no terrain, passability or routes, only one hand's own and known entities. Debug layers therefore read `const sim::World&` (const accessors only), which is the omniscient read view. `ai` keeps using `PlayerView`, so `ai.boundary.no_world_include` (`tests/CMakeLists.txt:243-244`) is unaffected.

| Layer | Data | Public read today |
|---|---|---|
| Passability by type (5) | flags per tile | `World::passability()` (`world.hpp:660`), `PassabilityCache::flagsAt/passable` (`walk_connect.hpp:81-86`) |
| Walk connect areas | area id | `walkConnectAt`, `areaCount` (`walk_connect.hpp:87-93`) |
| Diagonal blocks | step allowed | `canStepDiagonal` (`walk_connect.hpp:95`) |
| Roadable, soil | rule on terrain | `tileSurroundings`, `tileRoadable`, `tileIsSoil` (`passability.hpp:166-176`), `World::passabilityRules()` (`world.hpp:518`) |
| Locks, overlays, objects, base override, deposit | tile bytes | `World::terrainView()` (`world.hpp:273`), `TerrainView` (`terrain.hpp:123-150`) |
| Mine-site bits | tile byte | `Terrain::mineSiteAt` (`terrain.hpp:217`), not in `TerrainView` |
| House placement validity | per tile and type | `checkHousePlan`, `canPlanField` (`build_query.hpp:84-92`), needs a hand |
| Grid, height, kind | vertex arrays | `TerrainView::heights/kinds` |
| Unit routes | steps left | `World::units()` (`world.hpp:526`), `Unit::action` (`unit.hpp:843`), `WalkAction::route/routeIndex/target` (`unit.hpp:158-164`), `neighbour()` (`direction.hpp:37`); walk from `Unit::next` (`unit.hpp:831`) |
| Occupancy | tile, vertex | `World::occupancy()`, `vertexOccupancy()` (`world.hpp:529-530`), `canHold` on the other diagonal (`occupancy.hpp:85`) answers "in use" |
| Jam | byte per tile | `World::jamAt` (`world.hpp:595`) |
| Unit state label (B-051) | action, task | `Unit::action`, `Unit::task` variants (`unit.hpp:747`, `:843-844`); names written in the layer |
| AI defence and attacks | positions, holders, fired | `ClassicController::setup/positionGroups/attacksFired` (`classic_controller.hpp:47-54`) |
| Generator fields | named scalar grids | none: `generateTerrain` returns only `Terrain` (`sim/terrain_generator.hpp:20`); no generator module |

Missing accessors (complete list for the planned layers that have data at all):

```cpp
// host/host.hpp: m_controllers is private (:277), only set/run/saved exist (:124-129)
[[nodiscard]] std::span<const ai::Assignment> controllers() const noexcept;
// game/src/game_session.hpp: forwards the host's, empty for a guest
[[nodiscard]] std::span<const ai::Assignment> controllers() const noexcept;
// ai/classic_controller.hpp: m_responding is private (:92)
[[nodiscard]] const std::vector<bool>& respondingPositions() const noexcept;
```

The layer finds the classic controller through `Controller::kind()` (`controller.hpp:27`). Influence, navmesh or "eye" layers have **no data**: our AI computes none. The AI capability map of `editor-generator.md:14-15` does not exist yet; it becomes a layer when built. Generator fields should arrive as plain data in the source, so `overlay` never depends on the generator:

```cpp
struct ScalarField { std::string_view name; std::int32_t width, height; std::span<const std::int32_t> values;
                     std::int32_t min, max; }; // per tile, row-major
```

## 3. Neutral draw list

Terrain facts that fix the geometry: each tile is two triangles split NW-SE (`terrain_shaders.hpp:56-57`), and a vertex is lifted by its height in the shader (`:89-91`). So coordinates in the list are **map coordinates without height**, and the renderer lifts them from the heights texture. A line that crosses the diagonal or a tile edge is split there so it stays on the surface. The heights are those the main view draws (the hand's seen view under fog), so overlay and ground always agree.

| Shape | Map view | Minimap | 256x256 / 1024x1024 | Fits |
|---|---|---|---|---|
| A. Dense per-tile colour field only | textured pass lifted like terrain | sample directly | 65 k / 1.05 M tiles; 256 KiB / 4 MiB if materialised whole | tints; cannot draw routes, grid, numbers |
| B. Primitives only (quads, lines, labels) | one batch | must rasterise geometry | a tint needs a quad per tile: 1.05 M quads, tens of MB per rebuild | routes, marks; poor for tints and minimap |
| C. Both: colour field + sparse primitives | two batches | field only (plus points if wanted) | field bounded by the visible rect, see below | all planned layers |

**Recommend C.** Runner-up B (one code path, but fails on whole-map tints and on the minimap). The deciding fact: passability, kind, area and generator layers are dense per tile, while routes, grid and labels are sparse.

Cost rules (inference from sizes, not measured):

- Layers expose a **sampling function** (`tileColour`), not a stored grid. The map view fills the field only for the visible rect plus a margin (about 3 k tiles at 32 px per tile on 1920x1080); zoomed fully out on 1024x1024 it is up to 1 M tiles, 4 MiB, on change only.
- The minimap samples once per output pixel, so its cost follows the panel size (176 x UI scale, `docs/design/minimap.md:28-33`), not the map size: about 31 k samples at 100 %.
- Grid and labels are dropped below a zoom threshold (suggest grid under 8 px per tile, numbers under 32), so their count stays in thousands.
- Field layers enabled together are alpha-blended on the CPU into one field.

**Update on change, not per frame.** The list is rebuilt when its key changes: enabled-layer revision, sim tick (routes, occupancy, jam), terrain revision (editor edits; `World::lastTerrainDirty` covers ticks only, `world.hpp:737-741`), padded visible rect, zoom band. Upload once, draw every frame; camera moves inside the margin rebuild nothing. Paused matches rebuild nothing. Only label projection to screen is per frame. A full rebuild per frame is the simpler runner-up, and wasteful at 1024x1024 with 10 Hz data. No dirty-rect uploads in the first version.

```cpp
// render/include/kr/render/map_draw_list.hpp: plain data, no GL, the same role as UiDrawList
struct Rgba8 { std::uint8_t r, g, b, a; };
struct MapPoint { std::int32_t x, y; };            // 1/256 tile from vertex (0, 0), height excluded
struct MapLine  { MapPoint from, to; Rgba8 colour; };
struct MapMark  { MapPoint at; std::uint16_t size; Rgba8 colour; };
struct MapLabel { MapPoint at; std::string text; Rgba8 colour; };
struct TileColourField { TileRect rect; std::vector<Rgba8> colours; }; // row-major, a == 0: no tint
struct MapDrawList { TileColourField field; std::vector<MapLine> lines; std::vector<MapMark> marks;
                     std::vector<MapLabel> labels; void clear() noexcept; };
// render/include/kr/render/map_overlay_renderer.hpp
void upload(const MapDrawList& list);
void drawGround(const TerrainCamera&, Viewport, std::uint32_t heightsTexture) const; // before sprites
void drawTop(const TerrainCamera&, Viewport, std::uint32_t heightsTexture) const;    // lines, marks, after sprites
```

## 4. Module, layer interface, registry, toggle widget, host data

**Placement.** New module `overlay`, `DEPS core data sim ai render ui`; only `game` (and later tournament or replay tools) links it. `render` does not know it: the draw-list types live in `render`, as `UiDrawList` does. `server` does not link it. `ai` and `sim` gain no edge. A new module and edge need an ADR (`docs/architecture/overview.md:87-88`); current edges `:46-56`. Runner-up: the toggle panel as a generic checklist in `ui` or `game`, dropping the `ui` edge; rejected because the owner asked for the widget with the module.

The minimap stays in `game` (`minimap.hpp` is private there): `game` calls `composeTile` in a tint pass after `paintObjects`, and adds the registry revision to `MinimapRebuildKey` (`minimap.hpp:162-171`), which otherwise refreshes every 10 ticks.

```cpp
namespace kr::overlay {
  // What a host has. Views and borrowed pointers, valid for the call; a null or empty member hides the
  // layers that need it.
  struct Source {
    sim::TerrainView terrain;
    const sim::PassabilityCache* passability = nullptr;
    const sim::PassabilityRules* rules = nullptr;
    const sim::World* world = nullptr;
    std::span<const ai::Assignment> controllers;
    std::span<const ScalarField> fields;
  };
  using Needs = std::uint8_t; // kNeedsPassability | kNeedsWorld | kNeedsAi | kNeedsFields
  struct LayerInfo { std::string_view id; std::string_view name; std::string_view group; Needs needs;
                     bool minimap; };
  class Layer {
  public:
    virtual ~Layer() = default;
    [[nodiscard]] virtual const LayerInfo& info() const noexcept = 0;
    [[nodiscard]] virtual render::Rgba8 tileColour(const Source&, sim::TilePos) const;  // a == 0: none
    virtual void primitives(const Source&, const render::TileRect& visible, float pixelsPerTile,
                            render::MapDrawList& out) const;
  };
  class Registry {   // owned by the host, no global
  public:
    void add(std::unique_ptr<Layer> layer);
    [[nodiscard]] std::span<const std::unique_ptr<Layer>> layers() const noexcept;
    bool setEnabled(std::string_view id, bool enabled) noexcept;  // false: unknown id
    [[nodiscard]] bool enabled(std::string_view id) const noexcept;
    [[nodiscard]] std::uint32_t revision() const noexcept;        // bumps on every change
  };
  [[nodiscard]] Registry makeStandardRegistry();
  void compose(const Registry&, const Source&, const render::TileRect& visible, float pixelsPerTile,
               render::MapDrawList& out);
  [[nodiscard]] render::Rgba8 composeTile(const Registry&, const Source&, sim::TilePos);
  class TogglePanel {  // checkboxes in a host's UiTree
  public:
    TogglePanel(ui::UiTree&, ui::ControlId parent, ui::Box, const Registry&, Needs available);
    void handle(std::span<const ui::UiCheckChange> changes, Registry&);
    void setVisible(ui::UiTree&, bool visible);
  };
}
```

Exact `TileRect` type and `Box` namespace to match the headers at design time (both `render::TileRect` and `sim::TileRect` exist). Where a colour encodes a value (areas, scalar fields), the design needs a legend line in the panel.

**Hosts.** Match: `GameSession` builds a `Source` from its `World` (terrain = the seen view it draws) and controllers, composes when the key changes, draws between the passes of `game_session.cpp:360-375`. Editor: no document exists yet (item 17). The `Source` does not require a `World`: a document holding a `sim::Terrain` supplies `view()` plus its own `PassabilityCache` built with `rebuild` (`walk_connect.hpp:60-64`); unit and AI layers then hide themselves. Generator: fills `fields`.

One registry with `Needs` filtering is preferred over per-host layer lists (runner-up): hosts would drift apart.

## 5. Never in multiplayer, off by default, testing without graphics

**Gate** (three layers, the first two decide):

1. Off by default: only `--overlay` or `--overlay=id,id` (developer flag, parsed like `command_line.cpp:205-208`, added to the usage text `application.hpp:91-96`) creates the registry and panel. No setting, no menu entry.
2. A pure function like `terrainEditorAllowed` (`match_launcher.cpp:581-585`): `bool overlaysAllowed(bool flag, bool guest, std::size_t startSlots, bool remoteHumans)`; `remoteHumans` is the `match_launcher.hpp:61` field. When false the match screen holds **no overlay object**, so no key or panel can turn it on. Unlike the terrain editor it need not require `inputDelay == 1`.
3. Belt and braces: hide when `GameSession::multiplayer()` (`game_session.hpp:261`) turns true during the match.

Structurally, the module takes only const views and sends no commands, so it cannot desync or change a save. Limit: in lockstep every client holds the whole state, so no gate stops a modified program; this guards the shipped game only.

**Tests** (`tests/overlay/`, critical ones only):

- Layers are pure `Source -> Rgba8 / MapDrawList`: a small `Terrain` plus `PassabilityCache`, or a scenario world for routes; assert a few tiles and points, no GL context.
- Composing every layer leaves the world's state hash unchanged.
- `overlaysAllowed` truth table, and the `--overlay` parse (parser: critical by the rules).
- Not tested: colours, pixels, panel layout (`CLAUDE.md`, Tests). A missing-`Needs` source composing nothing is one cheap case.

## 6. Slices

Lines are rough estimates of what a slice reads and writes (tests included).

| # | Slice | Read | Write | Depends on |
|---|---|---|---|---|
| O1 | `render`: `MapDrawList` and the lifted field, line and mark renderer | ~700 | ~350 | ADR |
| O2 | `overlay` module: layer, registry, compose; passability, flags, areas, grid, height, kind layers; tests | ~600 | ~450 | O1 types |
| O3 | Match host: flag, gate, `Source`, draw passes, labels, toggle panel. First visible result | ~700 | ~300 | O1, O2 |
| O4 | Minimap tint | ~350 | ~80 | O3 |
| O5 | Routes, occupancy, jam, unit state labels | ~350 | ~220 | O3 |
| O6 | AI layers and the three accessors | ~350 | ~150 | O3 |
| later | Editor hosting (with the editor slices); generator fields (phase 11) | | | |

O1 and O2 can run in parallel once `map_draw_list.hpp` is fixed. O5 and O6 are independent of each other.

## 7. Owner questions

1. **Module name.** "Overlay" already means roads and dig stages in our code. Recommend module and namespace `gizmo` (the owner's own alias), UI wording free. If `overlay` stays, it works, but readers will confuse it with `TileOverlay`.
2. **Who can turn it on.** Recommend: the flag only, in a developer build or with `--dev`; a player build ignores it. Alternative: the flag alone in any build.
3. **Cheating in single-player.** With the flag, a campaign or a skirmish against the AI shows everything, fog ignored. Recommend: allow it (testing pathfinding and AI is the point), show all, no per-hand "as the player sees" mode yet.
4. **First set of layers.** Recommend O1-O4 (terrain layers and minimap) with the editor, O5 right after because it pays off for pathfinding today, O6 when AI work starts.
