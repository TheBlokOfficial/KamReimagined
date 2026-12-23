# A3: objects page of the map editor

Map for implementers. Paths are from the repo root; `R:` = `D:\Projekty\kam_remake_ref\src\`. [O] Observable, [I] Internal.

## Goal

The Terrain "Objects" sub-tab offers every placeable map object besides trees, without sliders for its own options, and
kind painting can scatter fitting objects. The deposit rule (stored picture, deposit amounts) is **not** in A3: a
separate slice does it in `brush_kind.cpp`, the ground-kind buttons of `ed/terrain_page.cpp` and their tests. A3 starts
after that slice is merged.

## 1. What exists

| Thing | State | Where |
|---|---|---|
| Sub-tabs Ground, Height, Objects | works | `src/game/src/editor/terrain_page.cpp:36-44,341-348` |
| Tree brush | fixed circle 5, 50 %, full-grown only, no controls | `terrain_page.cpp:22-23,229-252` |
| Erase objects | right drag with the tree tool: `ObjectBrush{}` removes any object, never on a field | `terrain_page.cpp:236-243`, `src/mapdoc/src/brush_objects.cpp:102-116,155-161` |
| `ObjectBrush{object}` | one object on every tile of the area; skips houses; blocking ones skip units and roads; no UI picks an object | `brush_objects.cpp:102-116` |
| `TreeBrush{densityPercent, seed}` | per-tile hash, converges; TreeBrush erase = trees and stumps only | `brush_objects.cpp:80-100` |
| Size and shape | `m_area`, shared by Kind and Height, hidden on Objects | `terrain_page.cpp:287-300,396,432-433` |
| Undo, redo | per stroke | `src/mapdoc/src/document.cpp:56-64` |
| Preview | only an outline for trees; `paintAim` (ground preview) is the kind tool's | `terrain_page.cpp:247-252`, `src/game/src/editor_screen.cpp:614-639` |
| Object data | ids 0..255; `data::MapElement` (mapelem.dat: `steps`, `frameCount`, `stump`, `wineOrCorn`, blocking) in `SimData::mapElements`; `map_objects.json` has road removal, fields, tree species, saplings | `src/data/include/kr/data/map_elements.hpp:35-49`, `src/content/include/kr/content/world_assembly.hpp:43-88` |
| Object sprites | trees pack, `StartupAssets::trees`; frame 0 of object = `trees[elements[id].steps[0]]` | `src/game/src/startup_assets.cpp:21-29`, `src/render/src/map_object_layer.cpp:41-54` |

Missing: groups, object choice, density/replace/age controls, object pictures in the UI atlas, scattering while
painting.

### The digit-on-a-button pattern (field and vineyard)

The value shows as a number in the button's lower right corner; there is no slider.

- State: the tool holds the stage and wraps it: `BuildTool::stage`, `stepStage(kind, steps, count)`
  (`src/game/src/editor/build_tool.hpp:27-32`).
- Clicks: the first click (left or right) takes the tool; later ones step, **left +1, right -1**, wrapping
  (`src/game/src/editor/town_page.cpp:199-212`). Right clicks reach the page as `UiClick` with `button`.
- Number: a `Label` added after the flat button, `FontId::Outline`, `TextAlign::Right`, box
  `{x, y + size - 16, size - 3, 16}` (`src/ui/src/build_panel.cpp:73-78`, model field
  `src/ui/include/kr/ui/build_panel.hpp:36-41`). Shown from 1.
- Hint: the button's name plus a note ", growth stage %d of %d" (`town_page.cpp:285-299`, `build_panel.cpp:125-127`).

`TerrainPage::handle` drops every non-left click today (`terrain_page.cpp:354-356`); the stepping buttons need the right
one.

## 3. Recommended scope

| Remake function | Take? | Why |
|---|---|---|
| 10 category buttons [O] `R:gui/pages_maped/terrain/KM_GUIMapEdTerrainObjects.pas:138-152,339-348` | yes, **single choice** (Remake toggles several) | one choice also drives the picture grid, so one row set replaces Remake's two sections |
| Picture grid, single placement [O] same file `:208-217,731-750` | yes: grid of the chosen category | "every placeable object" |
| Density [O] `:352-357` | yes, as a digit 1..5 on the chosen category | |
| Replace objects [O] `:335-337`, `R:terrain/KM_TerrainPainter.pas:1545-1546` | yes | |
| Tree age [O] `:359-366`, `KM_TerrainPainter.pas:483-492` | yes, digit 1..5 (no "stumps": it is a category) | |
| Size, circle/square [O] | yes, the existing shared controls | |
| Erase button [O] `:218-220` | no | right drag already erases |
| Clean-up broom [O] `:331-333`, `KM_TerrainPainter.pas:1541-1542` | no | same as right drag |
| Block tool (object 61) [O] `:222-225` | no | invisible in the editor; no game use known |
| Palette window, its button [O] `:233-299` | no | grid per category covers it |
| Scatter while painting [O] `...TerrainBrushes.pas:277-285` | yes | |

`docs/design/editor.md` row 9 says "no density control in the first release" and `editor-panel.md:171` plans a flat grid
with an erase cell; both need an update by the doc step (the owner's screenshot supersedes them; confirm).

Behaviour:
- **Category chosen, no picture chosen**: left drag scatters the category (`ScatterBrush`, or `TreeBrush` for trees).
- **Picture chosen**: left drag stamps that object on the tile under the pointer (size, density, replace ignored;
  overwrites; `ObjectBrush` with `{.size = 0}` along `forEachOnLine`). Clicking the picture again, or a category, lets
  it go. [O] Remake places one object at the cursor (`R:maped/KM_MapEditor.pas:784`,
  `KM_GUIMapEdTerrainObjects.pas:710-750`).
- **Category clicks**: a click on another category, or on the chosen one while a picture is held, only takes it; a
  further click on the chosen category steps the density (left +1, right -1, wrapping). One density for all categories.
- Right drag on the map erases (unchanged). Ctrl+wheel resizes (add `Tool::Object` to `terrain_page.cpp:396`,
  `takesWheel` true).
- Alt+left on the map picks the object under the pointer: its category and picture (`editor.md:465`).
- Default category: trees. Replace off.
- Density digit 1..5 = 5, 10, 20, 35, 50 % of tiles; default 2 (10 %). Remake: slider 1..30, default 10, chance
  `2 / (400 div d)` per tile and type, 5 % at 10 [I] (`KM_TerrainPainter.pas:1551-1552`). Today's trees are 50 % (5).
- Age digit 1 young, 2 medium, 3 big, 4 full-grown, 5 mixed; default 5 [O] (`...TerrainObjects.pas:378`, all but
  stumps).

## 4. Groups and scattering

New data file `assets_src/objects/object_groups.json` (data, not code tables). Order = button order. Repeats are weights.
[I] Source `R:terrain/KM_TerrainPainter.pas:209-249`; Remake never draws the last entry (`KaMRandom(High(..))`); do not
copy that, draw uniformly over the whole list.

| # | Group | Object ids | Ground filter (kind = tile's) `KM_TerrainPainter.pas:481-539` |
|---|---|---|---|
| 0 | trees | species of `map_objects.json` (no list) | sapling rules (`treeFor`) |
| 1 | mixed | per kind table below; grid: every placeable object in no other group | kind has a row |
| 2 | flowers | 22 23 24 | tile walkable |
| 3 | mushrooms | 17 18 19 21 | 1-3, 5, 6, 9, 10 |
| 4 | stumps | 10-16 25-27 29-31 33-35 37-39 41-43 45-47 49-51 64-66 | 1-7, 9, 10 |
| 5 | deadwood | 190-194 | 1-7, 9, 10 |
| 6 | stones | 0 1 2 3 4 8 9 0 1 2 3 4 | tile roadable |
| 7 | bushes | 210 211 214 210 211 210 211 214 212 213 215 210 211 214 | 7, 8 |
| 8 | cactus | 216-220 | 7, 8 |
| 9 | ruins | 68-73 | tile roadable |

Kind numbers are `sim::TerrainKind` (`src/sim/include/kr/sim/terrain_kind.hpp:10-41`). "walkable" =
`sim::Passability::Walk`, "roadable" = `sim::tileRoadable`, as in `brush_objects.cpp:51-55` and `brush_kind.cpp:24`.

Mixed table (copy the rows from `KM_TerrainPainter.pas:212-236` in this order into `"byKind"`; row name -> our number):
Grass 1, Moss 2, PaleGrass 3, CoastSand 4, GrassSand1 5, GrassSand2 6, GrassSand3 7, Sand 8, GrassDirt 9, Dirt 10,
GrassyWater 12, Swamp 13, SnowOnGrass 15, SnowOnDirt 16, Snow 17, Gravel 23, Coal 24. All other rows are 255: omit.

**Placeable** (grid and draw filter, computed from `mapElements`): `frameCount > 0 && steps[0] > 0 && stump == -1 &&
id != 61 && id != 254 && !wineOrCorn`. [I] Remake's palette filter is the first three (`...TerrainObjects.pas:611-624`);
crops are left to fields. The "mixed" grid additionally drops ids listed in groups 2-9, tree stages
(`treeRules.startAge(id) != 0`) and `isStump`.

**Scatter while painting**: checkbox on the Painting sub-tab, default **off**. Per tile of `brushTiles` whose four
corners are the painted kind: skip if object, overlay, house, field or deposit; with chance `density` place from the
mixed row of the kind, else with chance `density` a tree (`treeFor`, age from the Objects page). Uses the Objects page's
density and age; never replaces. Seed = stroke counter, so a held brush adds nothing. Size 0 scatters nothing. The
preview passes no scatter. [O] Remake: checkbox on the brush page, uses the objects page's types and density (10,
trees + mixed, when never set), `...TerrainBrushes.pas:277-285`, `KM_TerrainPainter.pas:438-443`.

## Signatures

New `src/data/include/kr/data/object_groups.hpp` (+ `src/object_groups.cpp`, model `map_object_rules.cpp`):

```cpp
namespace kr::data {
    enum class ObjectGround : std::uint8_t { Kinds, Walkable, Roadable };
    struct ObjectGroup { std::vector<std::uint8_t> objects; ObjectGround ground; std::vector<std::uint8_t> kinds; };
    inline constexpr std::size_t kObjectGroupCount = 8;   // flowers .. ruins, in file order
    struct ObjectGroups {
        std::array<ObjectGroup, kObjectGroupCount> groups;
        std::array<std::vector<std::uint8_t>, 256> byKind; // empty: nothing suits the kind
    };
    struct ObjectGroupsResult { ObjectGroups groups; JsonError error; bool ok() const noexcept; };
    ObjectGroupsResult parseObjectGroups(std::string_view json);
    ObjectGroupsResult readObjectGroups(const std::filesystem::path&);
}
```

Add `data::ObjectGroups objectGroups;` to `content::ImportData` (`world_assembly.hpp:79-88`), read it in
`loadImportData` next to `src/content/src/world_assembly.cpp:447-453`. Register in `src/data/CMakeLists.txt:27` area and
the copy list `src/app/CMakeLists.txt:14-19`.

`src/mapdoc/include/kr/mapdoc/brush.hpp`:

```cpp
enum class TreeStage : std::uint8_t { Young, Medium, Big, Full, Mixed };
struct TreeBrush { std::uint8_t densityPercent = 50; std::uint32_t seed = 0;
                   TreeStage stage = TreeStage::Full; bool replace = false; };
struct ScatterBrush {                       // objects must outlive the call
    std::span<const std::uint8_t> objects;  // drawn uniformly
    data::ObjectGround ground; std::span<const std::uint8_t> kinds;
    std::uint8_t densityPercent = 10; std::uint32_t seed = 0; bool replace = false;
};
struct KindScatter { const data::ObjectGroups* groups; std::uint8_t densityPercent; TreeStage stage; std::uint32_t seed; };
// KindBrush gains, after whatever the deposit slice added: std::optional<KindScatter> scatter = {};
using Brush = std::variant<KindBrush, HeightBrush, TreeBrush, ObjectBrush, ScatterBrush>;
```

Notes:
- `brushTiles`, the field skip and `paint` dispatch are at `brush_objects.cpp:146-163`.
- Tree stage without new `sim` API: from the sapling, walk ages `plantAge()+1..fullAge()` with `grownObject` (loop at
  `brush_objects.cpp:68-70`), collect the distinct objects, take index 0/1/2 (clamped) or last; `Mixed` draws one.
- `replace`: first pass clears the object of every area tile (not under fields), second places; two passes keep a
  repeated sample stable. [O] Remake clears even where nothing is placed (`KM_TerrainPainter.pas:1545-1546`).
- Scatter placement: without replace only empty tiles; skip overlay, deposit, house; blocking objects
  (`rules.allBlocked || diagonalBlocked`) skip units and roads as `:109-113`. Seed the `core::RandomStream` as `:91-92`.
- Kind scatter: `treeFor` lives in `brush_objects.cpp`; expose one internal function (new
  `src/mapdoc/src/brush_objects.hpp`) called at the end of `paintKind`, after its deposit loop
  (`brush_kind.cpp:199-210` before the deposit slice).

## 2. Widget table (page content box, 180 x 332; y from the content top, T+104)

Height at the smallest window (768): content starts at 371 and may end at 708 = 337 px
(`editor_page.hpp:52-55`, `panel_layout.hpp:38-40`, `tests/game/editor_layout_kam_remake_test.cpp:266-281`). Everything
fits **without scrolling**; only a category with more than 25 objects pages (mixed, stumps). Title "Obiekty" and
sub-tabs exist. New controls: default anchors (left, top), no margins of their own, under a new panel
`m_objectControls` {0,0,180,332}; size/shape stay in `m_brushControls`, now visible on all three tools. The size bar is
the existing shared slider and stays.

| Widget | Type / style | Sprite | Font, colour, align | Position, size |
|---|---|---|---|---|
| Size bar, caption "Pędzel" | existing track bar 0..32 | UI stone | Metal caption | 0,0 130x40 |
| Circle, square | existing flat buttons | GUI 592, 593 | - | 136,19 / 159,19 21x21 (as today) |
| Category 0..9 | `addFlatButton`, `down` = chosen; hint = name, on the chosen one plus ", density %d of 5" | object picture: first placeable id of the group; trees: species 0 `full`; mixed: its first grid object | - | x=1+36c, y=46+36r, c 0..4, r 0..1; 34x34 (ends 116) |
| Density digit (chosen category only) | `addLabel` after the buttons, one moved to the chosen button | - | Outline, white, right | button x, y+18, 31x16 |
| Replace "Zastąp obiekty" | `addCheckbox`, `wrap` | bevel | checkbox default font (as players page), white, left | 0,120 180x20 |
| Object cell 0..24 (not trees) | `addFlatButton`; `down` = stamped; hint = object number; unused hidden | object picture | - | x=1+36c, y=146+36r, r 0..4; 34x34 (ends 324) |
| "More" cell (only >25 objects) | 25th cell, no sprite, `text` ">"; cycles pages of 24 | - | Outline, white, centred (flat-button text) | 145,290 34x34 |
| Tree age button (trees only) | `addFlatButton`; click steps (left +1, right -1); hint "Wiek drzew: <step>" | tree picture of the shown age (mixed: full) | - | 1,146 34x34 |
| Tree age digit (trees only) | `addLabel` | - | Outline, white, right | 1,164 31x16 |
| Painting sub-tab: "Dodaj obiekty" | `addCheckbox`, `wrap`, in `m_kindControls` | bevel | as above | 0,304 180x20 (swatches end 296) |

Age hint steps: "Młode", "Średnie", "Duże", "Dorosłe", "Różne". Object numbers under pictures (screenshot) are left to
the hint: flat buttons draw no text with an icon (`src/ui/src/widgets.cpp:1050`).

**Object pictures** (`src/game/src/game_ui.{hpp,cpp}`): UI atlas slots have a fixed size, and `setPicture` requires it
(`src/render/src/ui_renderer.cpp:517-525`). Append 256 blank 32x32 pictures after the terrain kinds and editor icons in
`atlasPictures` (`game_ui.cpp:39-43`; icons stay at `kTerrainKindCount + icon`, `editor_icons.cpp:90`), so object `id`
is `tree.picture(kTerrainKindCount + EditorIcon::Count + id)`. Add `setObjectPictures(mapElements, trees)` beside
`setTerrainPictures` (`game_ui.cpp:250-259`), called at `src/game/src/application.cpp:376-378`: centre the frame-0
sprite on the canvas, shrinking (keep proportions, never enlarge) what exceeds 32x32.

**Page wiring**: `TerrainPage` gains `const data::ObjectGroups&`, `mapElements`, `const sim::TreeRules&` in its
constructor (built at `src/game/src/editor/side_column.cpp:46`; also `editor_layout_kam_remake_test.cpp:187`). The kind
tool reads density, age and the checkbox from the page. Size 0 already means one tile for tile brushes (`brushTiles`
clamps to 1).

**Texts** (`assets_src/texts/ui_texts.json`, `src/data/include/kr/data/own_texts.hpp`): own ids from 10270 (highest used
10269 at the time of mapping; the deposit slice may take some): 10 category names, "density %d of 5", replace, tree age,
5 age steps, "add objects"; English and Polish.

### Spots of `terrain_page.cpp` / `.hpp` A3 changes (merge with the deposit slice)

Line numbers are before the deposit slice.

| Spot | Change | Near the ground-kind buttons? |
|---|---|---|
| `.cpp:22-23` | remove `kTreeArea`, `kTreeDensityPercent` | no |
| `.cpp:45-71` | add object-page layout constants; leave `kSwatch*` alone | adjacent |
| `.cpp:156` (`KindTool::drag`) | set `scatter` on the `KindBrush` | **yes**: the deposit slice probably edits this line |
| `.cpp:229-252` | `TreeTool` -> `ObjectTool` (brush choice, stamp, pick, outline) | no |
| `.cpp:274` | constructor parameters | no |
| `.cpp:315-316` | scatter checkbox after the swatch loop, before `m_heightControls` | **yes** |
| `.cpp:334` | `m_objectControls` and its widgets, appended | no |
| `.cpp:346-347` | return `&m_objects` | no |
| `.cpp:353-356` | let right clicks through for category and age buttons; keep them ignored elsewhere, **swatches included unless the deposit slice already takes them** | **yes** |
| `.cpp:365` | new category / cell / age branches before the final `else`; do not touch the swatch branch body `366-373` | adjacent |
| `.cpp:396` | `sized` includes `Tool::Object` | no |
| `.cpp:432-434` | `m_brushControls` visible on all tools; add `m_objectControls` | no |
| `.cpp:448` | object-page refresh block before the swatch loop `449-451` | adjacent |
| `.hpp:100-115,169` | replace `TreeTool` | no |
| `.hpp:122,136-169` | constructor, new members, appended after the height ones | no |

The deposit slice's digit on a swatch should follow the pattern above; A3's right-click handling then only extends it.

## 6. Slices, steps, tests

**A3a, data and brushes** (first, after the deposit slice because it edits `brush.hpp` and `brush_kind.cpp`). Read ~1000 /
write ~400. Files: `data/{include/kr/data/object_groups.hpp,src/object_groups.cpp,CMakeLists.txt}`,
`assets_src/objects/object_groups.json`, `content/{include/kr/content/world_assembly.hpp,src/world_assembly.cpp}`,
`app/CMakeLists.txt`, `mapdoc/{include/kr/mapdoc/brush.hpp,src/brush_objects.{hpp,cpp},src/brush_kind.cpp}`, `tests/`.
Steps: data file and parser; `TreeStage`, `ScatterBrush`, `replace`; `KindScatter`.

**A3b, page** (after A3a). Read ~1500 / write ~450.
Files: `game/src/editor/terrain_page.{hpp,cpp}`, `side_column.cpp`, `game/src/game_ui.{hpp,cpp}`, `application.cpp`,
`ui_texts.json`, `own_texts.hpp`, layout test, `docs/design/editor-panel.md` rows.
Steps: pictures; texts; controls per table; `ObjectTool`; scatter checkbox. Tick every table row.

Critical tests (A3a only; none for layout or pixels):
1. `tests/mapdoc/brush_test.cpp` (model `:33-49`): `ScatterBrush` and kind scatter give the same objects for the same
   seed, a repeated stroke changes nothing, nothing lands on houses, fields, roads or deposits; `replace` likewise.
2. Parser: `object_groups.json` rejects a bad id, kind or ground, and the shipped file parses (register any new test
   file in `tests/CMakeLists.txt`).

Checks: `tools/check.ps1 -Filter "^mapdoc\."`, `^data\.`, `^game\.`; `tools/kr.ps1 format`. A3a adds a shared data and
build file, so it runs the full quick suite (contract "Checks"). Layout test needs `KR_KAM_REMAKE_DIR`.

**Done when**: every table row is built and fits at 768; each category scatters only on fitting ground; a picked picture
stamps and right drag erases; the density and age digits step both ways and act; replace acts; the checkbox scatters
while painting and is off by default; tests green.

## A5 overlap

No A3 file holds `--terrain-editor`, `SetVertexHeight`, `AdjustVertexHeight` or `SetVertexKind` (grep over `src`,
`tests`). Near misses: `src/game/include/kr/game/application.hpp` holds them (A3 does not edit it; `application.cpp` is
edited and does not); `tests/CMakeLists.txt` and `src/game/CMakeLists.txt` may be touched by A5 when it deletes files
(A3 touches the former only for a new test file).

## Not verified

Object sprite sizes; which ids in the lists are empty in mapelem.dat (the placeable filter drops them); how many objects
fall into "mixed" (number of grid pages); test run of anything.
