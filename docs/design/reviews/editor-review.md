# Review: map editor, map format and gizmo

Targets: [editor.md](../editor.md), [map-format.md](../map-format.md), [gizmo.md](../gizmo.md) (2026-12-22), read against
`main` at `a7cd796d`. Nothing was built or measured; statements marked "inference" were not read in full.
Note lines are cited as `editor.md:NN`, `map-format.md:NN`, `gizmo.md:NN`.

## Verdict

| Document | Verdict | Condition |
|---|---|---|
| map-format.md | approve with fixes | M1 to M4 before the ADR |
| editor.md | approve with fixes | blockers E1 and E2, then E3 to E8, before the ADR; slices replaced by the order below |
| gizmo.md | approve with fixes | G1 and G2 (findings) before slice G1 |

The main choices hold: a document that owns the data with a display `World` that never ticks; `OriginalMap` as the one
input of `buildWorld` for both formats; a folder with JSON and a binary layer file; neutral draw lists over const reads.
What does not hold yet is the undo and brush interface, the derivation of `ground`, and the order of slices.

## Settled contradictions

### 1. Mine sites: one function in `content`, called by the editor

**Decision.** `content::mineSiteFromCorners` (slice F7) is the only corner rule. The importer uses it for its corner half,
the editor's `Stroke` and the generator call it after every kind write. `sim` keeps reading the stored byte and derives
nothing.

**Reasons.**

- The stored bits come from two halves, the tile picture or the corners (`src/content/src/mission_terrain.cpp:892-912`).
  `sim` keeps no tile id, so a derivation in `TerrainState::setKind` could not reproduce the tile half.
- Every match with stone or coal mining would get another state hash and other mine places, and the editor needs none of it.
- The claim in `edit-gaps.md` 1.4 that this restores the original's behaviour does not hold for coal. In the reference a
  spent coal tile changes only its own base tile (`KM_Terrain.pas:3721-3753`) and the check reads only the tile's own
  picture and corners (`KM_Terrain.pas:1226-1243`), so mining coal neither opens nor closes a site next to it. Stone was not
  traced.

**Edits.** `editor.md:112-116`: replace the last reason ("it would also open mine sites during a match") with the first two
reasons above. `map-format.md:233-237`: the same, and delete the closing sentence about the missing follow-up research.
`edit-gaps.md` is a recon note and stays as it is.

**Outside these designs.** Today a mined coal tile writes `Dirt` to its four corners (`src/sim/src/ore_dig.cpp:73-77`), and
each write clears the mine sites and tile bases of all tiles around the vertex (`src/sim/src/terrain.cpp:49-57`). A mine
site beside coal is therefore lost, which the reference does not do. It belongs with F6 or a separate bug fix.

### 2. Try runs from a scratch copy; Resize is not in the menu

**Decision.** Try writes a scratch copy and plays it; saving first is not required. Resize is left out of the Menu tab.

**Reasons.** Both points in screen-contract.md section 8 date from 21.12. The function table of `editor.md`, which the owner
decided on 22.12 (`editor-generator.md:33`), has "without saving first" (row 2) and puts Resize off. The code needs no
change for it: the launcher only wants a path (`src/game/src/screen_flow.cpp:72-77`, `src/game/src/editor_screen.cpp:104-109`),
and the scratch file still satisfies "the launcher loads from disk".

**Edits.** In `screen-contract.md`:

- line 50: "Quick play launches a scratch copy of the edited map through `MatchLauncher`";
- lines 259-261: "Quick play runs a file: the editor writes a scratch copy and passes its path. The file is the full input
  to the launcher";
- line 305: "Editor Menu tab: the buttons listed in editor.md"; delete "Resize";
- lines 309-311: "Quick play writes a scratch copy and runs it as a single-player game; the opened map and the unsaved state
  stay as they are";
- lines 205-206: "`PlayMap` by launching the given file".

In `editor.md:296` fix the path: `<user folder>/EditorTry/<map name>/<map name>.krmap`. The folder must lie outside `Maps` and
`MapsMP`, because `MapCatalog::scan` lists every subfolder of those (`src/content/src/map_catalog.cpp:111-130`), and the file
must carry the map's name, because the match takes its name from the stem (`src/content/src/match_assembly.cpp:252`).
Add: "A save made in a test match keeps working after the scratch file is overwritten, because it holds its own world and
start snapshot (saves.md)".

### 3. Slice order: the first slice shows a map in the editor

**Decision.** Yes, a shorter path holds. `content::assembleMatch` already returns everything a view needs (world, look,
colours, start tile: `src/content/src/match_assembly.cpp:245-257`), so opening and viewing a map needs no document, no format,
no new module and no ADR. The editor is visible after one slice instead of five.

| Order | Slice | Scope | Module | Depends | Read/write |
|---|---|---|---|---|---|
| 1 | **S0 Open and look** (new) | `EditorContext` from `Shell`; open a listed map through `assembleMatch`, a new map as flat `sim::Terrain` through `buildWorld`; draw terrain, field grounds, objects, houses and units without fog; camera, pointer pick, tile outline; `onEnter` binds the renderers again; Quick play and Quit stay. Files: `editor_screen.{hpp,cpp}`, `shell.cpp`, `map_view.hpp`, the two moved helpers in `match_screen.cpp:54` and `game_input.cpp:1089` | game | none | 1100/350 |
| 1 | F1 | As designed, plus the declaration of `MapDocument` in its own header | content | ADR format | 500/600 |
| 1 | F7 | As designed | content | none | 250/100 |
| 2 | **S1 Paint and undo** (smaller) | Module `mapdoc`: `EditorDocument`, `Stroke` for tiles and vertices, history, `DisplayWorld` with `mirror`, the tree and object brush; in game: left drag paints trees, right drag erases, Ctrl+Z and Ctrl+Y. No entity or player edits, no page interfaces, no `ground` or `target` | mapdoc, game | S0, F1, ADR `mapdoc` | 1000/600 |
| 2 | F2 | As designed | content | F1 | 500/600 |
| 2 | G1 | As designed without the AI parts (finding G1) | render, gizmo, game | after S0, ADR `gizmo` | 1100/550 |
| 3 | **F3a Load ours** (part of F3) | `loadMapFile` dispatch, the `.dat` and `.txt` reads of `assembleMatch`, `MapCatalog::scan` listing our maps with size, locations and texts; an empty preview in the menu pages; single player only | content, menu | F2 | 700/300 |
| 4 | **S2 Save, Try, return** (smaller) | Save under a new name, guard for shipped and Remake maps, scratch copy, `PlayMap`, return with document and camera; the left column with tabs and `EditorPage` / `MapTool`; stub files for tracks A to C | game, mapdoc | S1, F3a | 900/450 |
| 4 | F5 | As designed with findings M1 to M4 | sim, content | F1, after F3a (both edit `original_map.cpp`) | 700/400 |
| 5 | **F3b Play ours in a lobby** (rest of F3) | `mapContentHash`, lobby hands, disabled locations, the hash cache of the lobby, a check with the dedicated server | content, game, server | F3a | 500/200 |
| 5 | A1, B3, C1 | Tracks as designed; C1 loses undo and redo, which S1 has | | S2; A1 also F7 | as designed |
| later | F4, A2 to A4, B1, B2, C2, C3, G2 to G6 | As designed; B1 changes with finding E6; A3 needs F5 | | | B1 750/400 |
| last | F6 | After the owner's two answers | sim, render | F5 | 500/250 |

What the owner sees: after S0 every installed map open in the editor; after S1 painting with undo; after S2 the whole loop.
Until F4 a map in our format shows no preview picture in the menu, because the pages read `.map` and `.dat` themselves
(`src/menu/src/map_editor_page.cpp:322-332`); F3a must make them show an empty picture, not an error.

### 4. Rebuilding the display world: the design survives if it is slow

**Decision.** Keep the rebuild. It hides behind `DisplayWorld::mirror`, so a faster way changes one function and no caller. It
runs per removal, move or undo of an entity, never while painting terrain or objects, and the editor offers at most 256
tiles a side. The known part, the full relabel, is 1.6 ms at 256 and 24 ms at 1024.

**Measure in S1** (the slice that brings `DisplayWorld`), as a `[slow]` test that prints and does not assert: rebuild from the
document at 256 x 256 with 200 houses, 500 units and 1000 fields, on the largest installed map, and at 1024 for
information.

| Result at 256 | Do |
|---|---|
| up to 33 ms | nothing |
| 33 to 100 ms | coalesce: during an erase drag, rebuild at most once per frame and once at release |
| above 100 ms | add the writers of `edit-gaps.md` 2.4, starting with `eraseHouse` and `eraseUnit`, as a slice before B2 |

**Edits.** Put this table and the slice into `editor.md:84-86` and remove the item from "Not verified" (`editor.md:381`).
State coalescing as the first fallback and the `sim` writers as the second. Also state what makes the rebuild cheap: copy
the document's `OriginalMap` without `look`, since `buildWorld` takes and empties a non-const map
(`src/content/src/world_assembly.cpp:502-503`) and never reads the look; keep the renderer's terrain and send only the changed
rect, plus `setFieldGrounds` when fields changed.

## Findings

### Blockers (the interface cannot do what the note promises)

**[blocker] E1. `editor.md:138-147,165-166`, Edit: undo of an entity cannot restore the document.** An `EntityChange` holds the
entity but not its place in the list, and nothing records `groupOrders` or `alliances`.

- List order is meaning: houses are placed in list order, units and groups by `command` (`map-format.md:59-60`,
  `src/content/src/original_map.cpp:571-592`). Remove the first of three houses, undo: it returns as the last, the file bytes
  differ, and the critical test "undo then redo writes the same bytes" fails.
- `MissionGroupOrder::group` is an index into `groups` (`src/content/include/kr/content/original_map.hpp:86-88`). Remove group 0
  of an imported map: every later march order moves to the next group.
- `team` "written as alliances" (`editor.md:129`) overwrites one-sided alliances of an imported map, with no old value kept.

*Change:* replace `EntityChange` and `PlayerChange` by a snapshot of everything that is not terrain:
`struct Entities { houses, units, groups, groupOrders, fields, alliances, houseLocks, playerColors, centerScreens, locations }`,
and in `Edit` a pair `std::shared_ptr<const Entities> before, after`, null when the stroke touched none. Neighbouring steps
share a copy, so a step costs one copy of a small list. Drop `Entity` equality matching: `remove` takes the kind and list
index. `Stroke::remove` of a group also removes its orders and shifts later indices. Alliances change only when the player
edits a team. Count shared copies once in the 256 MB limit.

**[blocker] E2. `editor.md:156-197`, `Stroke` and `paint`: no access to the rules they must apply.** `setKind` has to recompute mine
sites, which needs the kind table and tile definitions (`map-format.md:228-230`); `paint` has to refuse vertices under a
footprint, tiles with a unit, unwalkable soil and unsuitable deposit ground (`editor.md:103-110`). Neither function receives
any table or a world.

*Change:* `explicit EditorDocument(content::MapDocument data, const EditRules& rules)` with
`struct EditRules { const content::SimData& sim; const content::ImportData& import; }` (borrowed, outlives the document), and
`void paint(Stroke&, const sim::World& display, const Brush&, BrushArea, sim::TilePos centre, std::int32_t elapsedMs, bool erase)`.
House footprints, units and fields are read from `display`, whose locks and occupancy already answer; terrain bytes from
the stroke. `EditorDocument::flat` takes the rules too.

### Major

**[major] E3. `editor.md:84,203,350`: the display world's hash does not equal a match's after inserts.** Trees written through
`terrainState()` never enter `m_trees`, which only the constructor derives (`src/sim/src/tree_growth.cpp:131-139`); a barracks with
recruits added after units gets other unit slots than at load, where houses come first. A match also has controllers, goals
and its seed. The test at `editor.md:350` would fail on the first painted tree.

*Change:* the test compares a freshly rebuilt `DisplayWorld` with `buildWorld` of the same document read back from the file, with
equal seed and fog mode. Add to the class comment: "between rebuilds ids, unit slots and tree ages may differ from a loaded
match; read them for drawing and checks only". C2's tree counter counts objects in the document, not `World::trees()`.

**[major] E4. `editor.md:203-204,315`: a mirrored blocking object leaves passability stale.** `TerrainState::setObject` marks only
the report rect, not the pending one (`src/sim/src/terrain_state.cpp:70-77`), so `settle()` skips it. Paint a rock: unit placement
and the passability layer still show the tile as walkable. Order matters too: `setKind` clears tile base and mine sites
(`src/sim/src/terrain.cpp:49-57`).

*Change:* add to `DisplayWorld::mirror`: "writes objects with `setTreeObject`, which marks passability when the blocking changes;
writes in the order height, kind, tile base, mine site, deposit, overlay, object". Pin with a test: a blocking object
painted and undone toggles `Walk` after `settle()`; a kind stroke undone restores tile base and mine sites in the display world.

**[major] E5. `editor.md:134-137`, `TileState`: erasing an imported field or deposit leaves its picture.** The import writes the field's
ground into the saved look (`src/content/src/mission_terrain.cpp:739-743`), and the renderer shows the saved look while the corner
kinds match (`src/render/src/terrain_appearance.cpp:510-514`). Erase an imported corn field: the ground stays ploughed corn, in the
editor and in the match, and `tileBase` keeps the corn tile's flags. The look is not in `Edit`, so it also cannot be undone.

*Change:* add no new layer; a `TileLook` with `baseTile == data::kNoSavedLook` (0xFFFF) means "no saved
look, draw from the kinds". `tileLook` and `depositTileLook` (`terrain_appearance.cpp:472-477,508-521`) treat it as `hasSaved == false`.
`TileState` gains `data::TileLook look`; removing a field or deposit, or placing a deposit, sets the marker and clears `tileBase`.
Say in `map-format.md:84` that the value is legal in the `look` layer. Do it in the first slice that can remove one: A3 or B1.

**[major] E6. `editor.md:351,364,372`, B1 "extract house placement effects": the importer's code does not fit the document.**
`placeHouse` flattens a separate array in Remake units and takes corner kinds from tile looks
(`mission_terrain.cpp:529-545,827-843,955-979`); the document has our heights (0..255) and painted tiles without a look. Extracting
means rewriting the importer, with a risk to every imported mission.

*Change:* B1 does not touch `mission_terrain.cpp`. Placing a house copies the display world's terrain into a scratch
`sim::TerrainState(terrain, world.passabilityRules())`, sets the entrance road, clears the objects of the plan, calls the existing
public `sim::flattenTile` (`src/sim/include/kr/sim/terrain_flatten.hpp:15`) per plan tile, and records the changed vertices and tiles in the
stroke. The display world already holds the other houses' locks, which the flatten respects. The ground then settles as
under a house built in a match. Remove the test at `editor.md:351`, the dependency on F7 and the sentence at `editor.md:361-362`;
size 750/400.

**[major] E7. `editor.md:173-183`: the document's terrain keeps two growing journals.** Every changing `Terrain` write appends to
`tileWrites` or `vertexWrites`, which their owner must drain (`src/sim/include/kr/sim/terrain.hpp:264-278`). The document's terrain has
no owner that does, so a long session grows without limit and copies the journals into every rebuild.

*Change:* add to `Stroke::takeChange`, `undo` and `redo`: "clears the terrain's write journals".

**[major] E8. `editor.md:109`: `checkHousePlan` as cited refuses locked types.** It ends with `world.houseUnlocked(hand, type)`
(`src/sim/src/build_query.cpp:237`) and reads fog or plans through its inputs.

*Change:* name the call exactly: the base class `sim::BuildQueryInputs` (live, everything revealed, no plans:
`build_query.cpp:144-162`), and `DisplayWorld` calls `releaseAllHouses(hand)` for every hand after each rebuild. This removes the
item "`checkHousePlan` on a world that never ticked" from `editor.md:381`: with these inputs it reads only terrain, locks and
fields.

**[major] M1. `map-format.md:193-196`: the import rule for `ground` has no answer for a shared vertex.** `stoneGroundOfCorners` gives a
ground per tile, `ground` is per vertex, and up to four stone tiles with different stand tiles share one. Today the last tile
mined decides, and it reads the kinds that earlier mining left (`src/sim/src/stone_dig.cpp:57-89`). Two implementers would store
different bytes, and a "Conversion" hash test would not catch it.

*Change:* derive both arrays from the one scratch run: "mine all stone of a scratch `TerrainState` with today's `digStone`, rows
from south to north, columns from west to east, each tile until spent; then for every vertex that touched a stone tile
`ground` = scratch kind and `target` = scratch height. A vertex that touched coal and no stone gets `Dirt`; elsewhere
`ground = kind`, `target = height`." Add a load time measurement on the installed map with the most stone, since every
load of a Remake map pays for the run.

**[major] M2. `map-format.md:190-191`: the invariant breaks in F5 and nobody needs it.** Between F5 and F6 mining still flattens in the
old way, so after the last stone at a vertex `target` differs from `height`, and spread flattening moves vertices around it
without a rule. Keeping the invariant in every setter means a look at four deposits per height write.

*Change:* replace the invariant by: "`ground` and `target` are read only at vertices that touch a stone or coal tile. Elsewhere the
values have no meaning in a match and no write maintains them. The import, the generator and the editor's stroke write
`ground = kind` and `target = height` there, so that equal maps give equal files." F5 then adds two arrays, two mutators and no
change to `setHeight`, `setKind`, roads or houses. Remove `ground` from `TerrainView` in F5 and add it in F6 with its reader.

**[major] M3. `map-format.md:215,268`, F5: the golden hashes are not planned.** Two hashed arrays change every state hash, so
`tests/content/mission_golden_hashes.hpp`, `terrain_edit_golden_hashes.hpp` and `terrain_work_golden_hashes.hpp` must be recorded again.
Recording them blindly would hide a real change made in the same slice.

*Change:* add the three files to F5 and the step: "before recording, run the golden tests once with the two arrays left out of the
hash (local change, not committed) and require the old values; then record". Raises the write estimate to 400. Network
compatibility needs nothing more: the rules fingerprint includes `kWorldSaveVersion` (`src/content/src/save_file.cpp:477`), and joining and
snapshots check it.

**[major] M4. `map-format.md:78-88,172-174`: maps saved before F5 would not load after it.** In the new order the owner can save maps
in S2, while F5 adds two required layers.

*Change:* mark `ground` and `target` as "added by F5; a version 1 file without them gets the import derivation of M1". The function exists
for Remake maps anyway, so it costs one branch and a test case.

**[major] M5. `map-format.md:103-105`: the checks for maps from other people are incomplete.** Sizes and enum bytes are covered; these
are not: `JsonValue::members` keeps duplicate keys and `find` takes the first (`src/data/include/kr/data/json.hpp:79-83`), so a file can show
one value and hide another; `inflate` ignores bytes after its stream (`src/data/include/kr/data/deflate.hpp:30`); counts and strings have no limit.

*Change:* add to "Untrusted input": layer file at most 64 MB, checked before reading; at most 64 layers; a duplicate layer name, a duplicate JSON
key or bytes after the last layer are errors; at most 27 locations, 10 000 houses, 50 000 units with group members, and one
field per tile; `owner` below the location count, or nature for animals only; every tile, camera and `walkTo` on the map; `perRow` 1 to the
member count; stock 0 to 65 535; stage, condition and fish count within the ranges of the import; title 200 and description
4000 bytes, UTF-8, control characters other than line breaks refused; in `look`: rotation below 4, layer kind valid, tile and mask
numbers inside the tables or refused. Kind `Custom` is legal only on a map with `look`, because nothing else can draw it
(`terrain_appearance.cpp:507-509`). The reader allocates the terrain only after size and layer lengths agree. The map list reads only the JSON,
never the layers. Pin with a table-driven test of one broken file per rule, and one that cuts a valid file at every 64th
byte.

**[major] G1. `gizmo.md:43,88-96`: slice G1 needs `ai` although the note brings `ai` in with G6.** `Source` in G1 already has
`std::span<const ai::Assignment>`, a complete type from the `ai` module.

*Change:* leave `controllers` and `kNeedsAi` out of `Source` and `Needs`, and mark them "added by G6". Module dependencies in G1:
`core data sim render`; `ui` comes with G2, `ai` with G6.

**[major] G2. `gizmo.md:124-125` against `editor.md:268-269`: two sources for the editor.** gizmo.md has the editor pass its document's
terrain and a `PassabilityCache` of its own; editor.md passes the display world. The document has no footprint locks, so its cache
would show houses as walkable.

*Change:* `gizmo.md:124-125`: "An editor passes its display world in the same three members." The update key at `gizmo.md:24-25` keeps
the document revision (E9).

### Minor

**[minor] E9. `editor.md:171-183,317-318`: consumers key on a document revision that has no accessor.** *Change:* add
`[[nodiscard]] std::uint64_t revision() const noexcept; // changes with every edit, undo and redo`.

**[minor] E10. `editor.md:76-77`: the reason for the module is wrong.** The generator returns `content::MapDocument` and needs only
`content`, not `mapdoc`. The module is still right: about 2000 lines of document, brush and check code stay free of GL and UI by
the build, and the tests need no window. *Change:* give this reason and drop the generator from it.

**[minor] E11. `editor.md:349`: "painting back restores them" is false for imported sites** that rest on the tile picture
(`editor.md:115` says so). *Change:* "undo restores them exactly; painting back gives the corner rule".

**[minor] E12. `editor.md:368-370`: A2 and A3 both edit `ed/terrain_page.cpp`** and both follow A1, so they look parallel and are not.
*Change:* A3 depends on A2 and F5.

**[minor] E13. No slice removes `--terrain-editor`** (`screen-contract.md:313`), though A2 completes its replacement. The commands
`SetVertexHeight`, `AdjustVertexHeight` and `SetVertexKind` go with it. *Change:* add slice A5 "remove the old terrain brush", after A2, about
500 lines read and 400 removed; it changes the command format, so it runs the full quick suite.

**[minor] E14. `docs/decisions/0054-scope-of-1-0.md:18-19` is narrower than the planned list** (units, start base, counters). The list is the
later owner decision. *Change:* the editor ADR states that its function table replaces that sentence.

**[minor] M6. `map-format.md:66-70`: dropping the groups of a disabled location** shifts the indices in `groupOrders`. *Change:* add "march
orders of dropped groups go, the rest are renumbered; AI settings of the location go too", and test with two locations.

**[minor] M7. `map-format.md:266`: F3 changes `lobby_session.cpp`, which is in `game`, not `host`.** The dedicated server scans and hashes the
same catalogue (`src/server/src/lobby_server.cpp:183,456`). *Change:* modules `content, game, server`, as in F3b above.

**[minor] M8. `map-format.md:44-49,107`: `JsonWriter` is pretty-printing and meant for small settings files**
(`json.hpp:152-153`), so `[10, 12]` takes four lines and 2000 fields about 20 000. *Change:* in F2 write `fields` as strings per row, or add a compact
array option to `JsonWriter`; choose the option.

**[minor] G3. `gizmo.md:128-135`: the steepness layer of slice A4 is missing from the table.** *Change:* add the row "Steepness (walk, house) |
`Terrain` heights with `sim::slopeBelow` | field".

**[minor] Overview.** Both ADRs add rows for `mapdoc` (`core, data, sim, content`) and `gizmo` to the module table of
`overview.md:42-59` and to the row of `game`. No proposed edge points upwards. *Change:* do it in the slice that creates the module.

## Speculative parts to cut or postpone

| Part | Where | Do |
|---|---|---|
| `requires`, the required bit of a layer | `map-format.md:36,75,90-96` | cut: a new required part raises `formatVersion` anyway (`map-format.md:172`), so an old build refuses the file already |
| Keeping unknown layers and sections (`extraLayers`, `extraSections`) | `map-format.md:122-128` | postpone to the generator, the first thing that writes any; until then an unknown part is an error |
| Reserved `peacetime`, `barrier`, `generator`, `editor.*` | `map-format.md:95-97` | move to editor-generator.md as ideas |
| Text overrides `en` and `pl` | `map-format.md:239-242` | postpone; `texts` is an object, so they can be added |
| `PlayerSettings::ai` against classic and advanced AI flags | `editor.md:127` | keep one flag; write both stored flags from it until phase 12 |
| Three falloffs | `editor.md:188` | start with `Smooth` and `Hard` |
| `MapLabel`, `MapMark` | `gizmo.md:58-59` | add in the slices that draw them, G3 and G5 |

## Critical tests to pin

1. Undo to the start and redo to the end give equal file bytes, on an imported map, after removing the first house and a group
   with a march order (E1).
2. A rebuilt display world and a match from the saved file have equal state hashes (E3).
3. Conversion of a Remake map and direct loading give equal hashes, with all locations enabled.
4. Broken map files, one per rule, and truncation (M5).
5. The scratch derivation: `ground` and `target` equal what full mining in today's order leaves, on a fixture where two stone tiles with
   different ground below share a vertex (M1).
6. Save version 95: old golden hashes hold with the new arrays left out (M3); save and load in the middle of mining.
7. Mine sites: from the original, a tile is good for a mine with ore on both top corners and roadable kinds on both bottom ones; the shared
   function against that table for all kinds, and against the importer's bits on installed maps for tiles without a minable
   picture.
8. The map hash changes with a byte in either file; the `gizmoAllowed` truth table; the state hash is unchanged after composing every layer.

## Parallel work: F1, F7 and G1

Their sources are disjoint; two build files are not. All three register tests in `tests/CMakeLists.txt`, and F1 and F7 both register in
`src/content/CMakeLists.txt` if F7 adds a source file. They can run in parallel under two rules:

- F7 adds no `.cpp`: the function goes into `mission_terrain.cpp` with its new header, and the test into the existing
  `tests/content/mission_houses_test.cpp`;
- F1 and G1 change different blocks of `tests/CMakeLists.txt` (`content`; `gizmo` and `game`), so the second merge is textual; it runs the full quick
  suite, as the contract asks for shared build files.

In the new order S0 takes G1's place in the first wave, because S0 and G1 both edit `match_screen.cpp`. In the second wave S1
and G1 both add a line to `src/CMakeLists.txt`, `src/game/CMakeLists.txt` and `overview.md`; merge S1 first.

## F5 and the owner's open questions

F5 does not depend on either answer, with M1 and M2 applied. It stores two arrays and derives them with today's mining
rule; nothing reads them until F6. Storing both was decided on 21.12 (`editor-generator.md:21-22`); open is only how a
match uses them. For coal the import stores `Dirt`, which is today's result whatever the answer. Two limits:

- if the owner keeps today's flattening for good, `target` stays unread and a later save version removes it;
- the sentence "Every write that sets kind or height keeps this" (`map-format.md:191`) must go, as it would build F6's rule into F5.

## For the owner

Not decided here: the gradual sinking of a mined mountain, and the ground under mined coal (both F6). In addition:

| Question | Recommendation |
|---|---|
| A house placed in the editor settles the ground as a house built in a match does, not exactly as an imported mission does (E6) | yes; the difference is small and the editor then agrees with the game |
| Mining coal beside a mountain foot removes a mine place there today; the original keeps it | fix it to match the original, together with F6 |

## Checked and sound

Existing code matches the notes where cited: `loadMapFile`, `buildWorld`, `populateWorld`, `parseJson`, `deflate`, `inflate`,
`BinaryWriter`, `StateHasher`; `TerrainRenderer::setTerrain`, `update`, `heightsTexture`; `makeMapRect` and `mapPoint` are private as
described; `Transition::playMap`, `MatchOrigin::Editor` and the return to the editor work; `render::TileRect` and `sim::TileRect` are two types;
`PassabilityCache::rebuild`, `jamAt`, `positionGroups`, `attacksFired`, `UiUpdate::checkChanges` and `UiTree::hovered` exist; the controller set and
`m_responding` are private, so the three accessors of G6 are needed. World save version 94 and the refusal of older saves are as
stated. A gizmo layer cannot change a match, because it holds only const references and has no command sink.

Not checked: the panel and widget layouts, `ui::BuildPanel` reuse, sprite numbers, the memory and time figures of the notes, and how a multiplayer
map plays when tried without lobby slots.
