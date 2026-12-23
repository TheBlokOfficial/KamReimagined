# Recon: what a layer system in the map editor meets in our code

Code at `bcb962f2`. Facts and constraints only. "Inference" marks what follows from the code but was not run.
Paths: `mapdoc/` = `src/mapdoc/src/`, `mapdoc/h/` = `src/mapdoc/include/kr/mapdoc/`, `editor/` = `src/game/src/editor/`.

**Name collision.** "Layers" already means the overlays box (`game::Layers`, button text `kTextEditorLayers`, key L,
`settings.editor.layers`; `editor/layers.cpp:13-72`, `src/data/include/kr/data/settings.hpp:109-110`) and the named
byte grids of `.krlayers` (`src/content/src/kr_map.cpp:28-67`).

## 1. What the editor document holds

`EditorDocument` (`mapdoc/h/editor_document.hpp:73-84`) owns one `content::MapDocument m_data` = `OriginalMap map` +
`MapMeta meta` (`src/content/include/kr/content/map_document.hpp:9-18`), plus `TeamNumbers m_teams` (not in the
document; the file stores only alliances), the history and the open `Stroke`. There is no other store of content.

**Per vertex**, `(w+1)*(h+1)`, in `map.terrain` (`sim::Terrain`, `src/sim/include/kr/sim/terrain.hpp:211-222`):
`height` u8 0..255, `kind`, `ground` (kind under a mountain or coal), `target` (height under a mountain).
Mirrored by `mapdoc::VertexState` (`stroke.hpp:44-51`).

**Per tile**, `w*h` (`terrain.hpp:223-285`), mirrored by `TileState` (`stroke.hpp:21-34`):

| Byte | Meaning | Note |
|---|---|---|
| `object` | tree, map object, field crop | 255 = none; no separate "unset" value |
| `overlay` | road, dug earth | roads are only this, no road list |
| `roadOwner` | colour of the road | 255 = none |
| `lock` | house/plan lock | always 0 in a document; the file refuses others (`kr_map.cpp:618`) |
| `tileBase` | base picture override | cleared by a kind write |
| `mineSite` | iron/gold mine possible | derived from corner kinds (`content/src/mine_sites.cpp:31-37`) |
| `deposit` | resource, stage, exhausted | |
| `style` | chosen turn/plain picture | `map.look.styles`, empty or `w*h` |
| `look` | saved picture of an imported map | `map.look.looks`, empty or `w*h` |

`map.look.kindSnapshot` (vertex grid, imported maps only) goes with `looks` (`data/saved_terrain_look.hpp:38-45`).
The single tiles the generator is to write have no store of their own: `tileBase` or `look` are what exists.

**Entity lists** (`content/original_map.hpp:196-227`; snapshot struct `Entities`, `stroke.hpp:124-144`): `houses`,
`units`, `groups`, `groupOrders` (name a group **by index**), `fields` (row-major, one per tile), `alliances`,
`houseLocks`, `unlockRules`, `unitLocks`, `tradeLocks`, `goals`, `clearUps` (reveals), `playerColors`,
`centerScreens` (starts), `aiSetups`; from `meta`: `locations` (= players), `defaultHuman`, `fog`. Lists keep
placement order. Texts and flags of `MapMeta` are outside `Entities` (`history.cpp`/`document.cpp:314-364`).
`map.events`, `fightMode`, `defaultGoals` are carried but not edited; events are dropped on save (`map_file.cpp:32`).

A house is one list entry plus side effects on terrain (cleared objects, entrance road, flattened heights,
`place.cpp:170-192`). A field is a list entry plus the tile's object, overlay and look (`place.cpp:125-139, 216-247`).

## 2. Editing operations

All terrain writes end in `Stroke::setTile`, `setHeight`, `setKind` (`document.cpp:99-170`), then `write` and
`writeVertex` (`:172-242`), the only two functions that touch `sim::Terrain` of the document during editing (resize
apart). `Stroke::tile()`/`vertex()` (`:54-75`) and direct `stroke.data().map.terrain` reads are how current values
are read. `tile`, `setTile`, `setHeight`, `setKind` take no layer argument (`stroke.hpp:204-223`).

```cpp
void paint(Stroke&, const sim::World& display, const Brush&, BrushArea, sim::TilePos centre,
           std::int32_t elapsedMs, bool erase);   // mapdoc/h/brush.hpp:218
```

`Brush = variant<KindBrush, HeightBrush, TreeBrush, ObjectBrush, ScatterBrush>` (`brush.hpp:180`).

| Operation | Writes | Reads of the current value |
|---|---|---|
| Kind (`brush_kind.cpp:186-212`) | kind, ground, target; mineSite; style; deposit + `forgetLook`; scatter objects | old kind/ground/height (`setKind`); `mask` uses `kindBefore` (`:34, 71, 153`); deposit needs all 4 corners and no house, amount only raised outside the middle (`:113-143`); style needs the lowest corner kind (`:47-65`) |
| Kind, erase | nothing (`brush_objects.cpp:252`) | |
| Height Raise/Lower (`brush_height.cpp:97-120`) | `setHeight` | current height + delta, clamped 0..255, fraction dropped at the ends |
| Flatten | `setHeight` | centre height at the first sample (`:219-222`), then current (`:147-170`) |
| Roughen (erase of Flatten) | `setHeight` | vertex and its NE neighbour, in place (`:122-144`) |
| Smooth | `setHeight` | mean of 6 neighbours (`:80-94`) |
| Constant | `setHeight(level)` | none (`:227-230`) |
| Tree | object | tile object, overlay, deposit, neighbours' objects, roads, display houses/units/locks, kinds, passability (`brush_objects.cpp:50-101`); erase removes trees and stumps only |
| Object | object | display house; erase writes `kNoObject` over anything not a field's (`:207-215`) |
| Scatter | object; `replace` clears first | object, deposit, overlay, house, kind, ground suitability (`:119-183`) |
| `placeHouse` (`place.cpp:170`) | objects, road, roadOwner, flattened heights, house entry | `canPlaceHouse` on display world + document |
| `placeRoad` (`:194`) | overlay, roadOwner, object, flatten, kills neighbour objects, erases a field | current roads of 3x3 (`:90-114`) |
| `placeField` (`:216`) | tile (`sown`), field entry | tile bytes, existing field |
| `eraseAt` (`:260`) | removes house / field / road | `eraseTargetAt`: house, then field, then road |
| Units/groups (`units.cpp:134-367`) | lists only | display world, lists |
| Move/edit selection (`editor/selection.cpp:183-230, 422, 470-473`) | `stroke.replace` | list entry by resolved tile |
| `removePlayer` (`players.cpp:14-27, :188`) | entities **and road owners of every road tile** | |
| `setPlayer`, locks, reveals, fog | entities only | |

Where tools read outside the brushes: mask pick from display terrain (`editor/terrain_page.cpp:236-242`), constant
level pick from display height (`:297-300`), object pick from document terrain (`:412`), height cursor dots from
document terrain (`:323`).

Constraints that follow:
- **`setKind` is history-dependent** (`document.cpp:128-139`): ground under a painted mountain/coal is taken from
  what the vertex had before (`plainGround` turns rock/coal/Custom into Grass); target is kept when mountain over
  mountain, else set to the current height. A layer storing only "kind or nothing" does not contain ground.
- **`setHeight` writes target too** unless the kind is a mountain, where only the surface moves (`:113-116`). So a
  height difference has two composite outputs, chosen by the composite kind.
- Composite values feed relative brushes: inference: writing a difference to a layer needs the value of the
  composite *below* that layer, which no function gives today; with layers above the selected one, reading the
  composite includes them.
- Erase and "replace" write "none" (`kNoObject`, `kDepositNone`, overlay None); removals by `removeDeposits`,
  `killByRoad`, `eraseField` are also writes of "none".
- Placement rules run on the display world, which mirrors the composite; nothing can check against one layer.
- Entity identity is list index (history, march orders) or tile (`selection.cpp`, `DisplayWorld::erase`).

## 3. Undo, redo and whole-map replacement

- `Edit` (`stroke.hpp:148-160`): `vertices` (`index, before, after`), `tiles` (same), shared `before`/`after`
  `Entities` snapshots (the whole struct, only when entities changed), `rebuild`, `state`, `mapBefore`/`mapAfter`,
  `moved`. No notion of where (which layer) a value was written.
- One stroke = press to release = one step. First write of a vertex/tile records `before`
  (`document.cpp:85-97`); `after` is read from the terrain at the end, and unchanged entries dropped, except tiles
  whose cleared base/mine site a replayed kind write would lose (`takeEdit`, `:284-312`). No merging across strokes.
- `endStroke` pushes nothing when `vertices`, `tiles` and `before` are all empty (`history.cpp:48`): a change of
  layer metadata alone (add, rename, hide, reorder) would not be a step or mark the map unsaved as things stand.
- Limits: 500 steps, about 256 MB, oldest dropped (`editor_document.hpp:17-18`, `history.cpp:80`).
- `replay` applies vertices before tiles (`document.cpp:272-281`). `cancelStroke` and `previewPaint` use the same
  path (`document.cpp:551-559`, `brush_objects.cpp:335-344`); the preview paints and cancels a real stroke on hover.
- `resize` (`history.cpp:57-70`): copies the whole document into `mapBefore`, `resizedMap` into `mapAfter`, then
  `replay` assigns `m_data`, resets the cached `m_entities`, returns
  `{.rebuild, .players, .resized, .moved}`. Refused while a stroke is open. `m_teams` is not touched.
- `resizedMap` (`resize.cpp:285-333`) rebuilds terrain, looks, styles and moves or drops every entity: each
  layer's content would need the same. New margin vertices copy the edge vertex with mountain/coal replaced by the
  ground (`:69-86`).
- A `replaceMap` on this mechanism needs: both documents in the `Edit`; `m_teams` recomputed (`teamsOfAlliances`,
  `document.cpp:518`) and restored on undo; `m_entities` reset; `push` + `++m_revision`.
- **Trap:** a `Change` with `rebuild` but neither `resized` nor a terrain rect rebuilds the display world and then
  returns before the renderer update (`editor_screen.cpp:622-640`). Only `resized` re-uploads everything
  (`followResize`, `:671-689`, which also closes the selection and shifts the camera).
- `removePlayer` today edits one set of lists and road tiles; hidden layers would hold entities and road owners too.

## 4. From content to the visible and playable map

The document's `sim::Terrain` is today both the source and the flat result. Chain: stroke writes it ->
`Stroke::takeChange()` (clears terrain journals, `document.cpp:511-515`) -> `EditorScreen::applyChange` ->
`DisplayWorld::mirror` -> `settle()` -> `TerrainRenderer::update`.

**The three traps** (the 2672b98a facts hold):
1. `setVertexKind` with a new kind clears `tileBase` and `mineSite` of the 4 tiles around (`sim/src/terrain.cpp:45-61`),
   so all vertices are written before any tile (`kr_map.cpp:243`, `resize.cpp:66`, `display_world.cpp:234`).
2. `Terrain::setVertexKind/Height` do not maintain `ground`/`target` (`terrain.cpp:32-69`). `Stroke::setKind/setHeight`
   do.
3. Tile and vertex write journals must be cleared (`clearTileWrites`, `clearVertexWrites`, `terrain.hpp:304, 314`).
   `setGround/Target/TileBase/MineSite/RoadOwner` are in no journal.

Full-terrain writers to model on: `decodeTerrain` (`kr_map.cpp:241-281`) and `resizeTerrain` (`resize.cpp:62-143`).
`sim::deriveGround` (`sim/src/ground_derive.cpp:75`) is the import guess, not used by editing.

**Transitions** are not stored: the renderer derives them from the composite vertex kinds (`docs/design/editor.md:104`).
Only `style`, `look`/`kindSnapshot` and `tileBase` are per-tile picture data.

**Changed rectangle.** `sim::TerrainDirty { VertexRect rect; TerrainDirtyMask mask; }`, half-open in vertex
coordinates, `include(x, y, bits)` / `include(other)`; one bounding box, not a list
(`sim/terrain_dirty.hpp:8-75`). Bits: Height, Kind, Object, Overlay, Field, Deposit, Lock. A tile marks its top-left
vertex. It travels in `mapdoc::Change { terrain; removed; added; rebuild; players; resized; moved }`
(`stroke.hpp:171-181`). `Stroke::write/writeVertex` set bits only for bytes that differ.
- A style or look change must be marked `Deposit`, or the renderer does not take it (`document.cpp:199-212`,
  `editor_screen.cpp:649-662`).
- `mirrorTerrain` copies vertices in the rect, then tiles widened by one; not locks, not the object under a field;
  `settleNow` if a base changed (`display_world.cpp:227-267`).
- Entity deltas: erase, terrain, insert; falls back to full `build` when the world left something out
  (`display_world.cpp:99-121`).
- Renderer: heights uploaded for the rect; looks recomputed for tiles `[x0-1,x1) x [y0-1,y1)`
  (`render/src/terrain_renderer.cpp:498-520`).
- `settle()` = `commitTerrainEdits`: passability around the rect, **relabels connectivity map-wide**; per frame up to
  256x256, else at stroke end (`editor_screen.cpp:41, 643, 706`).

**Whole map:** `DisplayWorld::build` (copy + `buildWorld`, look left out, `display_world.cpp:54-97`), renderer
`uploadWorld`, minimap (on a new revision, at most 10 Hz), `mapdoc::checkMap` after every history step
(`docs/design/editor.md:573-586`).

**Reusable for partial recomposition of a rectangle** (inference): `Stroke::write/writeVertex` (diff, mask, dirty
rect, look/style handling; vertex then tile order is the caller's), `content::mineSiteOfTile`, `plainGround` /
`keepsGroundKind` / `isMountainKind` (`stroke.hpp:55-80`), `forgetLook`, `mirrorTerrain` and `renderer.update`
unchanged. No function composes terrain from parts. `setKind` itself is not reusable as composer: it derives ground
from the previous state.

## 5. Saving and loading

- Two files: `N.krmap` (JSON) and `N.krlayers` (binary: header, size, `u16` count, per layer name, raw size, zlib).
  `formatVersion` = 1 in both (`content/kr_map.hpp:23`). Limits: JSON 16 MB, layer file 64 MB, 64 layers
  (`:25-27`); 13 layer names exist, fixed table (`kr_map.cpp:53-67`), 4 optional.
- **Write:** `saveUnder` -> `writeKrMap(folder, name, document, rules)` (`map_file.cpp:30-167`,
  `kr_map.cpp:637`): `validateMap`, re-encodes everything from the `MapDocument`, `layersHash`, atomic two-file
  swap with a `.new` side file.
- **Read:** `loadMapFile` -> `loadOwnMap` -> `readKrMap` (`content/src/original_map.cpp:33-52`), which returns only
  `map` and `meta`: a stack would be lost on this path (`editor_screen.cpp:125-158`). The game, preview and editor
  all read through `readKrMap`.
- **Unknown optional parts are not skipped:** unknown root key (`kr_map.cpp:359-364`), unknown key inside any
  section (`kr_map_json.cpp:407-420`), unknown layer (`:440-442`) are errors; the map list also drops a map with an
  unknown root key (`readKrMapSummary`, `:550-572`). Nothing keeps unknown content across a save. Builds up to now
  would refuse a map that carries a stack. `docs/design/map-format.md:126-128, 188-191` expects the first writer of
  an optional part to add skip-and-keep; a new optional part does not raise `formatVersion`.
- `mapContentHash` (the network map check) hashes the whole `.krmap` and layer file
  (`content/src/map_catalog.cpp:144-168`): a stack stored in either changes the hash of an unchanged playable map.
- Raw layers must have the exact per-cell size of their spec (`:447`), so a presence mask or a variable number of
  manual layers does not fit the fixed table as is. Layer names up to 64 entries total include the 13.
- `writeTryCopy` writes through the same `write` (`map_file.cpp:183-194`); `New map` builds a document in
  `new_map.cpp:18-33` (random low relief, written by a stroke, then a fresh document so it is not an undo step):
  that relief is currently the base a manual height would be a difference from.
- Rename and delete gather the files of the map by name (`content/src/map_files.cpp:154-232`); whether a third file
  `N.<ext>` is picked up was not checked (`filesNamed` not read).

## 6. UI

- **Host:** `SideColumn` owns `Layers m_layers` (`editor/side_column.cpp:58`), calls `place/show/handle/refresh/
  drawGround/drawTop`; `overBox()` keeps the pointer off the map over that one box (`:235-245`).
- **Overlays box:** `editor/layers.{hpp,cpp}`: foot button (GUI sprite 382, slot 2 of 4 foot buttons), 170 px wide
  root panel, top right, margin 8, height from content; open state and enabled ids in settings.
- **Widget:** `gizmo::TogglePanel` (`gizmo/include/kr/gizmo/toggle_panel.hpp:17-72`): title row with close,
  checkbox per `gizmo::Registry` layer, group headings, legends. Bound to `Registry`; no selection, no reorder, no
  rename, no scrolling. A second box would reuse the placement pattern, not the class.
- **`ui::ColumnList`** (`ui/column_list.hpp:18-128`, `UiTree::addColumnList`): keyed selection, scroll bar and
  wheel, icon columns, per-cell "action" buttons, double-click activate; owner orders rows. No drag reorder, no
  in-cell editing. Used in the editor by `check_view.cpp:48`.
- **Text entry:** `UiTree::addEdit`; `editor/name_entry.cpp:29` and `resize_view.cpp:51` use it. **Checkbox,
  Frame, TrackBar, PopUpMenu** exist. No drag-and-drop of rows was found in `ui` or `editor`.
- L and G are handled on a plain key press with no text-focus check in `Layers::handle` (`editor/layers.cpp:66-74`);
  `side_column.cpp:180` routes text keys only to the Menu page. Whether keys are filtered upstream while a field has
  focus was not checked.
- The map's content is new UI either way: Remake assets rule (CLAUDE.md "Never") applies to any new icons.

## 7. Tests and measured costs

Tests (`tests/mapdoc/`): `history_test` (undo/redo round trip, limits), `kind_brush_test` (14: ground under
mountain, mine sites, deposits, preview, mask, style), `height_brush_test`, `brush_test`, `place_test`,
`units_test`, `players_test`, `resize_test`, `display_world_test` (mirrored world equals rebuilt),
`map_file_test`, `new_map_test`, `remake_copy_test`, `validate_test`, `deposit_veins_test`. Elsewhere:
`tests/content/kr_map_test.cpp` (round trip, broken files refused, interrupted save, v1 opens),
`tests/ui/column_list_test.cpp`, `tests/game/editor_{input,layout_kam_remake,menu_page,selection}_test.cpp`,
`height_tool_test.cpp`. None covers composing terrain from several sources.

Measured (release unless said; none measures a composition):

| What | 256x256 | 1024x1024 | Source |
|---|---|---|---|
| Passability cache, changed | 1.58 ms | 24.0 ms | `docs/design/terrain-state.md:173-189` |
| Renderer update, whole map | 1.17 ms | 20.1 ms | same |
| Display world rebuild (200 houses, 500 units, 1000 fields) | 460 ms | 4.7 s | `docs/design/editor.md:101-103` |
| Display rebuild, largest installed map | 106 ms | | same |
| `checkMap` (debug, 14 000 trees) | 8 ms | | `editor.md:585-586` |

The budget there is 33 ms an edit. Inference: hide, delete or reorder of a layer changes terrain under entities and
so wants the rect path (`mirrorTerrain`), not a rebuild; layers holding houses or units make it entity deltas too.
`tests/mapdoc/rebuild_measure_test.cpp:132-178` has hidden `[.measure]` cases for brush samples and
`resize_test.cpp:200` for resize; no recorded resize time was found in `docs`.
