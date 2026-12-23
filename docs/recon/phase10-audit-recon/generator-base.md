# Phase 10 audit, part 3: the editor as a base for the generator

Read on `main` at `2672b98a`, by reading only; nothing was built or run. Costs marked "estimate" are computed from type
sizes, not measured.

**Verdict: approve with fixes.** 1 major, 7 minor, 3 nit. `mapdoc` and `content` are a sound base: no window, renderer or
UI is needed, and the rules of the game (passability, slopes, house plans, mine-site corners, deposit bytes) have one
owner each. One rule really disagrees today and breaks a match on an edited Remake map (F1). What the generator lacks is
mostly whole-map operations, which belong to its own design.

Not read: `mapdoc/src/{units,players,brush_height,map_file,locks}.cpp`, `content/src/{match_assembly,mission_units}.cpp`,
most of `kr_map_json.cpp`, the second halves of `map_preview.cpp` and `terrain_page.cpp`, and the public headers
`original_map.hpp` and `map_preview.hpp` (used through their sources). Statements about those files come from searches.

## Findings

Order: severity, then value. "Now" = before the generator, "design" = goes into the generator's design.

### F1 [major, now] src/mapdoc/src/document.cpp:129-133: ore painted on an imported mountain keeps rock as its ground

An imported map stores `ground = kind` and `target = height` under iron, gold and barren rock
(`src/sim/src/ground_derive.cpp:80`, ADR-0058). `Stroke::setKind` keeps the stored ground when a mountain or coal is
painted over a mountain, so it never checks that this "ground" is itself rock.

- Scenario: open a Remake map with an iron mountain, paint Stone (amount 5) over it, play. The vertices have ground
  `Iron`. When a tile is quarried out, `uncoverGround` (`src/sim/src/dig_ground.cpp:51`) writes `Iron`. The spent tile
  is unwalkable rock at full height, so stonecutters cannot get past the outer row and nothing can be built there.
  The same happens with Stone over imported barren Stone (ground `Stone`) and Coal over iron (ground `Iron`).
- `resizeTerrain` (`src/mapdoc/src/resize.cpp:71-75`) has the opposite rule: a ground that is rock, coal or Custom
  counts as unknown and becomes Grass. The importer also falls back to Grass (`ground_derive.cpp:32`).
- Fix (~25 lines with a test): next to `keepsGroundKind` in `src/mapdoc/include/kr/mapdoc/stroke.hpp:70` add
  `constexpr sim::TerrainKind plainGround(sim::TerrainKind ground)`, which returns Grass when `keepsGroundKind(ground)`
  or `ground == Custom`, else `ground`. In `document.cpp:131-133` make the branch for `keepsGroundKind(kind)`:
  `after.ground = plainGround(keepsGroundKind(old) ? before.ground : before.kind)`. Keep it before the
  `after == before` test at line 137, so that Stone painted over bare Stone is covered. Use the same function in
  `resize.cpp:72-74`. Test in `tests/mapdoc/kind_brush_test.cpp`: a document whose terrain has kind and ground `Iron`;
  paint Stone, expect ground Grass; repeat for Stone over Stone and Coal over Iron.
- Left open: `target` stays the mountain's height, so the quarried place is a plateau of Grass, possibly with a steep
  rim. Nothing in the map says how high the ground was, so this needs no invented rule now.

### F2 [minor, now] tools/map_stats/src/measure.cpp:213-219: a second rule of "buildable tile", which already differs

`checkHousePlan` judges a tile in `houseGroundAt` (`src/sim/src/build_query.cpp:83-92`): inset of one tile
(`insideInsetOne`, line 27), no field, no lock around, removable object, slope 18, roadable. `measure.cpp` repeats the last
three with its own `kHouseSlopeLimit = 18` (line 17), although `sim::heightAllowsHouse` is public.

- Scenario: tile (0, 5) of flat grass and a corn field tile count as buildable in the statistics; the game refuses a
  house on both. Today's calibration numbers are therefore slightly too high, and a generator that copies the
  function starts with the wrong rule. If the slope limit changes in `sim`, the tool keeps 18.
- Fix (~25 lines): in `build_query.hpp` beside `heightAllowsHouse` declare
  `bool groundAllowsHouse(const TileSurroundings& ground, const PassabilityRules& rules) noexcept` (removable object,
  house slope, roadable); move `build_query.cpp:88-91` into it and call it there; call it in `measure.cpp:213-219`, add the
  inset (`x >= 1 && y >= 1 && x <= width - 2 && y <= height - 2`) and delete lines 16-17. State in `measure.hpp`
  that fields and houses are not considered. The published numbers change little; rerun the tool when they are next used.

### F3 [minor, now] mine sites from corners are assembled at three call sites

`content::mineSiteFromCorners` is the only corner rule, as `map-format.md` wants. But the reading of the four corners is
written out in `document.cpp:161-165`, `resize.cpp:100-104` and `mission_terrain.cpp:1045-1049`. The order
matters: `{NW, NE, SE, SW}` with the top pair first; a wrong order gives north-facing mines with no error. The generator is
the fourth caller, for the whole map.

- They agree today for tiles of the editor. The importer adds the picture half (`mission_terrain.cpp:1041-1044`), a known
  and documented difference.
- Fix (~20 lines): in `mine_sites.hpp` add
  `std::uint8_t mineSiteOfTile(const sim::Terrain&, std::int32_t x, std::int32_t y, const data::TerrainKindTable&,
  std::span<const data::TileDefinition>)` and use it in `document.cpp` and `resize.cpp`. Leave the importer, which reads
  picture corners. While there, move the body of `mineSiteFromCorners` out of `mission_terrain.cpp:20-42` into a new
  `src/content/src/mine_sites.cpp` and list it in `src/content/CMakeLists.txt`: it sits in a 1142-line importer file that
  the generator has no reason to open.

### F4 [minor, now or first slice] which ground belongs to which ore is private to a brush

`isGroundOf`, `isOre`, `resourceOf` (`src/mapdoc/src/brush_kind.cpp:15-27, 101-104, 129-142`) are the only statement that
stone lies on Stone, iron on Iron or IronMount, and so on, and that a deposit needs four corners of its kind (line 153). The
generator must obey the same rule to place deposits by quota, and nothing downstream catches a mistake:
`validateMap` and `checkMap` accept a deposit on grass, because passability and look come from the deposit byte.

- Scenario: the generator writes coal on a tile with one Grass corner. The map loads and plays; painting that corner in
  the editor then removes the deposit (`removeDeposits`), or it shows a hard-edged coal tile without transition.
- Fix (~20 lines): move the three functions, unchanged, to a new public header `kr/mapdoc/deposit_kinds.hpp` as inline
  functions and include it in `brush_kind.cpp`. The kind table and the masked brush stay where they are.

### F5 [minor, now] house insertion exists twice: match and display world

`content::populateWorld` (`src/content/src/original_map.cpp:768-801`) and `insertHouse`
(`src/mapdoc/src/display_world.cpp:23-69`) both check the plan, insert, set repair, call `applyHouseStart`, add stock,
input and output, and place recruits. The two plan checks (`fitsUnlocked`, `original_map.cpp:73-87`, and `fits`) differ on
purpose: the display one also refuses a field, because fields come after houses in a build.

- They agree today. Scenario: the next start property of a house added to `populateWorld` only makes the display world
  after an edit differ from the same map opened again, and the match from what the editor showed.
- Fix (~45 lines moved, net -20): declare in `original_map.hpp`, beside `applyHouseStart`,
  `struct InsertedHouse { sim::EntityId<sim::House> id; std::int32_t missingRecruits; };` and
  `InsertedHouse insertMissionHouse(sim::World&, const MissionHouse&)`; move the body of the loop into it; call it from
  both places. `insertHouse` keeps the extra field check before the call.

### F6 [minor, design] start of a player has three answers

- Camera start `centerScreens`, else `content::playerStandIn` (store, house, unit; `map_preview.cpp:430`): map preview and
  editor minimap, one function. Good.
- `map_stats` `startsOf` (`tools/map_stats/src/main.cpp`): store first, then camera, house, unit, written out again.
- Scenario: a map whose camera opens on the army 30 tiles from the storehouse: the marker is at the army, the statistics
  measure from the store. Both are defensible, as they answer different questions, but "within 40 tiles of the start" in
  `editor-generator.md` does not say which.
- Decide in the generator's design: measure from the storehouse if there is one, else the camera (the calibration numbers
  use that). `startsOf` then takes `playerStandIn` for its fallback (~20 lines less) when it moves with F9.
- A camera may lie on the last vertex column or row, which is no tile (`mission_terrain.cpp:250`,
  `kr_map_json.cpp:1073-1077`, deliberate). `Stroke::setPlayer` refuses such a tile. A generator must check
  `containsTile`, not rely on `validateMap`.

### F7 [minor, design] the tree brush and the woodcutter do not have the same rule

`treeFor` (`brush_objects.cpp:50-101`) against `World::canPlantAt` (`src/sim/src/tree_growth.cpp:82-120`): same neighbour,
road and lock rules, but only the woodcutter refuses the first column and row and a tile where only the NW-SE diagonal
is walkable, "which could trap the woodcutter or close a narrow path".

- Scenario: painting trees over a narrow diagonal gap between two rocks closes it; a woodcutter would never do so.
- For a hand it is the author's matter and `checkMap` reports a player who is cut off. For a generator that plants
  thousands of trees it matters: either use the stricter rule or check connectivity after the forest stage.
  No change now.

### F8 [minor, design] `checkMap` is not a validator for generated maps

It is lenient on purpose, because good Remake maps broke stricter rules (`validate.cpp:194-196`): houses, roads and trees
on slopes pass. It also has a blind spot: `checkReach` (`validate.cpp:176-191`) reports a player only when they reach
nobody.

- Scenario: a 2v2 map with players 1 and 2 west and 3 and 4 east of a river without a bridge gives no problem at all.
- `content::validateMap` checks only the format and overlaps. So the two validators do not contradict each other; they
  are layers. The generator needs its own acceptance: placement by `mapdoc::canPlaceHouse`, all starts in one walk area,
  quotas per player. Keep `checkMap` as the last, lenient check.

### F9 [nit, now] small copies

- `src/content/src/map_preview.cpp:367-370` `mapHeight` is `sim::remakeHeightOf` (`passability.hpp:48`), whose header the
  file already includes. Replace the call at line 413 by `static_cast<std::uint8_t>(sim::remakeHeightOf(...))` and delete
  the function and its assert (-4 lines).
- `map_preview.cpp:381` and `src/content/src/kr_map.cpp:27` write `0xFFFF` for `data::kNoSavedLook`. Use the name; in
  `kr_map.cpp` delete `kNoSavedLookTile` and use it at line 113.
- `unitOn` stands in `src/game/src/editor/build_tool.cpp:15-21` and `src/mapdoc/src/place.cpp:54-61`, identical. It is a
  placement rule in `game`. Declare it in `place.hpp`, delete the copy (-8 lines).

### F10 [nit, no action] removal of objects by a road, three times

`World::killObjectsByRoad` (`build_field.cpp:296`), `place.cpp:100`, `mission_terrain.cpp:936-967`. Same rule, same result;
the three work on three stores (match state, stroke, importer). A generator lays roads through `placeRoad`, so no
fourth copy arises. The rule is fixed by the original. Leave.

### F11 [nit, no action] fog steps of `buildWorld` repeated in `DisplayWorld::restartFog` (`display_world.cpp:295-310`)

Same today; the generator never touches it. Fold it only when one of them changes.

## 1. Duplication, rule by rule

| Rule | Implementations | Same? | Stays |
|---|---|---|---|
| Tile and rotation from corner kinds | `render::TerrainStyle::lookFromCorners` (`terrain_appearance.cpp:291`), used by match, editor and minimap; `drawnTile` in `map_preview.cpp:374` | The preview takes only the base tile of the lowest kind | render |
| Transitions between kinds | data `TerrainTransitions`, applied only in `terrain_appearance.cpp:373, 406`; `lowestOn` (`brush_kind.cpp:61`) and `derivedBase` (`passability.cpp:27`) use the order only | Yes; orders in `terrain_kinds.json` are unique, so ties never differ | render, data |
| Ground and target under a mountain | `deriveGround` (import), `Stroke::setKind`, `resizeTerrain`, `Terrain::resetGround` | **No, F1** | `Stroke::setKind` for edits, `deriveGround` for import |
| Slope limits, passability | `sim/passability.cpp`; house 18, field and mine 25 in `build_query.cpp:12-14`; copy in `measure.cpp:17` | Same number; the tile rule around it differs, **F2** | sim |
| House footprint | `data::forEachFootprintTile`; `planTiles` in `mission_terrain.cpp:77` and `placeHouse` in `map_preview.cpp:250` write the offsets out with the same constants | Yes | data |
| House legality | `checkHousePlan` (match, AI, editor), `placeProblem` in the importer (`mission_terrain.cpp:615`) | Different on purpose: a mission may place a house on a slope | sim; the importer keeps Remake's script rule |
| Flatten | `sim::flattenTile` (match, editor), `MissionTerrain::flatten` (`mission_terrain.cpp:1102`) | The import leaves out the follow-up of steep neighbours; decided in `editor.md` | sim |
| Mine sites | `mineSiteFromCorners`, plus the picture half in the importer | Yes, F3 | content |
| Ore area | `sim::oreCandidates` | One | sim |
| Deposit byte, amount | `encodeDeposit`, `decodeDeposit`; wares per dig in `deposit_veins.cpp:17` | One each | sim, mapdoc |
| Ore against ground kind | `brush_kind.cpp` only | One, but hidden, F4 | mapdoc |
| Object categories | `data::ObjectGroups`, `isPlaceableObject`; the page in `game` only shows them | One | data |
| Tree legality | `treeFor`, `World::canPlantAt` | **No, F7** | both |
| Start of a player | `playerStandIn`, `startsOf` | **No, F6** | content |
| Map validation | `validateMap` (format), `checkMap` (sense) | Layers | both |
| Coordinates | vertices W+1 x H+1, tile = its north-west vertex; `Terrain::vertexIndex` and `tileIndex` | Consistent. Private index helpers in `terrain_appearance.cpp:41`, `deposit_veins.cpp:44` agree | sim |
| Border | houses inset 1 (`build_query.cpp:27`, `mission_terrain.cpp:620`), roads and fields up to the edge | Consistent in the game; `map_stats` ignores the inset, F2 | sim |

**Preview against minimap.** A tile without a saved picture, which is every tile of a generated map, is drawn by the
preview with the lowest kind's base tile; the editor's and match's minimap use the real picture. A shore tile with one Water
and three Grass corners is fully water-coloured in the preview and mixed on the minimap, so shores look up to a tile
wider in the map list. Deposits look as their kind. Acceptable at that size; `content` cannot link `render`, and moving the look code
down only for this is not worth it.

## 2. Fitness

`mapdoc` links only `core data sim content`. It builds, edits, checks and saves a map with no window. It needs
`content::SimData`, `content::ImportData` and a logger. Determinism: the brushes draw from `core::RandomStream` keyed by
seed and tile; the hash maps in `Stroke` are never iterated.

| Need | Today | Gap |
|---|---|---|
| Output as a document that opens in the editor | `content::MapDocument`, `EditorDocument(MapDocument, rules)`, `saveNewMap` | none; `newMap` shows the pattern |
| Whole-map kinds and heights | setters of `sim::Terrain`, as `resizeTerrain` and `decodeTerrain` do | Three traps: kinds before tile base and mine sites; ground and target are not maintained by the setters; clear the write journals at the end. Write one composite function "layers to terrain" that hides them |
| Ground and target under mountains | rule inside `Stroke` | The generator knows both layers, so it writes `ground`, `target` and the sum. Do not call `deriveGround`: it is the importer's guess and leaves iron and gold on rock |
| Mine sites for the whole map | F3 | loop over tiles |
| Replace the map in the open editor as one undoable step | only `EditorDocument::resize`, with `Edit::mapBefore`/`mapAfter` | **Missing:** a `replaceMap(MapDocument)` on the same mechanism (~25 lines in `history.cpp`), with `resized` false; `m_teams` must be recomputed and restored on undo, which resize does not need |
| Regenerate over a mask | `KindBrush::mask` means "ground of one kind", not a drawn mask | generator: layers, masks and their file format |
| Transitions made legal | not needed for correctness: every corner set is drawable through masks (`layeredLook`), up to 4 kinds a tile. For beauty: `TerrainTransitions::findCombo` says which pairs have ready tiles | the graph of kinds that may touch, from `map_stats::kindAdjacency` |
| Deposits by quota | `encodeDeposit`, F4 | the placing itself; fish are units (`MissionUnit::fishCount`), not deposits |
| Amount within 40 tiles of a player | `mapdoc::depositVeins` gives whole veins, drops veins of one tile, knows no distance | **Missing.** Wares per dig (`waresPerDig`) is private in `deposit_veins.cpp:17`; expose it when the measure is written |
| Legal mine sites | `mapdoc::canPlaceHouse` or `checkHousePlan` for the mine type on a `DisplayWorld` | needs a `sim::World`; see cost |
| Ore no legal site reaches | `oreCandidates` picks this cycle's tiles, not the reach: a poor stage beside a rich one is left out | **Missing** predicate: stage 1 inside the area shrunk by 2, stage 2 by 1, others the full area; the centre is the tile the miner stands on (`house_work.cpp:855`, `door`) |
| Forests, decoration | `TreeBrush`, `ScatterBrush` through `paint`, at most 32 tiles a sample, reading houses and units from a `World` | tiling the map with square samples of one seed works, as the choice is by tile and seed. Split `treeFor` only if a mask by density needs it |
| Roads | `mapdoc::placeRoad` | the route; `mapdoc` finds none |
| Starts, players | `Stroke::addPlayer`, `setPlayer`, `placeHouse`, `placeCitizen` | none |
| Passability, connectivity | `sim::PassabilityCache::rebuild(terrain, rules)`, `walkConnectAt`; no world needed | none |
| Walking distance, buildable area within 20, 40, 60, slopes, adjacency, forest patches | `kr::map_stats::measureMap` | in `tools/`; a library with DEPS `data sim`. Move it to `src/` with the generator's module (ADR), not before; a `src` module must not link `tools` |
| Validation | F8 | acceptance rules of the generator |

**Bulk writes.** A stroke over all of 256x256 records 66,049 vertex changes of 12 B and up to 65,536 tile changes of 52 B:
about 4.2 MB a step (estimate), 60 full regenerations within the 256 MB history. `setKind` does about five hash insertions
and rewrites four tiles a vertex, so it is affordable but wasteful. The path without history exists: build the terrain
directly and construct the document. Showing it means building the display world, 460 ms at 256x256 with 200 houses
(figure of `editor.md`), or `DisplayWorld::mirror` with a whole-map rectangle when only terrain changed. A live preview per
parameter change should therefore draw terrain first and rebuild the world after.

**Hidden in `game` or a tool.** Nothing in `terrain_page`, `town_page`, `vein_labels` or `resize_view` is a rule of the
map: they hold the palette order, density steps and layout. Exceptions: `unitOn` (F9) and the map size range 32 to 256,
which stands in `src/menu/include/kr/menu/map_editor_list.hpp:49-50`, while `mapdoc` takes 1 to 1024. The generator should
get its range from its own parameters. In tools: the measures and `startsOf` (F6).

**Own maps cannot be measured.** `map_stats` lists only `<name>/<name>.map` files below a KaM installation, so the plan
"the same numbers check generated maps" does not work yet, although `loadMapFile` reads `.krmap`. Add an argument for
one `.krmap` path (~20 lines in `main.cpp`) in the generator's first slice.

## 3. Consistency

- **One path for the same data.** Match, editor, `map_stats` and imported maps load through `content::loadMapFile`; both
  worlds are built with `content::buildWorld`; the look comes from `render::tileLook`. The exceptions are the map
  preview, which reads the `.map` and `.dat` itself (to match the original's preview), and incremental house insertion (F5).
- **Dependencies.** Every `kr_add_module` in `src/` matches the table of `overview.md`; `map_stats` too.
- **Old generator.** `sim::generateTerrain` (`terrain_generator.cpp`) is the fallback of a match without a map
  (`match_assembly.cpp:231`). It makes barren rock with rock as its ground and no deposits. It is not a base for phase 11 and
  its name will mislead. The generator's design should say that it goes or is renamed; note that it carries the only use
  found of the value noise and `RngDomain::MapGen`.
- **File sizes.** `mission_terrain.cpp` (1142) and `kr_map_json.cpp` (1490) are long but have one topic each, and
  the generator touches neither once F3 moves the mine-site function out. `terrain_page.cpp` (886) holds three tools and
  their pages; generator pages would be new files. No split needed.

## Fix now

F1 (~25 lines), F2 (~25), F3 (~20 and a move), F4 (~20, moves), F5 (net -20), F9 (net -15). One implementer, two groups
without shared files: `mapdoc`, `content` and `game` (F1, F3, F4, F5, F9); `sim` and `map_stats` (F2).

## For the generator's design

1. Composite of the layers into `sim::Terrain`: one function that keeps the three write rules.
2. `EditorDocument::replaceMap` as one undoable step, teams included.
3. `map_stats` measures move to a `src` module; measuring a `.krmap`.
4. Resource amounts within a distance and the reach of a mine; from which point "start" is measured (F6).
5. Acceptance rules stricter than `checkMap`: all starts connected, forests that close no path (F7, F8).
6. Kind transition graph: a matter of looks, not of legality.
7. What happens to `sim::generateTerrain`.
