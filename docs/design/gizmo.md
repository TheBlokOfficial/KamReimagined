# Gizmo: debug layers over the map

Design note, 2026-12-22. Reviewed; decided in [ADR-0056](../decisions/0056-gizmo-module.md). Sources:
research (`docs/recon/editor-recon/overlays.md`, code at commit `d03b9000`), [editor-generator.md](editor-generator.md)
"Overlays (gizmo)". The interfaces below are proposals; the existing code they name was checked against the sources.

## Decisions

**Name `gizmo`** (module `src/gizmo`, namespace `kr::gizmo`). "Overlay" already means road and dig stages
(`sim::TileOverlay`, `render/tile_overlays.hpp`) and `ui` has `HaltOverlay`. Rejected: `overlay`, which reads as one of
those; `debug`, which says nothing about drawing on the map and would not fit generator previews.

**Layers read through const access and produce a neutral draw list**: a per-tile colour field plus sparse lines, marks
and labels. A layer cannot send commands or change state, so it cannot desync a match or change a save. The renderer
lifts the list to terrain height. Const `sim::World&` is the read view, because `sim::PlayerView` has no terrain,
passability or routes. Rejected:

- extending `PlayerView`: it would hand AI code the omniscient data;
- a field only: cannot draw routes, grid or numbers;
- primitives only: a whole-map tint is one quad per tile (about 1 M at 1024x1024) and the minimap must rasterise it;
- layers drawing with GL themselves: not testable without a context and no reuse on the minimap.

**Rebuilt only when the source changes.** Key: registry revision, sim tick, padded visible tile rect, zoom band (an
editor adds its document revision). A paused match rebuilds nothing; camera moves inside the padding rebuild nothing.
Rejected: rebuild every frame (wasteful for large maps at a 10 Hz tick); dirty-rect uploads (not until measured).

**Hosts.** The editor always. A match only with `--gizmo` in a developer build (`ApplicationOptions::playerBuild` false,
that is built without `KR_PLAYER_BUILD`). Never in multiplayer. It may show what fog hides, because it is a testing
tool. Later: replays and AI tournaments. Rejected: a setting or menu entry (a player would find it); letting `--dev`
unlock it in a player build (`--dev` is a menu maturity switch); a per-hand "as the player sees" mode (no use yet); a
separate tool window as in Remake.

**Order.** Terrain layers (passability and tile flags, grid, height, kind) with the minimap; then unit routes and
occupancy; AI layers when AI work starts; generator layers with the generator. Terrain layers come first because editor
and generator need them; rejected: AI first, which has little to show yet (no influence or navmesh data exists).

**First host: a match behind the flag**, because `game/src/editor_screen.hpp` is a placeholder with no map view or
document. Rejected: waiting for the editor screen, which would leave the module untried in game.

## Module

`kr_add_module(gizmo DEPS core data sim render SOURCES ...)`, added in `src/CMakeLists.txt` by G1; G2 adds `ui` and G6
adds `ai`. Only `game` links `gizmo`; `server` does not, and `sim` and `ai` gain no edge.
`render` does not know the module: the draw-list types live in `render`, as `UiDrawList` does. Rejected: the code inside
`game` (tournaments and replays would have to link all of `game`); the layers inside `render` (they need `ai`).

## Interfaces

`render/include/kr/render/map_draw_list.hpp`, plain data without GL (`TileRect` is `render::TileRect` from
`terrain_appearance.hpp`, half-open; not the `sim::TileRect` of `walk_connect.hpp`):

```cpp
namespace kr::render {
    struct Rgba8    { std::uint8_t r = 0, g = 0, b = 0, a = 0; };
    struct MapPoint { std::int32_t x = 0, y = 0; };   // 1/256 tile from vertex (0, 0), height excluded
    struct MapLine  { MapPoint from, to; Rgba8 colour; };                     // one screen pixel wide
    struct MapMark  { MapPoint at; std::uint16_t size = 0; Rgba8 colour; };   // upright square, edge in 1/256 tile
    struct MapLabel { MapPoint at; std::string text; Rgba8 colour; };          // added by G5
    struct TileColourField { TileRect rect; std::vector<Rgba8> colours; };   // row-major over rect, a == 0: no tint
    struct MapDrawList {
        TileColourField field;
        std::vector<MapLine> lines;
        std::vector<MapMark> marks;
        std::vector<MapLabel> labels;
        void clear() noexcept;
    };
}
```

`render/include/kr/render/map_draw_renderer.hpp`: `MapDrawRenderer`, created like `TerrainRenderer` (a result holding
the renderer or an error), with:

```cpp
void upload(const MapDrawList& list);
void drawGround(const TerrainCamera&, Viewport, std::uint32_t heightsTexture) const;   // field, under sprites
void drawTop(const TerrainCamera&, Viewport, std::uint32_t heightsTexture) const;      // lines and marks, over them
```

The height comes from `TerrainRenderer::heightsTexture()`, so the layers follow the ground as drawn. Lines are split at
tile edges and at the NW-SE diagonal to stay on the surface. No fog is applied.

`gizmo/include/kr/gizmo/{source,layer,registry}.hpp`:

```cpp
namespace kr::gizmo {
    // Borrowed pointers, valid for the call. A missing member hides the layers that need it.
    struct Source {
        const sim::Terrain* terrain = nullptr;
        const sim::PassabilityCache* passability = nullptr;
        const sim::World* world = nullptr;
        std::span<const ai::Assignment> controllers;    // added by G6
    };
    using Needs = std::uint8_t;
    inline constexpr Needs kNeedsTerrain = 1, kNeedsPassability = 2, kNeedsWorld = 4;
    inline constexpr Needs kNeedsAi = 8;                // added by G6
    enum class Swatch : std::uint8_t { Fill, Hatch, Outline };          // how a colour lies on a tile
    struct LegendEntry { std::uint32_t name; render::Rgba8 colour; Swatch swatch; };   // text id; 0: unnamed step of a row
    struct LayerInfo { std::string_view id; std::uint32_t name, group;   // text ids
                       Needs needs; std::uint8_t minimapRank; std::span<const LegendEntry> legend; };
    [[nodiscard]] constexpr int zoomBand(float pixelsPerTile) noexcept;   // same primitives within a band

    class Layer {
    public:
        virtual ~Layer() = default;
        [[nodiscard]] virtual const LayerInfo& info() const noexcept = 0;
        [[nodiscard]] virtual render::Rgba8 tileColour(const Source&, sim::TilePos) const;   // a == 0: none
        [[nodiscard]] virtual render::Rgba8 minimapColour(const Source&, sim::TilePos) const;   // default: tileColour
        virtual void primitives(const Source&, const render::TileRect& visible, float pixelsPerTile,
                                render::MapDrawList& out) const;
    };

    class Registry {   // owned by the host, no global
    public:
        void add(std::unique_ptr<Layer> layer);
        [[nodiscard]] std::span<const std::unique_ptr<Layer>> layers() const noexcept;
        bool setEnabled(std::string_view id, bool enabled) noexcept;   // false: unknown id
        [[nodiscard]] bool enabled(std::string_view id) const noexcept;
        [[nodiscard]] std::uint32_t revision() const noexcept;         // changes with every change
    };

    [[nodiscard]] Registry makeStandardRegistry();   // every layer, all off
    void compose(const Registry&, const Source&, const render::TileRect& visible, float pixelsPerTile,
                 render::MapDrawList& out);          // clears out, blends the enabled fields
    [[nodiscard]] render::Rgba8 composeTile(const Registry&, const Source&, sim::TilePos);
}
```

The source holds `Terrain`, not `TerrainView`, because mine-site bits are only on `Terrain::mineSiteAt`. A match passes
`&world.terrain()`, `&world.passability()` and `&world`: the true state, not the hand's seen view. An editor passes its
display world in the same three members. One registry filtered by `Needs` serves all
hosts; rejected: a layer list per host, which would drift. Grid lines are dropped below 8 pixels per tile, marks below 12 (labels likewise, from G5).

The layers, by id: `passability.` `walk`, `wolf`, `fish`, `crab`, `walk_road`, `walk_areas` (areas of walking units),
`diagonals`; `tiles.` `locks`, `overlays`, `base`, `deposits`, `mines`; `terrain.` `grid`, `height`, `kind`,
`steepness`. Every layer that marks whole tiles belongs on the minimap; diagonals, grid and kind do not.

| Layers | Data | Drawn as |
|---|---|---|
| Passability (5 types), walk areas, diagonal blocks | `PassabilityCache` | field, marks |
| Locks, overlays, base override, deposit | `Terrain` | field |
| Mine sites | `Terrain` | tile outlines |
| Grid, height, kind | `Terrain` vertex data | lines; field (mean of corners); vertex marks |
| Steepness (too steep for a house), slice A4 of [editor.md](editor.md) | `Terrain` heights with `sim::slopeBelow` | hatching |
| Routes | `World::units()`, `Unit::next`, `WalkAction::route` and `routeIndex` | lines |
| Occupancy, jam, unit state | `World::occupancy()`, `vertexOccupancy()`, `jamAt`, `Unit::action` and `task` | field, labels |
| AI defence and attacks | `ClassicController::setup`, `positionGroups`, `attacksFired` | marks, labels |

Generator fields (named scalar grids) get a `Source` member when a generator exists, as plain data, so `gizmo` never
depends on it.

**Missing accessors**, all needed only by G6:

```cpp
// host/host.hpp: the set is private; empty when there is none
[[nodiscard]] std::span<const ai::Assignment> controllers() const noexcept;
// game/src/game_session.hpp: the host's; empty for a guest
[[nodiscard]] std::span<const ai::Assignment> controllers() const noexcept;
// ai/classic_controller.hpp: m_responding is private
[[nodiscard]] const std::vector<bool>& respondingPositions() const noexcept;
```

## Toggle widget

`gizmo/include/kr/gizmo/toggle_panel.hpp`:

```cpp
class TogglePanel {
public:
    // One checkbox per layer whose needs are within `available`, under `parent` inside `box`.
    TogglePanel(ui::UiTree&, ui::ControlId parent, ui::Box box, const Registry&, Needs available,
                const data::LocalizedTexts&);
    void handle(const ui::UiUpdate&, Registry&);   // checkboxes and group headings, then shows the registry
    int height() const;                            // changes with folding and with shown legends
};
```

The tree belongs to the host and must outlive the panel. `handle` reads the registry's state back, so a host that
switches a layer by another route (a hotkey) calls it every frame. Titles, names and legends are own texts (ids from
10100) read at construction. The match owns a small `UiTree` of its own rather than opening `PanelUi`'s private one,
feeds `UiUpdate` to `handle`, draws it with `GameUi::drawTree`, and must not pass the pointer to the map while
`UiTree::hovered()` is not `kNoControl` (TODO: where `MatchScreen` applies that; not verified). No new hotkey in a
match; the editor's are in [editor.md](editor.md#input).
## Match host

- **Flag**: `--gizmo` or `--gizmo=id,id`, parsed next to `--terrain-editor` in `command_line.cpp`, added to
  `kCommandLineUsage`; new `ApplicationOptions` members hold the flag and the ids. An unknown id is a warning.
- **Drawing** in `GameSession::draw`: `drawGround` after `TerrainRenderer::draw`, `drawTop` after the tile outlines and
  before the hover highlight. Labels are projected per frame and drawn with the UI glyphs.
- **Minimap**: one layer alone tints it, because several mix into colours that say nothing: of the enabled layers with a
  `LayerInfo::minimapRank`, the one with the lowest rank, sparse layers first (mine sites, deposits, reserved, roads and
  digging, fixed look, passability, steepness, the other passability types, connected areas, height). Each tile takes the
  layer's `minimapColour`, so stripes and frames become a plain colour. `Minimap::rebuild` gains an optional per-tile
  tint callback applied after `paintObjects`, and `MinimapRebuildKey` gains the registry revision (it already refreshes
  every 10 ticks).

## Never in multiplayer

1. The match creates gizmo objects only if a pure function allows it, like `terrainEditorAllowed`
   (`match_launcher.cpp`): `bool gizmoAllowed(bool flag, bool playerBuild, bool guest, std::size_t startSlots)`, true
   for `flag && !playerBuild && !guest && startSlots <= 1`. Otherwise no registry, panel or renderer exists, so no input
   can turn it on.
2. While `GameSession::multiplayer()` is true (it is for every guest) nothing is composed or drawn, which covers players
   joining through another path.
3. The module takes const access only and sends nothing.

The limit: in lockstep every client holds the whole state, so this guards the shipped game, not a modified one.

## Tests

In `tests/gizmo/`, registered in `tests/CMakeLists.txt`, without a window or GL context, because a layer is a pure
function from `Source` to a colour or a `MapDrawList`:

- A small `Terrain` plus a rebuilt `PassabilityCache`: assert the colour or absence of a few tiles.
- Routes and occupancy: a scenario world from `tests/data/scenarios/`; assert a few points.
- Composing every layer leaves the world's state hash (`World::hashState`) unchanged.
- A `Source` lacking a layer's needs composes nothing.
- In `tests/game/`: the `gizmoAllowed` truth table and the `--gizmo` parse.

Not tested: colours, pixels, panel layout.

## Slices

Sizes are estimates (lines read / written); the order among all editor slices is in [editor.md](editor.md#slices).
Each slice that changes the module table updates [overview.md](../architecture/overview.md). Editor hosting is slice C3b of
editor.md.

| Slice | Goal | Files | Read/write | Depends |
|---|---|---|---|---|
| G3 | Lines and marks; walk areas, diagonals, tile flags, grid, height, kind | `render` renderer, `gizmo` layers, tests | 600/400 | G2 |
| G4 | Minimap tint | `game/src/minimap.{hpp,cpp}`, `match_screen.cpp` | 350/80 | G2 |
| G5 | Routes, occupancy, jam, unit state labels | `gizmo` layers, label drawing, tests, scenario | 500/300 | G3 |
| G6 | AI layers, the three accessors | `host`, `ai`, `game_session`, `gizmo` | 400/170 | G5 |
| later | Generator fields | with the generator | ? | generator |

**Look of the box and the layers (C3a).** The box is read at a glance beside a brush, so it shows little and clips
nothing:

- 170 UI pixels wide with 8 px inside the frame; captions and legends are in the light grey font, and names are short
  enough to fit it in English and Polish.
- A legend is shown only for an enabled layer, on rows of its own: small squares in the layer's colours, drawn the way
  the layer marks a tile (filled, striped, framed), with plain labels, in two columns where the names fit. Height is one
  colour scale between "low" and "high"; connected areas are a row of their colours and "cut off".
- Groups fold on a click of their heading, and only those with an enabled layer start open.
- Passability tints only what is blocked: a green tint does not show on grass and says nothing.
- Layers that lie on the same tile differ in the way they mark it, not only in hue, which also serves colour-blind eyes:

  | Layer | Mark | Colours |
  |---|---|---|
  | Passability | tint | red: no way through; no other layer of the editor uses red or orange |
  | Connected areas | tint of what is cut off from the largest walk area, which stays clear | cyan, blue, yellow, white, violet, magenta, repeating |
  | Steepness | diagonal stripes | white: no house |
  | Mine sites | frame inside the tile, dark rim | blue: iron, yellow: gold, magenta: both |
  | Grid | lines on the tile edges | black |

- Kind marks are small and the sand family is pink, apart from the yellow ground.
- The match's box is the same widget.
- Names, group titles and legends are own texts in English and Polish and follow the game's language.
**Layers in the editor (C3b).** A layer earns its place in the editor's box when the map cannot show the thing. The box
is one short list without groups: Passability, Connected areas, Steepness, Mine sites and Grid. Height, Ground and
Deposits are seen in the terrain picture itself; they and the other layers (Wolves, Fish, Crabs, Roads only, Blocked
corners, Reserved, Roads and digging, Fixed look) stay in the match's box behind `--gizmo`. A remembered layer the box
does not offer is not switched on. Which host shows a layer is a property of the layer (`LayerInfo::editorRank`), not a
list in the host.

**Open in the box.** In the match's box the Ground layer can draw purple marks that its legend does not name, and a
legend's last row sits close to the next checkbox. Folding by a click on a heading was not tried with a mouse.
