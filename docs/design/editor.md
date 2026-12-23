# Map editor

Design note, 2026-12-22. Reviewed; decided in [ADR-0057](../decisions/0057-mapdoc-module.md). Scope:
[ADR-0054](../decisions/0054-scope-of-1-0.md). Binding ideas: [editor-generator.md](editor-generator.md). Hosting:
[screen-contract.md](screen-contract.md). File format and the new sim layers (ground under a deposit, post-mountain
heights): [map-format.md](map-format.md). Layers over the map: [gizmo.md](gizmo.md). Code facts: the recon notes
`docs/recon/editor-recon/{editor-host,brushes-undo,feature-scope,edit-gaps}.md` in git at `2672b98a`. Interfaces are
proposals.

## User and scope

The editor is for one person, the owner, and has to be comfortable and readable from the first version; polish for
other players comes last. Remake's editor is the default reference for what a function does, only functions that help a
skirmish map are taken, and the implementation is ours.

### Planned, most important first

The order is the order of work wherever the slices leave a choice.

| # | Function | In Remake | Slice |
|---|---|:---:|---|
| 1 | Open and save a map; Remake maps open and are saved as our copy | yes | S2b, F8, C1 |
| 2 | Try the map and return to the edit, without saving first | partly (saves first) | S2b |
| 3 | Undo and redo of everything | yes | done for terrain and objects; B1 to B3 |
| 4 | Terrain kind brush with automatic transitions | yes | A1 |
| 5 | Heights: raise, lower, flatten, smooth, constant height | yes | A2 |
| 6 | Players: slots in use, colour, start, team, human or AI | yes | B3 |
| 7 | Start base: finished houses, roads, fields, vineyards | yes | B1 |
| 8 | Deposits: stone, coal, iron, gold; fish | yes | A3 |
| 9 | Trees by age, every placeable object by category (scattered or stamped one by one), density 1..5 per category, replace, right drag erases, objects scattered while painting ground; [the page](editor-panel.md#objects-page) | yes | A3 |
| 10 | Start wares, units, groups, animals; editing a placed house or group | yes | B2 |
| 10a | Locks of houses, units and trade per player | yes | B1c |
| 11 | [Map problems](#map-problems): what stops the map from starting or painting made invalid | no | C2 |
| 12 | Layers over the map: passability, grid | yes | C3b |
| 13 | New map with a chosen size: grass with rare grass variants and slightly uneven ground, one player, nothing else | partly (generator window) | C1 |
| 14 | Resize a map: tiles added or cut on each of the four sides, shown as a frame on the minimap and applied by a button as one undo step; not live, because a cut also removes houses and units | yes (live) | C5 |
| 15 | Fog reveal markers: discs of a chosen radius, or the whole map, that a player knows from the start; under dynamic fog they are explored but not watched, so enemy houses there show only once sighted; [the page](editor-panel.md#players-settings-ends-336) | yes | C6 |
| 16 | Dynamic fog as a setting of the map: on or off by default, and optionally locked so the lobby cannot change it; the test match uses it | yes | C7 |

### From Remake, put off

| Function | Until | Reason |
|---|---|---|
| Copy, paste and flip a region | later, if missed (B-122) | speeds work up, not needed to make a map |
| Random map generator window | phase 11 | the generator is its own phase |
| Economic or tactical map mode | with a use for tactical maps | skirmish maps are economic |
| Goals, alliances matrix | after 1.0 | a skirmish uses the default victory rule and teams |
| Mission texts, difficulties, scripts | after 1.0 | campaign missions |

### From Remake, rejected

| Function | Reason |
|---|---|
| Single tiles, their palette and hand rotation | the brush picks them and lays their rotation and variants; hand-picked tiles break when the ground is repainted |
| Transition masks, magic brush, "fix brushes", replacing hand-placed tiles | technical switches that automatic transitions make needless |
| Water flow tricks, "smooth coal", painted dig stages | workarounds for tiles; layered terrain removes the need |
| AI defence positions, scripted attacks, AI building settings | our AI decides by itself on any map |

**Place for the generator.** The generator is a separate module of phase 11 that returns a map document; the editor is
only its interface. It works live on the open map as a tab of its own in the left panel, so the tab row must be able to
take one more tab. Until the generator exists there is no empty tab for it. How it works inside the editor:
[editor-generator.md](editor-generator.md#generator).

Ideas of our own for later: balance analysis with the generator, peacetime barriers. Mirroring belongs to the
generator, not to editing by hand.

## Decisions

**A map document owns the edited data; a display `World` that never ticks shows it.** The document lives in a new module
`mapdoc`. No edit function enters the match simulation. Rejected:

- a paused `World` edited in place: needs removal and move functions in `sim` that a match must never call, and a
  `World` holds neither the look nor the player setup, so it cannot be saved;
- the renderer reading the document alone: houses, units and panels would need a second drawing and model path;
- the code inside `game`: as a module of its own, about 2000 lines of document, brush and check code stay free of GL and
  UI by the build, and the tests need no window.

**The editor is the match's map view with the simulation standing still, plus tools.** Loading, animation clock, camera,
drawing of the world, minimap, side panel, buttons and settings are the match's own code; the editor adds only its tools
and pages. It gets its own version of something a match already has only with the owner's consent. A layer or
readout that only repeats what a tool shows anyway is left out, as steepness, connected areas and mine sites were.

**The document holds the terrain as the player sees it.** Placing a house applies its road, object removal and
flattening to the document at once, and importing a Remake map applies the mission once. Loading our format therefore
applies no terrain effects again (a requirement on [map-format.md](map-format.md)). Rejected: storing unaltered layers
and re-applying at load, which makes the editor show something other than the file and makes a height edit under a
house change meaning.

**A placed house settles the ground as a house built in a match does** (slice B1). Placing copies the display world's terrain into a scratch
`sim::TerrainState(terrain, world.passabilityRules())`, sets the entrance road, clears the objects of the plan, calls
`sim::flattenTile` per plan tile and records the changed vertices and tiles in the stroke; the display world holds the
other houses' locks, which the flatten respects. The mission importer stays as it is. Rejected: extracting the
importer's placement effects, because it flattens a separate array in Remake units and takes corner kinds from tile
looks, so the change would be a rewrite that risks every imported mission.

**An edit changes only the entity it touches in the display world.** Adding, removing, moving and undoing insert or erase
that one house, unit, group or field through `DisplayWorld::mirror`. `sim::World` has silent erase functions for it
(`eraseHouse`, `eraseUnit`, `eraseGroup`, `eraseField`), kept apart from what a match uses, so that no command or tick can reach
them. The whole world is built with `content::buildWorld` when a map opens, in tests, where a rebuilt world is the
reference for the edited one, and in the cases `mirror` cannot do in place: a document the world could not take
in completely, a refused entity. Rejected: rebuilding on every removal. Measured in release (`tests/mapdoc/rebuild_measure_test.cpp`, other builds on the
machine) it takes 460 ms at 256x256 with 200 houses, 500 units and 1000 fields, 106 ms on the largest installed map and
4.7 s at 1024, against 33 ms that an edit may take.
**The kind brush writes vertex kinds only**; the renderer's tables derive the transitions, with masked layers where no
edge tile exists. Rejected: a tile palette (hand picks fight regeneration); automatic intermediate kinds (changes what
was painted); a choice of transition style.

**Slopes are not limited while painting**, because cliffs are wanted. No layer shows steepness: whether a house fits is
shown by placing houses, mines included. Rejected: clamping slopes while painting.

**One history of strokes:** before/after differences for terrain and tiles, and for everything else a before/after
snapshot shared between neighbouring steps, so a step costs one copy of a small list and list order survives undo
(houses, units and groups are placed in list order, and a march order names its group by index).
Rejected: per-entity differences (they lose the place in the list); inverse commands (clamps and the cleared tile base and mine bits make them lossy); full snapshots (about
8 bytes a tile, hundreds of MB over 100 steps at 1024); chunk copy-on-write (more bookkeeping, entities still apart).
The exception is a change of the map's size: it moves every position, so its step holds the whole map before and after.

**Placing obeys the game's placement rules; terrain painting is forgiving.** What a tool would place where the game
could not is not written. The kind and height brushes write any vertex: a terrain stroke that invalidates something
already there leaves it in place and validation warns about it, because a nonsensical map is its author's matter.
Rejected: silent deletion, except that a kind stroke removes a deposit whose ground it replaces; refusing the vertex.

| Target | Valid when |
|---|---|
| Kind | every vertex, those under a house, road or field included; what stands there stays |
| Height | every vertex, those under a house included; the house stays and is drawn on the new ground, as in the original's editor |
| Deposit | painted with its ground kind (Stone, Coal, Iron, Gold): a tile whose four corners are that kind, with no house; a map object stays on it |
| Tree | walkable soil, no overlay, lock, deposit, object or neighbouring tree |
| Object | tile on the map, no house; a blocking one not on a unit or road |
| House, road, field | `sim::checkHousePlan` / `sim::canPlanField` with the base class `sim::BuildQueryInputs` (live, everything revealed, no plans) on a display world with all house types released, no unit on it |
| Unit, group | walkable and free (`insertUnit` checks only that the tile is free) |

**The amount of a painted deposit** is the author's digit, 1 to 5, one for each of the four ores, so that ore can be
balanced between players. A tile gets `digit - round(fall * slope / 4)`, where `fall = ring * digit / max(rings,
digit)` (integer division): `ring` counts the rings of tiles from the middle of the brush, round or square as the brush
is, `rings` is how many the brush has, `(size - 1) / 2 + 1`, and `slope` is the page's slider, 0 to 4, halves rounding
up (decided by the owner: a slope slider as on the height brush, 0 for no fall). At 4, the default, the rim of a large
brush gets 1 and a small one steps by 1; digit 5 on a brush of size 9 lays 5 4 4 3 3 from the middle out at slope 2 and
5 everywhere at 0; sizes 0 to 2 lay the digit everywhere. A tile given the full digit overwrites its ore; a tile given
less only raises it, so dragging beside a rich vein does not cut into it, and at slope 0 every tile overwrites.
Rejected: a random mix, which the author cannot control.

**The mask** (decided by the owner) keeps a stroke on the ground it started on: the kind of the vertex under the pointer
at the press. A vertex is painted only when it was of that kind before the stroke, and a tile loses, gets or changes a
deposit, or takes a scattered object, only when all four of its corners were. What the stroke itself has painted does
not count, and kinds are compared strictly (iron and iron mount differ). Off by default.

**A mountain stands on ground of its own** ([ADR-0058](../decisions/0058-ground-under-every-mountain.md)). Painting a
mountain kind (stone, iron, gold) keeps the ground kind and height under it; painting a ground kind over a mountain
replaces both. A height brush on a mountain moves the mountain only, elsewhere the ground. Changing barren rock into
stone needs no height work. A mountain is not held above its ground: a height brush may take its height below `target`.
Coal is no mountain: it lies flat and houses are built on it. It keeps the ground kind under it, which a mined out tile
uncovers, but `target` equals `height` there.

**The editor shows and edits one flat surface.** What is seen is all there is, and hand edits are the last layer on top
of anything a generator makes; generated layers belong to the generator ([editor-generator.md](editor-generator.md)). The
editor offers nothing that reveals the ground stored under a mountain.

**Mine sites are recomputed around every vertex whose kind a stroke changes** with `content::mineSiteFromCorners`
([map-format.md](map-format.md) "Mine sites"), because a kind write clears them. A usable site is a south-facing
mountain foot: both top corners of the tile iron or iron mount (gold likewise) and both bottom corners roadable kinds.
Imported sites that rest on the tile picture instead stay until a corner
changes its kind. Vertex kinds alone do not reproduce the imported sites, so a neighbouring tile may gain a site then;
that is accepted, because the painted ground is what the player sees. Rejected: deriving in `sim` on
every kind change, which `edit-gaps.md` proposes: the stored bits come from the tile picture or the corners and `sim`
keeps no tile id, and every match with stone or coal mining would get another state hash and other mine places, which
the editor does not need.

## Module and interfaces

`kr_add_module(mapdoc DEPS core data sim content)`, namespace `kr::mapdoc`. `game` adds `mapdoc` and
`gizmo` (slice G1) to its DEPS; `server` links neither. The slice that creates a module adds it to
[overview.md](../architecture/overview.md). The data and its file code are `content::MapDocument`, `readKrMap`, `writeKrMap` and
`validateMap` of [map-format.md](map-format.md); `mapdoc` adds editing, history and the display world around them.

```cpp
namespace kr::mapdoc {
    struct EditRules { const content::SimData& sim; const content::ImportData& import; };  // borrowed, outlive the document

    inline constexpr std::size_t kMaxMapPlayers = 24;   // added in the editor; an opened map may have up to 27
    struct PlayerSettings {                             // one location, kept in MapDocument's map and meta
        bool human = false, ai = false;                 // who may take it; `ai` writes both stored AI flags
        data::Rgb8 color;
        std::uint8_t team = 0;                          // 0: none; alliances are rewritten only when a team is edited
        std::optional<sim::TilePos> start;              // the camera's first tile
    };

    struct Entities {                                   // everything in a map that is not terrain
        std::vector<content::MissionHouse> houses;      // list order is placement order
        std::vector<content::MissionUnit> units;
        std::vector<content::MissionGroup> groups;
        std::vector<content::MissionGroupOrder> groupOrders;   // name a group by index
        std::vector<content::MissionField> fields;
        std::vector<content::MissionAlliance> alliances;
        std::vector<content::MissionHouseLock> houseLocks;
        std::vector<content::MissionUnlockRule> unlockRules;
        std::vector<content::MissionGoal> goals;
        std::vector<content::MissionClearUp> clearUps;
        std::array<data::Rgb8, content::kMaxPlayers> playerColors;
        std::array<std::optional<sim::TilePos>, content::kMaxPlayers> centerScreens;
        content::MissionAiSetups aiSetups;
        std::vector<content::MapLocationSetup> locations;      // MapMeta's, index = player
        std::uint8_t defaultHuman;
        TeamNumbers teams;                                     // not in the file, see Players
    };

    // One undoable step.
    struct VertexState { std::uint8_t height, kind, ground, target; };   // ground, target: the layers under mountains
    struct VertexChange { std::uint32_t vertex; VertexState before, after; };
    struct TileState {
        std::uint8_t object, overlay, lock, tileBase, mineSite, deposit;
        data::TileLook look;                            // default on a map without a saved look
    };
    struct TileChange { std::uint32_t tile; TileState before, after; };
    using Entity = std::variant<content::MissionHouse, content::MissionUnit,
                                content::MissionGroup, content::MissionField>;
    enum class EntityKind : std::uint8_t { House, Unit, Group, Field };
    struct Edit {
        std::vector<VertexChange> vertices;
        std::vector<TileChange> tiles;
        std::shared_ptr<const Entities> before, after;  // null when the stroke touched none
        bool rebuild = false;                           // its undo and redo need a new display world
    };
    // What a consumer must redo after an edit, undo or redo.
    struct Change {
        sim::TerrainDirty terrain;                      // vertex rect and mask, not widened
        std::vector<Entity> removed, added;             // an edit in place: the old value and the new one
        bool rebuild = false;                           // more changed than these and the terrain say
        bool players = false;
    };

    // Records one press-to-release. The only way to write the document. Keeps the first old value per
    // vertex or tile and the fraction of slow height painting; keeps `ground` equal to the kind and
    // `target` to the height wherever no mountain stands on the ground.
    class Stroke {
    public:
        [[nodiscard]] const content::MapDocument& data() const noexcept;
        [[nodiscard]] const EditRules& rules() const noexcept;
        void setHeight(std::int32_t x, std::int32_t y, std::uint8_t height);
        void setKind(std::int32_t x, std::int32_t y, sim::TerrainKind kind);  // also tile base, mine sites
        void setTile(std::int32_t x, std::int32_t y, const TileState& state);
        void add(Entity entity);                        // appends; a field goes to its row-major place
        // `index` is the place in that kind's list. Removing a group drops its march orders and renumbers
        // the later groups in the others.
        void remove(EntityKind kind, std::size_t index);
        void replace(EntityKind kind, std::size_t index, Entity entity);   // same kind; a field keeps its tile
        std::optional<std::uint8_t> addPlayer();        // after the last one; none at kMaxMapPlayers
        bool removePlayer(std::uint8_t player);         // later players move down by one
        bool setPlayer(std::uint8_t player, const PlayerSettings& settings);
        bool setDefaultHuman(std::uint8_t player);
        [[nodiscard]] Change takeChange();              // since the last call; clears the terrain's write journals
    };

    class EditorDocument {
    public:
        EditorDocument(content::MapDocument data, const EditRules& rules);
        [[nodiscard]] static EditorDocument flat(std::int32_t width, std::int32_t height,
                                                 const EditRules& rules);                    // up to 256
        [[nodiscard]] const content::MapDocument& data() const noexcept;
        [[nodiscard]] std::size_t playerCount() const noexcept;
        [[nodiscard]] PlayerSettings player(std::uint8_t player) const noexcept;
        [[nodiscard]] std::uint64_t revision() const noexcept;   // changes with every edit, undo and redo
        [[nodiscard]] Stroke& beginStroke();            // one open at a time
        void endStroke();                               // pushes one Edit, none if nothing changed; drops redo
        [[nodiscard]] Change cancelStroke();
        [[nodiscard]] std::optional<Change> undo();     // undo and redo clear the terrain's write journals
        [[nodiscard]] std::optional<Change> redo();
        [[nodiscard]] bool unsaved() const noexcept;    // current revision differs from the saved one
        void markSaved() noexcept;
    };

    enum class Shape : std::uint8_t { Circle, Square };
    // `size`: side in tiles for the tile brushes, 0..32; odd centred on a tile, even on a vertex; 0 is one
    // vertex for the kind brush, one tile for trees and objects. `radius`: the height brush, 0..16.
    struct BrushArea { Shape shape = Shape::Circle; std::int32_t size = 5, radius = 2; };
    enum class HeightMode : std::uint8_t { Raise, Lower, Flatten, Smooth, Constant };
    struct KindBrush { sim::TerrainKind kind; std::uint8_t amount; std::optional<KindScatter> scatter;
                       std::uint8_t slope; std::optional<sim::TerrainKind> mask; };
    // Speed 1..255 (the largest height) units a second at the centre (default 40), slope 1..15 (default 5, a cone); the
    // weight at distance d is (1 - d / (radius + 1)) ^ ((slope + 1) / 6). `level` is the Constant height.
    struct HeightBrush { HeightMode mode; std::int32_t unitsPerSecond, slope; std::uint8_t level; };
    struct TreeBrush { std::uint8_t densityPercent; std::uint32_t seed; };
    struct ObjectBrush { std::uint8_t object; };        // sim::Terrain::kNoObject erases
    using Brush = std::variant<KindBrush, HeightBrush, TreeBrush, ObjectBrush>;
    // One sample. `elapsedMs` drives height painting, so speed does not depend on frame rate. `erase`
    // removes what the brush would add. House footprints, units and fields are read from `display`, terrain
    // bytes from the stroke, the tables from its rules.
    void paint(Stroke&, const sim::World& display, const Brush&, BrushArea, sim::TilePos centre,
               std::int32_t elapsedMs, bool erase);

    // place.hpp. `display` is DisplayWorld::world(), up to date with the changes handed out. False: nothing written.
    bool canPlaceHouse(const content::MapDocument&, const sim::World& display, std::uint8_t player,
                       std::uint8_t type, sim::TilePos entrance);
    bool placeHouse(Stroke&, const sim::World& display, std::uint8_t player, std::uint8_t type, sim::TilePos entrance);
    bool placeRoad(Stroke&, const sim::World& display, std::uint8_t player, sim::TilePos);
    bool placeField(Stroke&, const sim::World& display, std::uint8_t player, sim::TilePos, sim::FieldKind,
                    std::uint8_t stage);                // index into the data's stages; re-stages the same kind
    enum class EraseKind : std::uint8_t { Nothing, House, Field, Road };
    struct EraseTarget { EraseKind kind; std::size_t index; };
    EraseTarget eraseTargetAt(const content::MapDocument&, const sim::World& display, sim::TilePos);
    bool eraseAt(Stroke&, const sim::World& display, sim::TilePos);   // house, else field, else road

    // units.hpp. A unit stands where its type can walk or swim, off every other unit and house plan. A new unit
    // or group takes the next creation order. Citizens face south; citizens and animals start at
    // UnitRules::startPermille of the maximum condition, a placed group at half of it.
    bool canPlaceUnit(const content::MapDocument&, const sim::World& display, sim::UnitType, sim::TilePos);
    bool placeCitizen(Stroke&, const sim::World& display, std::uint8_t player, sim::UnitType, sim::TilePos);
    bool placeAnimal(Stroke&, const sim::World& display, sim::UnitType, sim::TilePos,
                     std::int32_t fishAmount = 0);      // a shoal: 1..255
    struct GroupSlot { sim::TilePos tile; std::optional<sim::TilePos> stands; bool free() const; };
    // Count 1..200, columns 1..25. Only the leader's tile is required; another member whose formation tile is
    // taken stands on the nearest free tile the leader can walk to, and one off the map or with no tile near is
    // left out, as a match places a mission's group. Empty: the group cannot be placed there.
    std::vector<GroupSlot> planGroup(const content::MapDocument&, const sim::World& display, sim::UnitType,
                                     sim::TilePos origin, sim::Direction, std::int32_t count, std::int32_t columns);
    bool placeGroup(Stroke&, const sim::World& display, std::uint8_t player, sim::UnitType, sim::TilePos origin,
                    sim::Direction, std::int32_t count, std::int32_t columns);
    enum class UnitTargetKind : std::uint8_t { Nothing, Unit, Group };
    struct UnitTarget { UnitTargetKind kind; std::size_t index; };
    UnitTarget unitTargetAt(const content::MapDocument&, sim::TilePos);
    bool eraseUnitAt(Stroke&, sim::TilePos);            // a citizen or animal alone, a warrior with its group

    // Never ticked, saved or sent. Between rebuilds ids, unit slots and tree ages may differ from a loaded
    // match; read them for drawing and checks only. Releases every house type of every hand on each build.
    class DisplayWorld {
    public:
        DisplayWorld(const content::MapDocument&, const content::SimData&, core::Logger&);
        [[nodiscard]] const sim::World& world() const noexcept;
        // Erases, writes the rect, inserts, or rebuilds. Writes objects with `setTreeObject`, which marks
        // passability when the blocking changes; writes in the order height, kind, tile base, mine site,
        // deposit, overlay, object, because a kind write clears tile base and mine sites.
        void mirror(const content::MapDocument&, const Change&);
        void settle();                                  // World::commitTerrainEdits()
    };
}
```

Trees use a density target decided by a hash of tile and stroke seed, so holding the brush converges.

The height brush works on the vertices around the one under the pointer and advances in fixed 10 ms steps; the stroke
keeps the time and the fractions not yet applied, so the result does not depend on the frame rate. Flatten takes the
height under the pointer at the press. Smooth moves towards the mean of the four neighbours and the two along the mesh
diagonal, all read before the step writes. Constant sets the level at once. Erasing swaps raise and lower, turns flatten
into roughen (away from the neighbour one right and one up; level ground goes up or down by the stroke's seed) and leaves
the other modes as they are. The height page gives roughen to the left button and flatten to the right one. `elapsedMs` is the time one `paint` call stands for, so a tool that paints several places in a
frame divides it.

**History limit:** 256 MB and 500 steps, oldest dropped first; a shared `Entities` copy counts once.

**Players.** A player is a location of the map, and they are numbered from 0 without a gap. Removing one moves the later
ones down: the file's location list has no gaps, every entry of it counts as a place of the map in the menu and the
lobby, and the number is otherwise only the key of the player's content, which moves with it, colour included. Rejected:
keeping the numbers, which leaves a location nobody may take. Roads and fields have no owner and stay. A new player may
be a person or a computer, has the first default colour not in use, no team and no start, and no computer settings, so
no computer plays it in a test match. The file stores alliances only: teams are read from the alliances held both ways
when a map opens, so a team of one is forgotten on closing. Changing a team rewrites the alliances of the player and of
the members of the old and new team.

**Map defaults and the lobby.** The map's teams, colours, starting place and computer players' settings are defaults for
single player, where one person finds the opponents and alliances ready. The multiplayer lobby imposes none of them on
people: a row starts with no team, a random colour and a random place, and the players set what they want. Only a map
that blocks the choice of teams or colours keeps its own there, and computer-only places keep their settings.

The map's fog setting (dynamic or classic, optionally locked) is applied whenever a map is chosen, on the single map
page and in the lobby; the player's or host's click holds until another map is chosen, and a locked setting is shown
with the checkbox disabled, the room refusing a change. A map without the setting plays dynamic fog in single player
and the host's own last choice in the lobby. A rematch keeps the room as it was, a resumed save keeps its own fog, and
the test match plays the map's value, dynamic without one.

**Player limits.** The editor adds up to 24; the format (`locations`) and the simulation hold 27. A lobby has 12 player
slots, so at most 12 people play, plus the locations only a computer may take.

**Erasing a picture.** The import writes a field's or deposit's ground into the saved look, which the renderer shows
while the corner kinds match. A `TileLook` with `baseTile == data::kNoSavedLook` (new, 0xFFFF) means "no saved look,
draw from the kinds": `tileLook` and `depositTileLook` treat it as no saved look. Removing a field or deposit, or
placing a deposit, sets it and clears `tileBase`, and undo restores both. Rejected: another layer.

**Host screen.** `game::EditorScreen` gets the run's parts, like `LaunchContext`:

```cpp
struct EditorContext {                          // ed/editor_context.hpp
    const StartupAssets& assets; const RunPaths& paths;   // maps are saved under mapsDir
    render::TerrainRenderer& terrain; render::WorldSpriteLayer* sprites;   // may be null
    platform::Window& window; platform::Clock& clock; core::Logger& log;
    GameUi& ui; data::Settings& settings; std::uint64_t mapSeed; std::optional<Camera> camera;
};
struct EditorSession {
    mapdoc::EditorDocument& document; mapdoc::DisplayWorld& display; std::uint8_t player;
    std::filesystem::path mapPath;              // empty for a new map
    std::function<void(const mapdoc::Change&)> apply;   // shows an edit made outside a map tool
};
class MapTool {          // what the pointer does on the map; the screen opens the stroke around press() / release()
public:
    virtual ~MapTool() = default;
    virtual void press(EditorSession&, sim::TilePos, platform::MouseButton) = 0;
    virtual void drag(EditorSession&, sim::TilePos, std::int32_t elapsedMs) = 0;
    virtual void leave() {}                     // the stroke's pointer is off the map
    virtual void release(EditorSession&) = 0;
    [[nodiscard]] virtual bool takesWheel() const noexcept;   // Ctrl and Shift wheel are the tool's
    virtual void drawCursor(const EditorSession&, render::TerrainRenderer&, const render::TerrainCamera&,
                            render::Viewport, sim::TilePos) const = 0;
};
class EditorPage {       // one page of the side panel; owns its root control
public:
    virtual void place(ui::UiTree&, int x, int y);
    virtual void handle(const ui::UiUpdate&, const platform::Input&, EditorSession&);
    virtual void refresh(ui::UiTree&, const EditorSession&);
    [[nodiscard]] virtual MapTool* tool() noexcept;                  // null: a left click selects
    virtual bool escape();                                           // lets go of the tool
    [[nodiscard]] virtual bool textFocus(const ui::UiTree&) const;   // a text field has the keyboard
};
class TablessPage : public EditorPage {     // replaces the tab's page while open
public:
    [[nodiscard]] virtual bool isOpen() const noexcept = 0;
    virtual void close() noexcept = 0;
};
```

A page asks the screen to try, close or reopen through `EditorRequest` (Try, Quit, Save, AskName, Settings).
`onEnter` uploads field grounds, wine soil, the terrain with its look and seed, and team colours, as
`GameSession::bindRenderers` does, so it also restores the view after a test match. The camera, `TerrainRenderer`,
`WorldSpriteLayer`, `render::pickTerrain` and `buildWorldDrawList` are used as they are; `makeMapRect` and
`mapPoint` move to `map_view.hpp`.

## Panel

**Whatever is used or read while a tool is active never sits on a page that replaces the tool**, because going to it
would cost the tool in the middle of the work. It goes in the fixed part of the panel if it fits, on the tool's own page
if it belongs to that tool, and over the map only if neither: there lie one floating box and read-only text. Evidence:
[editor-ui-layout.md](../research/tech-stack/editor-ui-layout.md).

The look and composition of the panel on the left are in [editor-panel.md](editor-panel.md). The editor does not copy
Remake's denser layout. The background and minimap code of `PanelUi` moves to a shared piece; the editor does not add
modes to `PanelUi` itself, whose pages and overlays belong to matches.

A disabled button has no hint, as in a match. Every text exists in English and Polish, the game's own where one fits,
else an own text.

Two pages have no tab and replace the current one: the **validation list**, opened by the problem count, and the
**selected house, unit or group**.

**Tools and pages.** A tool paints only while its page is shown. With no tool chosen, on every page, the pointer is the
magnifier over what a left click would select: with no tab open, on a page without a tool (Players, Menu, the validation
list), with the tool let go or with no ground chosen on the Painting page. Returning to a tool's tab restores the tool
if it was not let go. A tool is let go with Esc, with a second click on its chosen button (a terrain sub-tab, a ground
swatch, a house, a unit), or with a right click on the map where that button does not erase. An ore swatch and an object
category use the second click to step a digit.
A selection is kept as a place in the document (type and tile) and closes when the document no longer holds it, on a
click on empty ground, Esc, a tab or a player square. What the brush draws on the
ground and the highlighted tool button show that a tool is active.

The painting tool draws no outline: the tiles under the brush are shown as a left press would leave them, transitions
included. They are computed with the brush code itself on the document, taken back at once, and drawn by the terrain
renderer as overriding tile looks, so the map, history and minimap stay as they are. With the mask on, the preview is
masked to the kind under the pointer, as a press there would be. The height brush shows its circle or
square with a red dot on each vertex, fainter where it changes less; the tree brush shows its outline.

Over the map's top left corner stand the map's name and under it `X: 12, Y: 7, Z: 40`, both in the grey font, as in
Remake: the tile under the pointer, counted from 1, and the height of its nearest corner. Off the map the last values
stay, and before the pointer first reaches the map only the name shows; the text takes no clicks. What Remake's pages
look like, and what is worth taking from them: [editor-panels.md](../research/kam-remake/editor-panels.md).

Selecting a placed house or unit opens the game's house or group panel (`housePanelModel`, `groupPanelModel` with the
owner as the local hand); their controls edit the document (stock, inputs, recruits, direction, formation, condition,
delete) instead of sending commands. The minimap draws the display world with fog off. The players' starts are marked
only while the Players page is open: on the minimap by the lobby's numbered circles in the players' colours with the
lines that join a team, computer-only players too, and on the map by the game's small grey house (GUI sprite 391), which
also follows the pointer while a start is being set. On the minimap a player without a start has their number where
their storehouse, else their first house, else their first unit or group stands, as on the lobby's preview; one who
owns nothing has none.

**Moving units.** With a citizen, warrior group or animal selected, the right button moves it to the pressed tile on
release, one undo step a move, and the selection stays on it. Held and dragged, the game's direction cursor chooses the
facing of a citizen or group; a click keeps it, and animals only move. A press on any man of the selected group
with a drag only turns the group. A move on which any man would find no place is refused whole, and the preview marks it
as a placement that cannot be made. Esc, a left or middle press and focus loss cancel. Houses do not move.

### The floating box

One box holds the layers and their legend: `gizmo::TogglePanel` with the source set to the display world's terrain,
passability and world, as one list without groups under a title row. It lists the layers that have an
`LayerInfo::editorRank`, in that order: Passability and Grid. A layer earns its
place in the editor when the map cannot show the thing; height, the kind of ground and deposits are seen in the terrain
picture itself.

**Deposit amounts** are not a layer: the editor always writes over each vein the wares it yields
(`mapdoc::depositVeins`), and over each water body its fish, as the original editor does. A vein is one resource's
tiles touching by an edge or a corner; a tile yields its stage times the wares of one dig (three for stone), an
exhausted one nothing; a single tile gets no label. The label is a half-dark box with white Metal digits and a 2 px rim
in the resource's colour, at the mean of the tiles; one that would cover another moves below it. Counted again only
after a history step. Not shown in a match or a test match.

- **Place.** Top right of the map, 170 px wide, 8 px margin, as the match's gizmo panel. Closed by default.
- **Pointer.** A press owns the pointer until release: one that starts on the box never reaches the map, and a stroke
  that starts on the map goes on across the box. While the pointer is over the box there is no brush outline and the
  wheel does not change the brush.
- **Folding.** `L`, the Layers button or a close button in its header. The layers stay drawn. Esc does not close it.
  The box cannot be dragged, so one key must clear it from a map corner the camera cannot scroll out from under it.
- **Remembered.** Open or closed and the enabled layers are kept per user, across sessions and across Try, in the
  `editor` section of the settings file. The match's box does not read them.

The terrain swatches are the base tiles of the tileset, held in the UI atlas as its own pictures.

## Input

| Input | Action |
|---|---|
| Left press and drag on the map | paint or place; one stroke, one undo step. Without a tool: select |
| Right press and drag | Painting and placing tools: nothing is drawn (a right click lets go of the ground, house, tool, unit or start pick; with a warrior it turns the group); trees and objects: erase; Height: the opposite of raise or lower, flatten (left roughens). With a unit or group selected: move it there (see Moving units) |
| Arrows, screen edge, wheel | camera, as in a match |
| Ctrl + wheel, Shift + wheel | brush size; strength |
| Alt + left click | pick the kind, object or height under the pointer |
| Q, W, E, R | road, field, vineyard, erase on the Houses page |
| Ctrl+Z; Ctrl+Y or Ctrl+Shift+Z | undo; redo |
| Ctrl+S; Ctrl+T | save; try |
| Click or drag on the minimap | move the camera |
| L; G | layers box; grid layer |
| 1 to 8 | active player |
| F3 | camera to the next problem, with the validation list open or not |
| Esc | cancel the running stroke, else the tool or selection, else open the Menu page |

The developer keys of a match are F5 to F12, so the editor's 1 to 8 and F3 meet none of them.

Closing the editor asks only when there are unsaved changes ([deviation #112](deviations.md#d112)), on the match's page
for leaving: Close editor and Go back. Closing the window does not ask. A new map or another map is opened from the main
menu's editor page, after closing the editor.

**Save** writes in place only a map in our format. Ctrl+S (like Ctrl+T, from any page) does so at once; the Menu page's
button always asks for the name, offering the current one for such a map. A new map or a Remake map asks for a name from
either. A name other than the open map's becomes a new folder in `Maps`; a name that `Maps` or `MapsMP` already has is
refused. So a map that shipped with the game is never overwritten. A saved Remake map gets its locations, default human,
fight mode, `.txt` flags and texts: the title is the Remake map's name, the description and author come from the `.txt`
and its `.libx`, in English where there are several languages, and `smallDesc` only stands in for a missing `bigDesc`.
It loses the other translations, the mission text files, the `.script` and the scripted events, which the format does
not store; the name entry of a map with scripted events says that these and the mission texts are not saved. Closing the
editor after a save reads the menu's map lists again (`Transition::closeEditor(mapsSaved)`,
`FlowActions::reloadMaps`).

## Try map and return

1. The player to play is the active one if a human may take it, else the default human.
2. `writeKrMap` writes a scratch copy to `<folder of settings.json>/EditorTry/<map name>/<map name>.krmap`
   (`Untitled` for a new map). The opened map is untouched and no save is needed. The folder lies outside `Maps` and
   `MapsMP`, because the map list shows every subfolder of those, and the file carries the map's name, because the match
   takes its name from the file. A copy that cannot be written shows the reason on the Menu page.
3. Return `Transition::playMap` with that path, the player as `hand` and the map's fog (dynamic when the map says nothing). The editor stays suspended under
   the match ([screen-contract.md](screen-contract.md)); restart and in-match saves reuse the scratch path. A save made
   in a test match keeps working after the scratch file is gone, because it holds its own world and start snapshot
   ([saves.md](../architecture/saves.md)).
4. Every end of the match returns to the editor, whose document, history, camera and tool are unchanged. The scratch
   copy is removed then, not on entering the screen, which a restart passes through on its way to loading the copy.

A test match runs without the mission's events. A player who owns nothing gets the whole map revealed in the copy, seen
as explored but dimmed; no goals arise for them, so the match does not end by itself. New maps are flagged playable as
single player.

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
| [Map problems](#map-problems) | whole map | after a step of the history |

The relabel costs 1.6 ms at 256 and 24 ms at 1024 ([terrain-state.md](terrain-state.md)). Brush checks during a large
stroke read terrain bytes, not the stale passability cache.

## Map problems

The editor reports only faults of the map itself. It does not measure resources, compare players or advise the author;
that is the [generator's](editor-generator.md#generator) job.

`mapdoc::checkMap` runs after every step of the history (a stroke's end, undo, redo, a page edit) and on opening,
never during a stroke, so painting costs nothing; it is linear in the map (8 ms for a 256x256 map with 14 000 trees
and 8 players, debug build). The [foot](editor-panel.md#foot) shows the count and opens the list, errors first; a
click on a problem that has a place moves the camera there, and F3 steps through them.

An error blocks Try, which opens the list instead; a warning does not. No problem blocks Save. `writeKrMap` writes
nothing when `validateMap` fails (values, footprints, overlaps); painting rules keep the editor from reaching that.

| Check | Level |
|---|---|
| no location a human may take | error |
| a location of a human without a start (a test match starts all the same); a location of a human or the computer without a house, unit or group | warning |
| a player none of whose houses and men can walk to any other player's (walk areas; needs two players on the map) | warning |
| a house on ground nobody can walk over or with a water, lava or abyss corner; a mine off its ore's site | warning |
| a road where nobody can walk; a field not on soil; a tree on water, lava or abyss; a unit where its kind cannot go, a crab on a road apart | warning, one per connected patch with its tile count |

The ground checks leave out slopes and what stands or lies on the tile, and do not ask for ground one could build or
plant on: maps made for play put houses, roads and trees on slopes, beside rock and on beaches. An imported tile without
transitions is judged by its picture alone, whatever lies on its corners. Ore is not checked: a match takes it from the
tile, and painting other ground removes it.
## Critical tests

In `tests/mapdoc/`, without a window.

Each arrives with the slice that brings what it tests.

- Undo to the start and redo to the end give equal file bytes, including tile bases, looks, mine sites, `ground` and
  `target`, after kind, height, deposit, house placement and player edits, on an imported map, after removing the first
  house and a group with a march order. A stroke that revisits a tile keeps its first old value.
- A kind stroke leaves the mine sites `mineSiteFromCorners` gives; undo restores them exactly, painting back gives the
  corner rule.
- A freshly rebuilt `DisplayWorld` and `buildWorld` of the same document read back from the file, with equal seed and
  fog mode, have equal state hashes.
- A blocking object painted and undone toggles `Walk` after `settle()`; an undone kind stroke restores tile base and mine
  sites in the display world.
- Try leaves the opened file unchanged.

Format round trips and the Remake conversion test belong to [map-format.md](map-format.md). Not tested: panel layout,
pixels, brush feel.

## Slices

Sizes are estimates (lines read / written). The order below covers this note, the slices of
[map-format.md](map-format.md) and G1 to G6 of [gizmo.md](gizmo.md); slices in one row can run in parallel.

| Order | Slices | Notes |
|---|---|---|
| 1 | F3a, S3 | |
| 2 | S2a, then S2b; F5 | F5 after F3a: both edit `original_map.cpp` |
| 3 | F3b, F8, A1, B3, C1 | |
| later | F4, A2 to A5, B1, B2, C2, C3b, G3 to G6 | |
| last | F6 | |

The editor opens every installed map and paints trees with undo; after S2b the whole loop works.

Tracks A, B and C run on disjoint files: S2a creates and registers their files as stubs, so no track edits a CMake
file, `editor_screen.cpp` or another track's files. `ed/` is `src/game/src/editor/`.

| Slice | Goal | Module | Files | Read/write | Depends |
|---|---|---|---|---|---|
| S2a | The left column with tabs, pages without a tab and `EditorPage` / `MapTool`; Undo and Redo working; the anchor for the box over the map with its pointer rule; the tool and page rule; stubs for tracks A to C | game, mapdoc | `editor_screen.{hpp,cpp}`, `ed/side_column.cpp`, `ed/{map_tool,editor_page}.hpp`, stubs | 700/350 | F3a |
| S2b | Save under a new name, guard for shipped and Remake maps, scratch copy, `PlayMap`, return with document and camera | game, mapdoc | `editor_screen.{hpp,cpp}`, `shell.cpp`, `ed/try_map.cpp` | 500/250 | S2a |
| S2c | Close the loop: saving over a map never loses the earlier save, the slow copy test of the installed maps, documents | content, mapdoc | `kr_map.cpp`, tests | 400/150 | S2b |
| S3 | Erase one house, unit or field from the display world without rebuilding it; an edit at 256x256 takes at most 33 ms, and the result equals a rebuilt world | sim, mapdoc | sim's house, unit and field stores, `display_world.cpp`, tests | 700/350 | none |
| A1 | Kind brush with mine sites; `ground` and `target` in the stroke and in kind writes | mapdoc, game | `mapdoc/src/brush_kind.cpp`, `ed/terrain_page.cpp` | 650/380 | S2a, F5 |
| A2 | Height brushes, moving `target` where no mountain stands | mapdoc, game | `brush_height.cpp`, `ed/terrain_page.cpp` | 300/300 | A1; page: C4 |
| A3 | Deposits laid by the kind brush; tree and object controls; the ground under a deposit; erased pictures | mapdoc, game, render | `brush_objects.cpp`, `brush_kind.cpp`, `ed/terrain_page.cpp`, `terrain_appearance.cpp` | 400/300 | A2, F5 |
| A5 | Remove the old terrain brush: `--terrain-editor` with `SetVertexHeight`, `AdjustVertexHeight` and `SetVertexKind`; changes the command format, so it runs the full quick suite | sim, game | | 500/400 removed | A2 |
| B1 | Place houses, roads, fields; erased pictures | mapdoc, game, render | `mapdoc/src/place.cpp`, `ed/town_page.cpp`, `terrain_appearance.cpp` | 750/400 | S2a, S3, B3 |
| B2 | Units and groups; selected house and group editing | mapdoc, game, ui | `place.cpp`, `ed/{town_page,selection}.cpp`, build panel title seam | 900/500 | B1 |
| B3 | Players page: slots, teams, colours, starts; the player selector and keys 1 to 8; the `Entities` snapshot in the history | mapdoc, game | `mapdoc/src/players.cpp`, `ed/{players_page,player_selector}.cpp` | 400/300 | S2a; page: C4 |
| C1 | Menu page with [its buttons](editor-panel.md#menu-and-pages-without-a-tab): new map (grass on slightly uneven ground), save under a name, unsaved prompt, shipped-map guard | mapdoc, game | `mapdoc/src/new_map.cpp`, `ed/menu_page.cpp` | 650/480 | S2b |
| C2 | [Map problems](#map-problems): the checks, among them a warning when a player is cut off from the rest of the map (walk areas of `sim::PassabilityCache`), the problem count, the validation list page, F3 | mapdoc, game | `mapdoc/src/validate.cpp`, `ed/check_view.cpp` | 250/200 | S2a, B3 |
| C3a | The look of [the layer box and its layers](gizmo.md), with names and legends in English and Polish; no editor hosting | gizmo, data, game | `toggle_panel.*`, layer files, `match_gizmo.cpp`, `ui_texts.json` | 400/250 | G3, G4 |
| C3b | Minimap with houses and units; [the floating box](#the-floating-box) with header, legend and remembered state; L and G | game, data | `minimap.{hpp,cpp}`, `ed/{minimap_view,layers}.cpp`, `data` settings | 600/300 | S2a, C3a |
| C4 | The left panel of [editor-panel.md](editor-panel.md) | game | `ed/side_column.cpp`, pages | 400/300 | C3b, A1 |
| C5 | Resize a map on a page of the Menu tab: tiles added or cut per side, frame on the minimap, what a cut removes named before applying, one undo step | mapdoc, game | `mapdoc/src/resize.cpp`, `ed/{menu_page,resize_view}.cpp` | 800/400 | C2 |
| C6 | Fog reveal markers on the player's settings page, with their size; the start marker and the reveal markers are drawn for the chosen player only, because their pictures carry no player colour | mapdoc, game | `mapdoc/src/players.cpp`, `ed/players_page.cpp` | ? | C2 |
| C7 | The map's fog setting (default and lock) in the format, on a page of Options, in the lobby and in the test match | content, game, menu | unmapped | ? | C2 |

**Notes for the next slices.**

- B3, C2, C3: the foot and the shortcuts reach tracks B and C through stubs, so those tracks edit neither
  `side_column.cpp` nor `editor_screen.cpp`: the selector and 1 to 8 in `ed/player_selector.cpp`, the problem count, the
  list and F3 in `ed/check_view.cpp`.
- A2, A3: the tools live in `ed/terrain_page.cpp`; a tool that works on vertices reads `EditorSession::vertex`.
- B3: the active player is `session.player`; a page edit is stroke, `session.apply(stroke.takeChange())`,
  `endStroke`. The screen uploads changed player colours.
- B3: the edits and reads are in `mapdoc` (`Stroke::addPlayer`, `removePlayer`, `setPlayer`, `setDefaultHuman`,
  `EditorDocument::playerCount`, `player`). After one of them, or an undo, `session.player` may be past the last player.
  `Change::players` says the page must be read again.
- B3: `completeRemakeMap` (`mapdoc/src/map_file.cpp`) fills `meta.locations`; `tryPlayer` reads `human` and
  `defaultHuman`. An `EditorDocument` always has at least one location (it adds the first player to a map without
  any), and nothing may be owned by a player without one. A location marked `classicAi` or `advancedAi` with no `aiSetups` entry gets no computer player.
- A2: the height tool passes a frame's time to `paint` once, also when the pointer crossed several vertices, and outlines
  `mapdoc::brushHeightVertices`.
- A mirrored display world does not update its tree registry, so its state hash may differ from a rebuilt one once trees
  were painted. Drawing reads the terrain and is not affected.
- A tree may be painted on the top and left map edge and on a diagonal trap, where a match would refuse to plant one.

## Not verified

How height editing behaves for entities with cached screen positions; how a multiplayer map plays when tried without lobby slots.
