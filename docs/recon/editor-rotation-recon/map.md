# Ground brush: tile rotation ("Losowy obrót", key R)

Map, 2026-12-23, `main` at `0e772dde`. `R:` = `D:\Projekty\kam_remake_ref\src\`. [O] Observable, [I] Internal. Line
numbers in `brush.hpp`, `brush_kind.cpp` and `terrain_page.cpp` are those of `main`, before the work in progress.

## Goal

A checkbox on the ground painting page, "Losowy obrót", on by default. With it off the brush lays every freely
rotating tile with one chosen direction and R turns that direction.

## 1. Where today's rotation comes from

- Computed tile: `rotation = tileVariantHash(x, y, mapSeed) & 3`
  (`src/render/src/terrain_appearance.cpp:269-281,319-322,451-454`). Deposit tile: bits 16-17 of a salted hash
  (`:446-447,489-493`). Nothing is rolled per stroke.
- `mapSeed` is an application option with a default, used by the editor and the match
  (`src/game/include/kr/game/application.hpp:90`, `src/game/src/editor/editor_context.hpp:32`,
  `editor_screen.cpp:192`).
- Computed rotation is stored nowhere. A rotation is stored only in a saved look, which imported maps have and new or
  painted maps do not: `data::TileLook::rotation` (`src/data/include/kr/data/tile_look.hpp:33`), in the document as
  `TileState::look` (`src/mapdoc/src/document.cpp:64`), in `.krmap` as layer `look`
  (`src/content/src/kr_map.cpp:167-181,212`), in the match save (`src/content/src/save_file.cpp:196-208`).
- Sim: no rotation in `sim::Terrain`. Only the **import** reads a saved look's rotation to derive sim data
  (`src/content/src/original_map.cpp:214-225`, `src/content/src/mission_terrain.cpp:1035-1042`). The brush derives mine
  sites from corner kinds (`document.cpp:151-156`). A brush rotation is picture only.
- Neighbour repaint: a computed tile keeps its hash, so it turns the same way whenever it is a one-kind tile again; as
  a transition tile it takes the corners' rotation (`terrain_appearance.cpp:376`). An imported tile keeps its saved
  look while its corners equal the snapshot, then is computed (`:498-524`).

## 2. Which tiles can be turned

| Tile | Rotation today | Governed by the option |
|---|---|---|
| One kind in all corners (ground, water, mountain, variants) | hash | **yes** |
| Deposit picture | salted hash | **yes** |
| Layered (diagonal, 3-4 kinds, pair without a ready tile): the base | always 0 (`:410-411`) | **yes**, the base only |
| Layered: the layers | the mask's corners; tile and mask turn together (`:95-110,432`; `terrain_shaders.hpp:236-238`) | no |
| Two-kind ready tile, shores included | corners + table rotation (`:82-91,376`) | no (but see 126/127) |
| Waterfalls, bridges (`tkCustom`, `terrain_transitions.json:142`) | saved look only | no; the brush never lays them |
| Field, wine soil, road | 0 or the overlay table (`:574,603`) | no |

Water flow:
- Animation frames are sampled with the base tile's rotation (`src/render/src/terrain_shaders.hpp:185-221`), or with the
  layer's when the base has no animation (`:200-214`, `terrain_atlas.cpp:90-105`). So **the rotation is the flow
  direction**. Same in Remake [O] (`R:render/KM_RenderTerrain.pas:341,366-370`).
- Animated kinds' tiles: water 192/193, fast water 209, grassy water 48, swamp 40-43, ice 44, shores 105-127 and the
  rock shores (`data\defines\tiles.json` of the r16397 install).
- Water has the lowest order (-4, fast water -3, `assets_src/terrain/terrain_kinds.json:30-31`), so in a layered tile it
  is the base. A river's diagonals therefore need the base turned.
- A water or ice layer over water cannot turn independently of its mask.
- Shores flow as their corners dictate. One pair has two versions: water/grass three-corner tiles 126 and 127, same
  corners, different frames (tiles.json). Our table uses 127 (`terrain_transitions.json:93,107`). Remake swaps them by
  the flow direction (section 4). That 126 flows the other way is inferred; the frames were not viewed.
- Which way the art flows at rotation 0, and whether other shores visibly run, was not verified (binary).

## 3. Storing the chosen rotation

| | A. Turn layer beside the look | B. Write a saved look | C. One water direction per map |
|---|---|---|---|
| What | `u8` per tile: 0 = hashed, 1..4 = turn 0..3 | bake picture + rotation into `look`, update `lookKinds` | one value in `.krmap`, renderer applies it to water |
| Simplicity | one small rule in render | hard: `lookKinds` is per vertex and shared by 4 tiles, so updating it can revive a neighbour's stale picture | smallest |
| Undo | one byte in `TileState` | `lookKinds` is not in `VertexState` today; must be added | entity snapshot |
| Format | new optional `.krmap` layer; save format too | none | new `.krmap` key; save too |
| Later repaints | turn stays with the tile and returns when it is one-kind again | lost once a corner changes | always applied |
| Meets R | yes | yes | no: one direction for the whole map, no bends |
| Cost | 1 byte/tile, omitted when unused | 16 bytes/tile on painted maps | none |

**Recommendation: A.** Runner-up: B, only if formats must not change.

Design of A:
- `data::SavedTerrainLook` gets `turns`. It already travels with the map through `match_assembly.cpp:367`, the launcher,
  the session and the save, so no new plumbing. `empty()` keeps meaning "no saved look".
- Rule in `tileLook`: the turn overrides the rotation of (a) a tile whose four corners are one kind (computed, saved or
  deposit picture) and (b) the base of a layered tile. Ready two-kind tiles keep theirs; only 127/126 is chosen by it.
- The brush writes the turn (fixed: r + 1, random: 0) on every tile around a painted vertex whose lowest-order corner
  kind is the brush kind. This covers the area, size 0 and the river's banks, and leaves a river's banks alone when land
  is painted next to it.
- Omit the layer when all zero (as `roadOwner`, `kr_map.cpp:214-217`), so undo gives equal file bytes.
- `.krmap` version: follow the `roadOwner` pattern (optional layer, version stays 1). An older build refuses such a map
  with "unknown layer" (`kr_map.cpp:431-434`). Whether `roadOwner` came after version 1 shipped was not checked; while
  no release exists this is harmless.
- Save file: bump its version (the writer at `save_file.cpp:196-208` has no optional parts). Network protocol: none; a
  guest reads the look from its own map copy (`docs/design/map-format.md:193`).

## 4. Remake, and a re-align tool

- [O] The brush turns every plain tile at random; no option (`R:terrain/KM_TerrainPainter.pas:430,758`). "Random
  elements" concerns variants only (`R:gui/pages_maped/terrain/KM_GUIMapEdTerrainBrushes.pas:217-219,273`).
- [O] "Magic water", on the single-tiles page: a click turns the whole connected water and ice (8 neighbours) to the
  clicked tile's next quarter turn (`KM_TerrainPainter.pas:1728-1817`,
  `KM_GUIMapEdTerrainTiles.pas:122,272-275`). Only water and ice tiles and shores 126/127 change; 114, 115, 119, 194,
  200, 210, 211, 235, 236 and ice 4, 10, 12, 22, 23 are left (`:1734-1740`).
- [O] It picks 126 when (flow - tile rotation) mod 4 = 3, 127 when it is 1, else leaves the tile (`:1798-1813`).
- [O] "Rotate tile" turns any single tile with its corners (`:2222-2247`). We reject single tiles
  (`docs/design/editor.md:53`).

**Re-align tool: not now.** With A, painting water over an existing river with the box off re-turns it (kinds unchanged,
turn written), imported rivers included, and the author can turn bends stroke by stroke. A one-click "align this water
body" (flood fill writing turns) is a small follow-up on the same layer if the owner finds repainting long rivers
tedious. It replaces nothing: it cannot follow bends.

## 5. Seeing the direction before painting

- The preview paints into a throwaway stroke and renders the computed looks (`src/mapdoc/src/brush_objects.cpp:167-175`,
  `editor_screen.cpp:614-638`). The shader animates the preview like any tile and the editor's animation tick runs on
  real time (`editor_screen.cpp:653-655`), so with A the hovering preview shows the flow.
- It does **not** carry turns yet: `setPreview` computes from the renderer's own `saved`
  (`terrain_renderer.cpp:516-532`). Pass the document's turns to it.
- `PaintAim` needs the turn, or R would not refresh the preview (`map_tool.hpp:38-45`, `editor_screen.cpp:625`).
- No preview during a stroke (`editor_screen.cpp:617-618`); the painted tiles show it.
- No digit or arrow: the preview is enough; the checkbox hint names R.

R is free on the ground page: its only other use is "erase" in the town page's and the match's build menu
(`town_page.cpp:247-256`, `game_input.cpp:909-912`), and only the shown page's `handle` runs (`side_column.cpp:179-181`).
Name fields already swallow keys (`editor_screen.cpp:274-275`).

## 6. Widget row, default

| Widget | Type | Font, colour, align | Position, size (content box) |
|---|---|---|---|
| "Losowy obrót" / "Random rotation" | `addCheckbox`, `wrap`, in `m_kindControls`; hint "Wyłączone: klawisz R obraca stawiane kafle" | checkbox default (Metal), as the players page | 0,296 180x18 |
| "Dodaj obiekty" (A3b) moves | same | same | 0,314 180x18 |

The swatches end at 296 and the content box is 332, so two 20 px rows (A3's 304) do not fit. Two 18 px rows end at 332
exactly. Not verified: that a Metal caption and the box look right at 18 px; if not, the fallback is a swatch row step
of 35 instead of 36.

**Switch or per kind:** remember it per kind (as the deposit slice does with amounts), default **off for Water,
FastWater, GrassyWater**, on for every other kind. A river is then right without any action, and mountains stay varied.
One direction shared by all kinds. R acts only with the ground tool in hand and the box off; each press turns a quarter
clockwise. Direction and boxes are page state, not saved. Existing maps do not change (turn 0).

## 7. Slice

One slice, **E-rot**, after the deposit slice and A3a/A3b are merged. Size read 2600 / write 450 (with tests).

Conflicts: the deposit slice (slot2) adds `KindBrush::amount`, changes `KindTool::drag` and `paintAim` and adds text id
`kOwnTextBase + 270`. A3a (slot3) adds `KindBrush::scatter` and a call at the end of `paintKind`. A3b rewrites parts of
`terrain_page.{hpp,cpp}` and places "Dodaj obiekty".

Signatures:

```cpp
// src/data/include/kr/data/saved_terrain_look.hpp, in SavedTerrainLook
std::vector<std::uint8_t> turns; // W * H or empty; 0 = the tile's own, 1..4 = quarter turns clockwise + 1
// src/mapdoc/include/kr/mapdoc/stroke.hpp, in TileState
std::uint8_t turn = 0;
// src/mapdoc/include/kr/mapdoc/brush.hpp, last member of KindBrush
std::optional<std::uint8_t> rotation = {}; // 0..3; none: each tile turns by its place
// src/render/include/kr/render/terrain_renderer.hpp
void setTurn(std::int32_t x, std::int32_t y, std::uint8_t turn);
void setPreview(const sim::TerrainView&, const sim::TerrainDirty&, std::span<const std::uint8_t> turns);
// src/game/src/editor/map_tool.hpp, in PaintAim
std::optional<std::uint8_t> rotation;
```

Steps:
1. Format: `turns` in `kr_map.cpp` (layer `turn` in `Layer`/`kLayers` `:31-67`, encode `:200-219`, decode `:265-272`,
   values 0..4 `:123-149`, size check in `validateMap` `:604-622`), and in `save_file.cpp:196-264` with a version bump.
2. Document: `Stroke::tile` reads, `Stroke::write` stores, allocating on the first non-zero
   (`document.cpp:54-65,188-193`); mark `TerrainDirtyMask::Deposit` as a look write does, so render refreshes.
3. Brush: in `paintKind` (`brush_kind.cpp:194-211`), after the vertices, write turns by the rule of section 3. The kind
   order is read from `stroke.rules().sim.terrainKinds` (field name assumed `base.order`; check).
4. Render: apply the turn at the end of `tileLook` (`terrain_appearance.cpp:498-525`). `setTerrain` must keep `turns`
   when there are no looks (`terrain_renderer.cpp:446` drops the whole struct today). `computeAndUpload` for a preview
   uses the passed turns. Data for 126: an optional reversed tile on the combo entry in `terrain_transitions.json` and
   `data::ComboTile` (parser `src/data/src/terrain_transitions.cpp:79-81`), chosen as section 4.
5. Editor: `applyChange` forwards turns (next to `editor_screen.cpp:575-584`, which skips maps without looks);
   `refreshPreview` passes `aim.rotation` and the turns (`:634-638`).
6. Page: per-kind flags and the direction in `KindTool`; checkbox from `update.checkChanges`; R with
   `input.wasPressed(platform::Key::R)` without Ctrl, in `TerrainPage::handle` (`terrain_page.cpp:352-412`); set both in
   `drag` and `paintAim` (`:150-175`). Text ids: next free after the merged slices, English and Polish.
7. Docs: `editor-panel.md` ground page rows, `editor.md:53` wording, `map-format.md` layer table and save note.

Critical tests:
1. `.krmap` round trip with turns; a map without them writes no layer; value 5 is rejected.
2. Save and load keeps turns.
3. `tests/mapdoc/brush_test.cpp`: fixed stroke writes turns, a random stroke over it clears them, land painted beside
   water keeps the water's turns, undo and redo give equal bytes.
4. `tests/render` appearance: a turn overrides one-kind, deposit and layered-base rotation and not a ready two-kind
   tile's; 127 becomes 126 at relative turn 3.

Checks: `tools/check.ps1 -Filter "^mapdoc\."`, `^content\.`, `^render\.`, `^game\.`; format change, so the full quick
suite; `tools/kr.ps1 format`.

Done when: the box is off for water by default; R turns the preview and the painted river; save, reopen and a test match
show the same flow; maps without turns look as before.

## Not verified

Flow direction of the art; look of 126 and of the other shores; checkbox at 18 px; save file's version constant; the
kind table's order field name; nothing was built or run.
