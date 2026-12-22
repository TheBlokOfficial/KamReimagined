# Slice map: B1a to B1d and B2

Read at `main` e7b25d9e. Design: [editor.md](../../design/editor.md), [editor-panel.md](../../design/editor-panel.md)
("Town"). Line numbers are of that commit. "Unverified" marks what was not read.

## Order, sizes, files

| Slice | Read/write | Own files | Shared files touched | Depends |
|---|---|---|---|---|
| B1a document | 900/450 | `mapdoc/src/place.cpp` (stub), new `include/kr/mapdoc/place.hpp`, `tests/mapdoc/place_test.cpp` | `stroke.hpp`, `document.cpp`, `history.cpp`, `render/.../terrain_appearance.cpp`, `terrain_renderer.*`, `editor_screen.cpp` (`applyChange`), `tests/CMakeLists.txt` | none |
| B1b Houses page | 1100/400 | `ed/town_page.{hpp,cpp}`, new shared cursor file | `side_column.{hpp,cpp}`, `editor_screen.cpp`, `match_launcher.cpp`, `game_session.cpp`, `build_panel.*`, `game/CMakeLists.txt` | B1a |
| B1c locks | houses 500/250; unit and trade 1200/700 | page files; see section | `sim`, `content`, save and map format for unit and trade | house page: the Town tab layout |
| B1d selection | 1200/600 | `ed/selection.{hpp,cpp}` | `stroke.hpp`, `document.cpp`, `side_column.cpp`; format and sim for more values | B1a (`remove`) |
| B2 units, groups | 1100/600 | `place.cpp`, `ed/town_page.cpp` | as B1a, B1b | B1a, B1b; layout not designed |

`ed/` = `src/game/src/editor/`. B1a comes first: B1b, B1d and B2 all need `Stroke::add` / `remove`. After it, B1d and the
render-free parts of B1b can run in parallel (only `side_column.cpp` overlaps: `TownPage` and `SelectionPage` are built
at `side_column.cpp:49-60`). B1c's `sim` work is disjoint from all of `mapdoc/place.cpp` and `ed/`.

## Forced format or sim changes

- B1a, B1b, B2: none. `.krmap` already takes a look with base tile 0xFFFF (`kr_map.cpp:27,106-110`), and stores field
  `stage` (`original_map.hpp:158`).
- B1c: house locks none. Unit and trade locks: new `sim` state (save version), new mission lists, new `.krmap` keys
  (readers refuse unknown keys, `kr_map_json.cpp:377`; map version 1 may still change without migration,
  map-format.md:164-169).
- B1d: stock, input, output, recruits, repair, unit condition and direction, group `unitsPerRow` / direction /
  condition: none. House health, orders, school queue, delivery mode, closed-for-worker, accept toggles, market,
  woodcutter mode: not stored; each needs format plus a `sim` setup setter.

---

## B1a: placing in the document

**Goal.** Place and erase a finished house, road, field, vineyard for a player, undoable, shown in the display world.

**State now.** `place.cpp` is empty. `Stroke` (`stroke.hpp:153-238`) has no `add` / `remove` although the design lists
them; `Entity` and `Change::removed/added` exist (`stroke.hpp:130-141`) and nothing fills them. `TileState`
(`stroke.hpp:20-29`) has no look. `data::kNoSavedLook` does not exist.

**Add.**

```cpp
// stroke.hpp, class Stroke
void add(Entity entity);                                // appends to that kind's list; records entities
void remove(EntityKind kind, std::size_t index);        // EntityKind { House, Unit, Group, Field }
// TileState: data::TileLook look;   (default-constructed when the map has no saved look)
// data/tile_look.hpp
inline constexpr std::uint16_t kNoSavedLook = 0xFFFF;   // TileLook::baseTile: draw from the kinds
// place.hpp, namespace kr::mapdoc (display = the current DisplayWorld::world())
bool canPlaceHouse(const Stroke&, const sim::World&, std::uint8_t player, std::uint8_t type, sim::TilePos entrance);
bool placeHouse  (Stroke&, const sim::World&, std::uint8_t player, std::uint8_t type, sim::TilePos entrance);
bool placeRoad   (Stroke&, const sim::World&, std::uint8_t player, sim::TilePos);
bool placeField  (Stroke&, const sim::World&, std::uint8_t player, sim::TilePos, sim::FieldKind, std::uint8_t stage);
bool eraseAt     (Stroke&, const sim::World&, sim::TilePos);   // house covering it, else field, else road
```

**Steps.**

1. `add` / `remove`: call `recordEntities()` (`document.cpp:260`), edit the list, push the old value to
   `m_change.removed` and the new to `.added`. `takeEdit` (`:210`) and `apply` (`:189`) already snapshot the lists, but
   `apply` only writes lists: undo and redo must also fill `removed` / `added` (diff `before` against `after`) or set
   `rebuild`; today `Edit::rebuild` is the only signal (`:196`). Diffing keeps undo under the 33 ms limit.
   Removing a group drops its `groupOrders` and renumbers later ones. `fields` must stay row-major, one per tile
   (`original_map.hpp:180`): `add` inserts sorted.
2. Look: add to `tile()`, `write()` (`document.cpp:117-143`, mask `Lock` or `Deposit` so it is mirrored) and the
   `takeEdit` erase rule (`:225`). Empty `look.looks` (new map): skip. Count the bytes in `history.cpp:17`.
3. House check: `anchor = data::anchorOfEntrance(type, ...)` (`house_footprint.hpp:80`);
   `sim::checkHousePlan(world, sim::BuildQueryInputs{}, player, type, x, y).valid` (`build_query.hpp:90`; all types are
   released in the display world, `display_world.cpp:108`). It ignores units: refuse also when a `MissionUnit::tile` or
   group member tile is on the footprint. Whether it refuses a field tile is unverified; a field under the plan is
   removed by the stroke (the design says such a change may rebuild; erasing before inserting, as `mirror` does at
   `:137-148`, should make that unneeded).
4. House effects, in the document: `sim::TerrainState scratch(world.terrain(), world.passabilityRules())`
   (`terrain_state.hpp:24`, `world.hpp:535`); no `rebuild()` needed for `setHeight`. For each plan tile
   (`data::forEachFootprintTile`, `house_footprint.hpp:29`) call `sim::flattenTile(scratch, tile)`
   (`terrain_flatten.cpp:118`; it respects `TileLock::House` of the other houses, which the display copy holds). Copy
   back changed heights with `setHeight` over `scratch.pending().rect` (the flatten spreads beyond the plan). Then
   object = none on plan tiles and overlay = `Road` on `data::entranceTile`. No lock in the document.
   Append `MissionHouse{type, owner, x, y}` (empty stock).
5. Road: `sim::canPlanField(..., sim::PlanKind::Road)` (`build_query.cpp:244-265`); overlay `Road`; remove a field
   there; then `flattenTile` on a scratch as above; kill objects as a built road does (`build_field.cpp:295-319`:
   `KillByRoad::NwCorner` on a completed 2x2 road square, `West` beside a horizontal neighbour; wine or corn object on
   the tile, `:241`). Use `SimData::treeRules` (`killByRoad`, `isWineOrCorn`; `world_assembly.hpp:58`).
6. Field: `canPlanField` with `Corn` / `Wine`; overlay none; object from `SimData::fieldStages` corn or wine
   `[stage]` unless `keepObject` (`mission_terrain.cpp:757-778`; with `keepObject` drop an object that is itself a stage
   object); append `MissionField{tile, kind, stage}`; mark the look erased. `insertMissionField` refuses a wine tile
   without a wine crop object (`world.hpp:329-334`), so write the object in the document first.
7. Erase: house: `remove(House, i)` found by footprint; terrain effects stay. Field: `remove`, object = none, overlay
   unchanged, `look.baseTile = kNoSavedLook`, `tileBase = kTileBaseNone`. Road: overlay none. A house's erase keeps its
   entrance road.
8. Render: `tileLook` (`terrain_appearance.cpp:498-524`) must ignore a saved look with `kNoSavedLook` at `:508`,
   `:513`, `:521`, and `depositTileLook` at `:473-477`. **The renderer holds its own copy of the saved look, given only
   at `setTerrain` (`terrain_renderer.hpp:103-118`)**: add e.g. `void setSavedLook(x, y, const data::TileLook&)` and
   call it from `EditorScreen::applyChange` before `update` (`editor_screen.cpp:528-548`), or carry the changed looks in
   `Change`. Whether the minimap reads saved looks (`minimap.cpp:229-253`) must be checked.
9. `applyChange`: delete the early return for a change without terrain (`editor_screen.cpp:540`) only after `mirror`;
   `mirror` is already called first (`:529`), so what is left is `settle()` when entities changed (passability of an
   erased field, `world.hpp:293-295`).

`mirror` needs no change: it erases a house by type, owner, position, a field by tile and kind, and inserts
(`display_world.cpp:129-208`). `mirrorTerrain` does not copy locks and skips objects under fields (`:234-242`).

**Tests** (`tests/mapdoc/place_test.cpp`, register at `tests/CMakeLists.txt:353`): undo to start and redo give equal
file bytes after house, road, field, erase, on an imported map (looks included); a fresh `DisplayWorld` of the edited
document has the state hash of the mirrored one; refused placements write nothing.

**Done when** mapdoc tests are green and a `--editor-show` run draws a placed house and an erased imported field.

## B1b: the Houses page

**Goal.** The match's build page with every house available; click places, drag paints road and field, right button
erases, Q W E R pick road, field, vineyard, erase.

**Reuse.**

- `ui::BuildPanel` and `BuildPanelModel` (`ui/build_panel.hpp:20-79`), `apply` `build_panel.cpp:83-131`, `actionOf`
  `:133`. It gives title, cost line, mode row, grid and hints with keys.
- Model fill as `game_input.cpp:656-674`, with `available = true`. House list: `buildMenuHouses`
  (`match_launcher.cpp:46-60`, anonymous namespace; move to a shared function taking `content::SimData`).
  `TownPage` therefore needs `context.assets.sim` (constructor at `side_column.cpp:51`).
- Cursor marks: `cursorOverlay(world, inputs, hand, mode, houseType, tile, eraseDrag)` (`build_cursor.cpp:64-87`),
  inputs `sim::BuildQueryInputs{}`. Its Erase branch is own-player only: give the editor its own erase mark (quad when
  `eraseAt` would remove something).
- Drawing: cyan quads `terrain.drawTileOutlines(camera, size, tiles, {0,1,1,1})` (`game_session.cpp:393-399`); the
  other marks are GUI sprites 479 to 482 made by `GameSession::addCursorMarks` (`game_session.cpp:477-494,617-645`).
  Move that to a free function `(const sim::TerrainView&, const render::WorldSpriteLayer&, marks, out)`.

**Obstacles.**

- `BuildPanel(UiTree&)` makes a root-level page, not a child of `EditorPage::root()`; `SideColumn::show` hides only
  roots (`side_column.cpp:98-104`). Add an optional parent to the constructor (check `ui::addSidePage`), or hide it
  from a new page hook. Its title must land at y0 - 2, where y0 = tabs top 267 + 104; the sub-tabs at T+40 end at
  T+66 (`editor_page.hpp:47-59`).
- Sprites reach the frame only through `SideColumn::addMapSprites`, which serves the Players page alone and gets no
  hover tile (`side_column.hpp:61-66`, `editor_screen.cpp:612-632`). Extend it (or `MapTool`) with the hover tile.
  Quads and `eraseAt` marks fit `MapTool::drawCursor` (`map_tool.hpp:68`).
- The stroke already runs: `press`, `drag`, `release` (`editor_screen.cpp:501-521`); right button reaches `press` when
  `usesRightButton()`. Interpolate drags with `forEachOnLine`, now private in `terrain_page.cpp:89-97` (move to a
  shared header). The display world used for checks updates each frame by `applyChange`, so a later tile of a drag
  sees the earlier ones.

**Steps.** `TownPage`: hold `BuildPanel`, mode, house; `handle`: clicks and keys Q W E R (match mapping
`game_input.cpp:908-917`); `tool()` returns the tool when not on Units and a mode is set; `escape()` clears the mode;
`refresh` applies the model (and must apply `nullptr` / hide on the Units sub-tab). Tool: left press places (house once
per press; road, field per new tile), right press and drag `eraseAt`. Field stage: 0 (growth stage has no control in the
design). Preset for `--editor-show` is at `town_page.hpp:17`.

**Tests.** None beyond B1a; layout check `tests/game/editor_layout_kam_remake_test.cpp` covers the new controls.
**Done when** the page matches "Town" in editor-panel.md and placing, erasing and undo work in the running editor.

## B1c: locks per player

| Lock | In document | `.krmap` | Remake import | Enforced by `sim` / match UI |
|---|---|---|---|---|
| House (default, granted, blocked) | `houseLocks`, `unlockRules` (`stroke.hpp:106-107`) | yes (`kr_map_json.cpp:250-272, 736-758`) | `BLOCK_HOUSE`, `RELEASE_HOUSE`, `RELEASE_ALL_HOUSES` (`mission_terrain.cpp:257,673-693`); campaign unlock files (`original_map.cpp:100-125`) | yes: `World::setHouseLock` / `houseUnlocked` (`world.hpp:162-182`), saved and hashed; build page greys (`game_input.cpp:669`) |
| Unit training (school, barracks, town hall) | no | no | `BLOCK_UNIT` ignored | no |
| Trade per ware (market) | no | no | `BLOCK_TRADE` ignored | no |

**House page.** `MissionHouseLock{hand, type, mode, all}` (`original_map.hpp:134-143`); later entries win;
`all` is granted only. Needs `Stroke::setHouseLock(player, type, sim::HouseLock)` that rewrites that player's entries:
expand an `all` entry, drop `Default`. No sim or format change. Note `DisplayWorld` releases every house
(`display_world.cpp:107-109`), so the page reads states from the document, never from the world, and placing stays
unrestricted. `Change::players` or the revision refreshes the page; a lock change needs no `mirror`. Unlock rules stay
untouched (and can lift a block during a campaign map).

**Unit and ware pages** need: per-hand `sim` sets (unit blocked for school/barracks; militia in the town hall is a
separate flag; ware trade blocked), in save and hash with a `kSaveVersions` row; refusal in the train, equip, hire and
market commands and greyed buttons in the house panel; AI must respect them; `MissionUnitLock` / `MissionTradeLock`
lists through `OriginalMap`, `MapDocument` entities, `populateWorld` (`original_map.cpp:677-687`), `display_world.cpp:87-104`,
`players.cpp:23-44,223-226` (remove and renumber), `match_assembly.cpp:112-114` (disabled hands), `.krmap`, importer.
Remake behaviour: `!BLOCK_UNIT id flag` (flag 1: militia in town hall only, `KM_MissionScript_Standard.pas:567-579`),
`!BLOCK_TRADE ware` (`:561-565`); refusals at `KM_HouseBarracks.pas:336`, `KM_HouseTownHall.pas:117`,
`KM_HouseMarket.pas:320`; editor pages `KM_GUIMapEdPlayerBlock{Unit,Trade}.pas`. ADR-0020 (`:23`) deferred unit locks.
Note editor.md "Planned" puts locks after 1.0: the design needs the owner's change.

## B1d: a selected house or unit

**The match.** `game_input.cpp:620-653`: `groupPanelModel(world, selection, hand, color)` (`group_panel.hpp:68`),
`unitPanelModel(world, unit, color)` (`:73`), `housePanelModel(world, queue, house, hand, texts, color, wares)`
(`house_panel.hpp:51`); shown by `PanelUi::showGroup/showHouse` (`panel_ui.cpp:889-913`) on `ui::ArmyPanel(tree, texts)`
and `ui::HousePanel(tree)` (`panel_ui.cpp:70-71`), `apply(tree, texts, model, flagFrame)`, `place(tree, x, y)`,
`actionOf`, `radioActionOf` (`ui/house_panel.hpp:204-227`). Unit picking: `pickUnit` over the frame's draw list
(`game_session.cpp:337-341`).

**In the editor.** The models read any `sim::World`: pass the display world, an empty queue, the owner as `hand`.
`SelectionPage` (`ed/selection.*`) is a stub: `isOpen()` false, `select(session, tile)` empty; it is already wired
(`side_column.hpp:46`). Do not use `PanelUi`: hold the two `ui` panels directly.

**Obstacles.**

- The `ui` panels create root-level pages (same problem as `BuildPanel`); the flag needs a clock (`PanelUi` counts it,
  `panel_ui.cpp:894-899`).
- Click to entity: house by `world.houseAt(tile)`; unit by `world.unitAt(tile)`, simpler than `pickUnit` (which needs
  the frame's draw list, not exposed by the editor). Entity to document index: match type, owner and position, or tile
  (as `DisplayWorld::erase`, `display_world.cpp:156-171`); a group by member tile. The selection must be held as a
  document index and re-resolved after each change: a rebuild replaces all ids (`display_world.hpp:23-27`).
- The panels' actions are `sim` commands (`HouseAction`, `ui/house_panel.hpp:174-195`); the editor maps them itself.
  Stock changes have no control in a match (store cells only toggle accept), so plus/minus per ware is a new control:
  owner's decision.
- Buttons for values the document does not store must be hidden or disabled: orders, school, delivery, closed worker,
  market, woodcutter mode, barracks chooser. A model filter in `ed/selection.cpp` clearing those optionals does it.
- Health: `MissionHouse` and `MissionUnit` have none (`original_map.hpp:45-75`), and no setup setter for it is in
  `world.hpp:405-439`. See "Forced changes".

**Add.** `void Stroke::replace(EntityKind, std::size_t index, Entity)` (records, fills `removed` and `added`); delete =
`remove`. Limits as import and validation: stock only in stores and barracks arms, input and output only in the type's
slots (`world.hpp:415-426`), recruits in barracks, condition 0..`maxCondition`, `unitsPerRow` 1..members
(`kr_map_json.cpp:1122-1191`). The display updates through `mirror`: a house or unit erase and insert; any group change
rebuilds (460 ms at 256x256 with 200 houses, editor.md), so group edits are one step per click.

**Tests.** `replace` undo/redo bytes; mirrored against rebuilt hash after a stock and condition edit.

## B2: units, groups, animals

**Stored** (`original_map.hpp:63-102`; `.krmap` `units` list, `kr_map_json.cpp:166-223`):

- `MissionUnit{command, type, owner (kNatureOwner for animals), tile, direction, condition, fishCount}`; a shoal and
  only a shoal has `fishCount` 1..255.
- `MissionGroup{command, owner, direction, unitsPerRow, members[{type, tile, condition}]}`: warriors only, all of one
  type and condition, `members[0]` carries the flag, 1..65535.
- `MissionGroupOrder{group index, tile, optional direction}`: at most one per group, listed by group.
- Recruits inside a barracks are `MissionHouse::recruits`.

**Placing needs.**

- `command` is the creation order shared by units and groups, and the merge key of the writer and of `populateWorld`
  (`original_map.cpp:729-734`): a new one takes 1 + the largest in both lists, and each list stays ascending.
- One unit per tile (`kr_map_json.cpp:1111-1120`), walkable, on the map; `insertUnit` checks only that the tile is free
  (`world.hpp:695`), so `mapdoc` checks walkability itself on the display world.
- Condition default: what the importer gives (unverified; see `mission_units.cpp`).
- Group formation: member tiles must be computed by the editor (`insertGroup` takes explicit tiles,
  `world.hpp:697-701`, all or nothing). Which function the importer uses for rows and columns is unverified
  (`mission_units.cpp`); reuse it.
- Animals: `UnitKind::Animal`, nature owner; fish is an animal with a count. `DisplayWorld` mirrors a unit in place
  (`display_world.cpp:166-170,198-205`); a group rebuilds (`:132-136`). `mirror` restarts fog after units (`:149`).
- `removePlayer` already drops and renumbers units and groups (`players.cpp`).
- The Units sub-page is not designed (editor-panel.md "Town"): design and owner's approval come first.
