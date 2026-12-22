# Map editor

Design note, 2026-12-22. Not reviewed, no ADR yet; the new module `mapdoc` and its edges need an ADR
([overview.md](../architecture/overview.md)) before the first slice merges. Scope:
[ADR-0054](../decisions/0054-scope-of-1-0.md). Binding ideas: [editor-generator.md](editor-generator.md). Hosting:
[screen-contract.md](screen-contract.md). File format and the new sim layers (ground under a deposit, post-mountain
heights): [map-format.md](map-format.md). Layers over the map: [gizmo.md](gizmo.md). Code facts: the recon notes
`docs/recon/editor-recon/{editor-host,brushes-undo,feature-scope,edit-gaps}.md` at commit `d03b9000`. Interfaces are
proposals.

## User and scope

The editor is for one person, the owner, and has to be comfortable and readable from the first version; polish for
other players comes last. Remake's editor is the default reference for what a function does, only functions that help a
skirmish map are taken, and the implementation is ours.

### Planned, most important first

The order is the order of work wherever the slices leave a choice.

| # | Function | In Remake | Slice |
|---|---|:---:|---|
| 1 | Open and save a map; Remake maps open and are saved as our copy | yes | S2, C1 |
| 2 | Try the map and return to the edit, without saving first | partly (saves first) | S2 |
| 3 | Undo and redo of everything | yes | S1, C1 |
| 4 | Terrain kind brush with automatic transitions | yes | A1 |
| 5 | Heights: raise, lower, flatten, smooth, constant height | yes | A2 |
| 6 | Players: slots in use, colour, start, team, human or AI | yes | B3 |
| 7 | Start base: finished houses, roads, fields, vineyards | yes | B1 |
| 8 | Deposits: stone, coal, iron, gold; fish | yes | A3 |
| 9 | Trees with density, objects, erase | yes, without density | S2, A3 |
| 10 | Start wares, units, groups, animals; editing a placed house or group | yes | B2 |
| 11 | Map check: missing starts, no way between players, no usable mine site | no | C2 |
| 12 | Resource and building ground counters per player | no | C2 |
| 13 | Layers over the map: passability, grid, steepness | yes | A4, C3 |
| 14 | New map with a chosen size, all grass; an option adds simple random variety (gentle heights, grass kinds, scattered trees) from a seed | partly (generator window) | C1 |

### From Remake, put off

| Function | Until | Reason |
|---|---|---|
| Copy, paste and flip a region | later in phase 10, if missed | speeds work up, not needed to make a map |
| Resize a map | later in phase 10, if missed | the size is chosen when the map is made |
| Random map generator window | phase 11 | the generator is its own phase |
| Economic or tactical map mode | with a use for tactical maps | skirmish maps are economic |
| Goals, alliances matrix | after 1.0 | a skirmish uses the default victory rule and teams |
| Locked houses, units and trade | after 1.0 | campaign missions |
| Fog reveal markers | after 1.0 | campaign missions |
| Mission texts, difficulties, scripts | after 1.0 | campaign missions |

### From Remake, rejected

| Function | Reason |
|---|---|
| Single tiles, their palette and rotation | the brush picks them; hand-picked tiles break when the ground is repainted |
| Transition masks, magic brush, "fix brushes", replacing hand-placed tiles | technical switches that automatic transitions make needless |
| Water flow tricks, "smooth coal", painted dig stages | workarounds for tiles; layered terrain removes the need |
| AI defence positions, scripted attacks, AI building settings | our AI decides by itself on any map |

**Place for the generator.** The generator is a separate module of phase 11 that returns a map document; the editor is
only its interface. Its entry is the New map page, as one more way to start beside plain grass and simple variety, so
that page is built to take another option with its own settings. Until the generator exists the page shows no empty
button for it. How its stages are previewed and regenerated inside the editor is decided in phase 11.

Ideas of our own for later: balance analysis with the generator, peacetime barriers. Mirroring belongs to the
generator, not to editing by hand.

## Decisions

**A map document owns the edited data; a display `World` that never ticks shows it.** The document lives in a new module
`mapdoc`. No edit function enters the match simulation. Rejected:

- a paused `World` edited in place: needs removal and move functions in `sim` that a match must never call, and a
  `World` holds neither the look nor the player setup, so it cannot be saved;
- the renderer reading the document alone: houses, units and panels would need a second drawing and model path;
- the code inside `game`: the generator outputs a document and must not link `game`.

**The document holds the terrain as the player sees it.** Placing a house applies its road, object removal and
flattening to the document at once, and importing a Remake map applies the mission once. Loading our format therefore
applies no terrain effects again (a requirement on [map-format.md](map-format.md)). Rejected: storing unaltered layers
and re-applying at load, which makes the editor show something other than the file and makes a height edit under a
house change meaning.

**Adding an entity inserts it into the display world; removing, moving or undoing one rebuilds that world** from the
document with `content::buildWorld`. Rejected: silent erase and tree writers in `sim` (listed in
`edit-gaps.md`), to be taken only if the rebuild proves slow; its whole cost is unmeasured.

**The kind brush writes vertex kinds only**; the renderer's tables derive the transitions, with masked layers where no
edge tile exists. Rejected: a tile palette (hand picks fight regeneration); automatic intermediate kinds (changes what
was painted); a choice of transition style.

**Steepness is shown, not forbidden**, because cliffs are wanted. The slope rule is asymmetric, so the display uses
`sim::slopeBelow`, never raw height differences. Rejected: clamping slopes while painting.

**One history of per-stroke before/after differences** for terrain, objects, houses, units, fields and player settings.
Rejected: inverse commands (clamps and the cleared tile base and mine bits make them lossy); full snapshots (about
8 bytes a tile, hundreds of MB over 100 steps at 1024); chunk copy-on-write (more bookkeeping, entities still apart).

**Painting obeys the game's placement rules**; what would be invalid is not written. A later terrain stroke that
invalidates something already there leaves it in place and validation reports it. Rejected: silent deletion, except
that a kind stroke removes a deposit whose ground it replaces.

| Target | Valid when |
|---|---|
| Kind, height | not a vertex or tile under a house footprint |
| Deposit | ground suits the resource, no house or object; sets the ground kind under it |
| Tree | walkable soil, no overlay, lock, deposit, object or neighbouring tree |
| Object | tile on the map, no house; a blocking one not on a unit or road |
| House, road, field | `sim::checkHousePlan` / `sim::canPlanField` with all house types released, no unit on it |
| Unit, group | walkable and free (`insertUnit` checks only that the tile is free) |

**Mine sites are recomputed around every painted vertex** with `content::mineSiteFromCorners`
([map-format.md](map-format.md) "Mine sites"), because a kind write clears them. A usable site is a south-facing
mountain foot: both top corners of the tile iron or iron mount (gold likewise) and both bottom corners roadable kinds.
Imported sites that rest on the tile picture instead stay until a corner is repainted. Rejected: deriving in `sim` on
every kind change, which `edit-gaps.md` proposes: it would also open mine sites during a match.

## Module and interfaces

`kr_add_module(mapdoc DEPS core data sim content)`, namespace `kr::mapdoc`. `game` adds `mapdoc` and `gizmo` to its
DEPS; `server` links neither. The data and its file code are `content::MapDocument`, `readKrMap`, `writeKrMap` and
`validateMap` of [map-format.md](map-format.md); `mapdoc` adds editing, history and the display world around them.

```cpp
namespace kr::mapdoc {
    struct PlayerSettings {                             // one location, kept in MapDocument's map and meta
        bool used = false, human = false, ai = false;   // who may take it
        data::Rgb8 color;
        std::uint8_t team = 0;                          // 0: none; written as alliances
        std::optional<sim::TilePos> start;              // the camera's first tile
    };

    // One undoable step. Entries hold old and new values; an entity with no `before` was added.
    struct VertexState { std::uint8_t height, kind, ground, target; };
    struct VertexChange { std::uint32_t vertex; VertexState before, after; };
    struct TileState { std::uint8_t object, overlay, lock, tileBase, mineSite, deposit; };
    struct TileChange { std::uint32_t tile; TileState before, after; };
    using Entity = std::variant<content::MissionHouse, content::MissionUnit,
                                content::MissionGroup, content::MissionField>;
    struct EntityChange { std::optional<Entity> before, after; };
    struct PlayerChange { std::uint8_t player; PlayerSettings before, after; };
    struct Edit {
        std::vector<VertexChange> vertices;
        std::vector<TileChange> tiles;
        std::vector<EntityChange> entities;
        std::vector<PlayerChange> players;
    };
    // What a consumer must redo after an edit, undo or redo.
    struct Change {
        sim::TerrainDirty terrain;                      // vertex rect and mask, not widened
        std::vector<Entity> added;
        bool removedEntities = false;                   // the display world must be rebuilt
        bool players = false;
    };

    // Records one press-to-release. The only way to write the document. Keeps the first old value per
    // vertex or tile and the fraction of slow height painting; keeps `ground` equal to the kind and
    // `target` to the height wherever no deposit holds them apart.
    class Stroke {
    public:
        [[nodiscard]] const content::MapDocument& data() const noexcept;
        void setHeight(std::int32_t x, std::int32_t y, std::uint8_t height);
        void setKind(std::int32_t x, std::int32_t y, sim::TerrainKind kind);  // also tile base, mine sites
        void setTile(std::int32_t x, std::int32_t y, const TileState& state);
        void add(Entity entity);
        void remove(const Entity& entity);              // matched by type, owner and tile
        void setPlayer(std::uint8_t player, const PlayerSettings& settings);
        [[nodiscard]] Change takeChange();              // since the last call
    };

    class EditorDocument {
    public:
        explicit EditorDocument(content::MapDocument data);
        [[nodiscard]] static EditorDocument flat(std::int32_t width, std::int32_t height);   // up to 256
        [[nodiscard]] const content::MapDocument& data() const noexcept;
        [[nodiscard]] Stroke& beginStroke();            // one open at a time
        void endStroke();                               // pushes one Edit, none if nothing changed; drops redo
        [[nodiscard]] Change cancelStroke();
        [[nodiscard]] std::optional<Change> undo();
        [[nodiscard]] std::optional<Change> redo();
        [[nodiscard]] bool unsaved() const noexcept;    // current revision differs from the saved one
        void markSaved() noexcept;
    };

    enum class Shape : std::uint8_t { Circle, Square };
    struct BrushArea { Shape shape = Shape::Circle; std::int32_t radius = 2; };   // tiles, 0..16; 0: one point
    enum class HeightMode : std::uint8_t { Raise, Lower, Flatten, Smooth };
    enum class Falloff : std::uint8_t { Hard, Linear, Smooth };
    struct KindBrush { sim::TerrainKind kind; };
    struct HeightBrush { HeightMode mode; std::int32_t unitsPerSecond; Falloff falloff; };
    struct DepositBrush { data::DepositResource resource; std::uint8_t stage; };
    struct TreeBrush { std::uint8_t densityPercent; std::uint32_t seed; };
    struct ObjectBrush { std::uint8_t object; };        // sim::Terrain::kNoObject erases
    using Brush = std::variant<KindBrush, HeightBrush, DepositBrush, TreeBrush, ObjectBrush>;
    // One sample. `elapsedMs` drives height painting, so speed does not depend on frame rate. `erase`
    // removes what the brush would add.
    void paint(Stroke&, const Brush&, BrushArea, sim::TilePos centre, std::int32_t elapsedMs, bool erase);

    class DisplayWorld {                                // never ticked, saved or sent
    public:
        DisplayWorld(const content::MapDocument&, const content::SimData&, core::Logger&);
        [[nodiscard]] const sim::World& world() const noexcept;
        void mirror(const content::MapDocument&, const Change&);   // writes the rect, inserts or rebuilds
        void settle();                                  // World::commitTerrainEdits()
    };
}
```

Trees use a density target decided by a hash of tile and stroke seed, so holding the brush converges. Flatten takes the
height under the pointer at the press. Smooth blends towards the four neighbours and the two along the mesh diagonal.

**History limit:** 256 MB and 500 steps, oldest dropped first.

**Host screen.** `game::EditorScreen` (today a placeholder) gets the run's parts, like `LaunchContext`:

```cpp
struct EditorContext {
    const StartupAssets& assets; const RunPaths& paths;
    render::TerrainRenderer& terrain; render::WorldSpriteLayer* sprites;   // may be null
    platform::Window& window; platform::Clock& clock; core::Logger& log;
    GameUi& ui; data::Settings& settings;
};
struct EditorSession { mapdoc::EditorDocument& document; mapdoc::DisplayWorld& display; std::uint8_t player; };
class MapTool {          // what the pointer does on the map
public:
    virtual ~MapTool() = default;
    virtual void press(EditorSession&, sim::TilePos, platform::MouseButton) = 0;
    virtual void drag(EditorSession&, sim::TilePos, std::int32_t elapsedMs) = 0;
    virtual void release(EditorSession&) = 0;
    virtual void drawCursor(const EditorSession&, render::TerrainRenderer&, const render::TerrainCamera&,
                            render::Viewport, sim::TilePos) const = 0;
};
class EditorPage {       // one tab of the side panel
public:
    virtual ~EditorPage() = default;
    virtual void place(ui::UiTree&, int x, int y) = 0;
    virtual void handle(const ui::UiUpdate&, const platform::Input&, EditorSession&) = 0;
    virtual void refresh(ui::UiTree&, const EditorSession&) = 0;
    [[nodiscard]] virtual MapTool* tool() noexcept = 0;              // null: pointer does nothing
};
```

`onEnter` uploads field grounds, wine soil, the terrain with its look and seed, and team colours, as
`GameSession::bindRenderers` does, so it also restores the view after a test match. The camera, `TerrainRenderer`,
`WorldSpriteLayer`, `render::pickTerrain` and `buildWorldDrawList` are used as they are; `makeMapRect` and
`mapPoint` move to `map_view.hpp`.

## Panel

Everything sits on the left exactly as in a match: the same background, width (`kPanelWidth`, 224), minimap
(176 x 176 at 10, 10), tab row, page area (180 x 332) and widgets. The editor does not copy Remake's denser layout and
adds no graphics. The background and minimap code of `PanelUi` moves to a shared piece; the editor does not add modes
to `PanelUi` itself, whose pages and overlays belong to matches.

| Tab (GUI sprite) | Page |
|---|---|
| Terrain (381) | tool buttons Kind, Height, Deposit, Tree, Object; circle or square; the tool's own controls. Kind: size, picture swatches in rows by family, the name of the chosen one. Height: size, slope and speed track bars, a list of modes (raise / lower, flatten, smooth, constant height), a height level for the last. Tree and Object: size, density |
| Town (439) | switch Houses / Units in the title row; Houses is `ui::BuildPanel` (road, field, vineyard, erase, 28 houses); Units lists citizens, warriors (count, columns) and animals |
| Players (392) | player selector with colours; slot used, human, AI, team, colour, set start; that player's counters and warnings |
| Menu (442) | Undo, Redo, New, Open, Save, Save as, Try, Check map, Layers, Settings, Quit |

The active player is visible and switched with one click from every page, showing only the slots the map uses. The
pointer's tile and height are written over the map's top left corner. What Remake's pages look like, and what is worth
taking from them: [editor-panels.md](../research/kam-remake/editor-panels.md).

A click on a placed house or unit opens the game's house or group panel (`housePanelModel`, `groupPanelModel` with the
owner as the local hand); their controls edit the document (stock, inputs, recruits, direction, formation, condition,
delete) instead of sending commands. **Layers** shows `gizmo::TogglePanel` with the source set to the display world's
terrain, passability and world. A steepness layer (too steep to walk, too steep for a house) is added to the gizmo
registry; its layer list has none. The minimap draws the display world with fog off.

The sprite numbers are Remake's and were not looked at in game. TODO: whether the UI can draw terrain kind swatches
from the tileset (else names only), and whether the Houses / Units switch fits the build page's title row.

## Input

| Input | Action |
|---|---|
| Left press and drag on the map | paint or place; one stroke, one undo step |
| Right press and drag | erase; Height: the opposite of raise or lower |
| Arrows, screen edge, wheel | camera, as in a match |
| Ctrl + wheel, Shift + wheel | brush size; strength or density |
| Alt + left click | pick the kind, object or height under the pointer |
| Q, W, E, R | road, field, vineyard, erase on the Houses page |
| Ctrl+Z; Ctrl+Y or Ctrl+Shift+Z | undo; redo |
| Ctrl+S; Ctrl+T | save; try |
| Click or drag on the minimap | move the camera |
| Esc | cancel the running stroke, else the tool or selection, else open the Menu page |

Quit, New and Open ask only when there are unsaved changes ([deviation #112](deviations.md#d112)). Save never
overwrites a map that shipped with the game: such a map is saved under a new name among the player's maps.

## Try map and return

1. Choose the player to play (the selected one, if a human may take it).
2. `writeKrMap` a scratch copy into the game's user folder. The opened map is untouched and no save is needed.
3. Return `Transition::playMap` with that path, the player as `hand` and dynamic fog. The editor stays suspended under
   the match ([screen-contract.md](screen-contract.md)); restart and in-match saves reuse the scratch path.
4. Every end of the match returns to the editor, whose document, history, camera and tool are unchanged.

A failed launch shows its error on the editor. Quitting the program from inside a test match loses unsaved edits; the
first version has no editor autosave. TODO: what the other slots do in a test match of a map with no AI settings until
the phase 12 AI exists (not verified).

## Refresh

`R` is the changed vertex rect `[x0,x1) x [y0,y1)` of a `Change`. The screen mirrors it into the display world, then
passes `change.terrain` to `TerrainRenderer::update`, which widens it itself.

| Derived data | Covers | When |
|---|---|---|
| GPU heights, lighting | `R`; lighting is computed in the shader | each frame |
| Tile looks | tiles around `R`; one more ring for road pictures | each frame |
| Mine sites, deposit ground, placement checks | tiles `x0-1..x1-1`, `y0-1..y1-1` | each sample |
| Passability and connectivity (`settle()`) | tiles around `R`; relabels the whole map | each frame up to 256x256 tiles, else at stroke end |
| Objects and sprites | read live | none |
| Minimap | whole map | on a new revision, at most 10 times a second |
| Gizmo layers | visible rect | keyed on the document revision |
| Counters and warnings | per player | at stroke end |

The relabel costs 1.6 ms at 256 and 24 ms at 1024 ([terrain-state.md](terrain-state.md)). Brush checks during a large
stroke read terrain bytes, not the stale passability cache.

## Validation and counters

Counters per player, within 40 tiles of the start: stone, coal, iron, gold and fish deposits, trees, buildable ground,
**legal iron and gold mine sites**, and ore that no legal site reaches. A legal site is one `checkHousePlan` accepts
for the mine; its ore area is lopsided (`assets_src/houses/work_plans.json`: iron 7 left, 5 right, 11 up, 2 down).

An error blocks Try; a warning does not. `writeKrMap` writes nothing when `validateMap` fails (values, footprints,
overlaps); painting rules keep the editor from reaching that, and the checks below never block Save.

| Check | Level |
|---|---|
| no human slot; a used slot without a start; a used slot without a house or unit | error |
| no legal iron or gold mine site near a start, or far fewer than another player has | warning, shown at that player |
| ore near a start that no legal site reaches | warning |
| starts not connected on foot; no storehouse at a start | warning |
| a house, deposit, tree or unit made invalid by later painting | warning, click moves the camera there |

The counters compare players; they do not show that a map is fair.

## Critical tests

In `tests/mapdoc/`, without a window.

- Undo then redo writes the same document bytes, including tile bases, mine sites, `ground` and `target`, after kind,
  height, deposit, house placement and player edits; a stroke that revisits a tile keeps its first old value.
- A kind stroke leaves the mine sites `mineSiteFromCorners` gives, and painting back restores them.
- The display world's state hash equals that of a match built from the saved document.
- The extracted house placement effects leave mission import results unchanged.
- Try leaves the opened file unchanged.

Format round trips and the Remake conversion test belong to [map-format.md](map-format.md). Not tested: panel layout,
pixels, brush feel.

## Slices

Sizes are estimates (lines read / written). S1 comes first and S2 second. Tracks A, B and C then run in parallel on
disjoint files: S2 creates and registers every file below as a stub, so no track edits a CMake file,
`editor_screen.cpp` or another track's files. `ed/` is `src/game/src/editor/`. F1 to F8 are the slices of
[map-format.md](map-format.md); F7 lands before B1, as both edit `mission_terrain.cpp`.

| Slice | Goal | Module | Files | Read/write | Depends |
|---|---|---|---|---|---|
| S1 | Shared interfaces, document, stroke recorder, history | mapdoc, game | `mapdoc/include/**`, `document.cpp`, `history.cpp`, `ed/{editor_context,map_tool,editor_page}.hpp`, tests | 900/600 | ADR, F1, F2, F5 |
| S2 | Seen in game: open, move the camera, paint trees, save, Try, return | mapdoc, game, content | `mapdoc/src/display_world.cpp`, `editor_screen.{hpp,cpp}`, `shell.cpp`, `map_view.hpp`, `ed/{side_column,try_map}.cpp`, tree brush, stubs | 1600/800 | S1, F3 |
| A1 | Kind brush with mine sites | mapdoc, game | `mapdoc/src/brush_kind.cpp`, `ed/terrain_page.cpp` | 600/300 | S2, F7 |
| A2 | Height brushes | mapdoc, game | `brush_height.cpp`, `ed/terrain_page.cpp` | 300/300 | A1 |
| A3 | Deposit and object brushes | mapdoc, game | `brush_objects.cpp`, `brush_deposit.cpp`, `ed/terrain_page.cpp` | 400/300 | A1 |
| A4 | Steepness layer | gizmo | `gizmo` slope layer | 250/80 | gizmo module |
| B1 | Extract house placement effects; place houses, roads, fields | content, mapdoc, game | `content/src/mission_terrain.cpp`, `mapdoc/src/place.cpp`, `ed/town_page.cpp` | 1100/550 | S2, F7 |
| B2 | Units and groups; selected house and group editing | mapdoc, game, ui | `place.cpp`, `ed/{town_page,selection}.cpp`, build panel title seam | 900/500 | B1 |
| B3 | Players page: slots, teams, colours, starts | game | `ed/players_page.cpp` | 400/300 | S2 |
| C1 | Menu page: undo, redo, new (grass, optional random variety that never makes ground unwalkable), open, save as, unsaved prompts, shipped-map guard | mapdoc, game | `mapdoc/src/new_map.cpp`, `ed/menu_page.cpp` | 650/480 | S2 |
| C2 | Validation and counters | mapdoc, game | `mapdoc/src/validate.cpp`, `ed/check_view.cpp` | 500/350 | S2; shown on B3's page |
| C3 | Minimap with houses and units; layer toggles | game | `minimap.{hpp,cpp}`, `ed/{minimap_view,layers}.cpp` | 500/200 | S2, gizmo G2 and G4 |

## Not verified

Display world build time on large maps; `checkHousePlan` on a world that never ticked; how height editing behaves for
entities with cached screen positions; how a multiplayer map plays when tried without lobby slots. Nothing was built.
