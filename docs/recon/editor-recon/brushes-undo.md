# Editor brushes, undo and partial refresh (research, queue item 18)

Input to the editor design note. Code pinned to commit `d03b9000`. Reference paths are under
`D:\Projekty\kam_remake_ref\src` (r16397). **[O]** = observable Remake behaviour, **[I]** = internal.
"Inference" and "unverified" mark what was not read or measured.

## 0. Conclusions

| Topic | Recommendation | Runner-up |
|---|---|---|
| Kind brush | Paint vertex kinds only; the existing renderer derives transitions | Add a user-chosen mask style (soft/straight) later |
| Height brush | Own brush with a fixed-point stroke buffer, four modes, slope overlay, optional "keep walkable" clamp | Remake's formula as is |
| Objects, deposits, biomes | Explicit writers with validity predicates from sim rules; biome = preset over kind + object brushes | Biome as a stored layer |
| Undo | Per-stroke sparse before/after diffs of terrain arrays plus entity records, one history | 32x32 chunk copy-on-write |
| Refresh | Settle and commit once per frame; on large maps defer the passability relabel to mouse-up | Incremental connectivity labels |

Two gaps that the editor must close (both verified): (a) painting a kind clears the mine-site bits and nothing in sim
recomputes them, so iron and gold mines cannot be placed on edited mountains; (b) the renderer keeps a saved look for
tiles whose corners match the load-time snapshot, so the saved map needs a matching look and snapshot (section 1.4).

## 1. Terrain kind brush

### 1.1 What Remake does

- [O] The brush sets the kind of vertices. Size 0 paints one vertex; otherwise every tile in a circle or square gets
  all 4 corners painted (`terrain/KM_TerrainPainter.pas:397-427`). Max size 32 (`common/KM_Defaults.pas:365`).
- [I] It then rebuilds the area plus a ring of tiles from the four corner kinds (`KM_TerrainPainter.pas:1488-1515`).
- [O] Tile choice: one kind -> base tile or a weighted random variant with random rotation (`:656-670`); two kinds ->
  an edge tile from a `[upper][lower][1..3 corners]` table with rotation; diagonals are flattened to the
  three-corner tile, losing a corner; 3 or 4 kinds -> nothing fitting unless a mask style is selected, which then
  draws layers. Details: [terrain-mask-selection.md](../../research/kam-remake/terrain-mask-selection.md) sections 2-3.
- [O] With no mask selected, a pair without an edge tile leaves the old tile in place (`:767` area; mask-selection
  note section 3.1). The vertex kind changes but the picture does not.
- [O] Optional "objects with terrain" scatters the kind's objects while painting (`:438-443`).

### 1.2 What we already have

- Sim stores only the vertex kind (`src/sim/include/kr/sim/terrain.hpp:202-203,228`); the writer is
  `TerrainState::setKind` (`src/sim/src/terrain_state.cpp:21-28`).
- The tables are data: `assets_src/terrain/terrain_transitions.json` has 121 `upper/lower` combo rows (from line 2),
  `randomTiling` (line 125), mask kinds, types and images (lines 145-199) and the computed-layer default `mkSoft2`,
  blending 8 (line 200). `terrain_kinds.json` carries base tile and layer order.
- The renderer already derives every look: `TerrainStyle::lookFromCorners`
  (`src/render/src/terrain_appearance.cpp:283-301`): any Custom corner -> empty look; one kind -> variant picked by
  a hash of (x, y, seed) (`:269-281,319-344`); two kinds -> combo (`:346-378`); otherwise masks (`:380-436`).
  Diagonals deliberately use masks (`:358-362`).

### 1.3 Algorithm for the editor

```
stroke sample (centre, size, shape, kind K):
  vertices = size 0 ? {nearest vertex} : all 4 corners of every tile inside the circle/square of `size`
  for v in vertices (in row-major order): record old value for undo; TerrainState.setKind(v, K)
  once per frame: commit (section 5); renderer recomputes looks of the tiles x0-1..x1-1, y0-1..y1-1
tile look (already implemented), corners TL,TR,BR,BL:
  any corner Custom        -> keep the map's saved tile (or blank)
  all equal                -> base tile; with chance 1/oneIn a weighted variant; rotation from hash
  two kinds, not diagonal, table has (higher number, lower number, count of higher corners)
                           -> that tile, rotation = shape rotation + table rotation
  otherwise                -> base = kind with the lowest layer order; the others as masked layers in rising order
```

Variants are a pure function of position and map seed, so repainting, undo and reload give the same picture; unlike
Remake there is no re-roll. A player-visible "re-roll variants" would need a seed or per-tile salt in the map.

### 1.4 No direct transition, and traps

- We always have a fallback: the masked layers. So every pair of non-Custom kinds is drawable. The open issue is
  taste, not capability (e.g. water next to snow has no edge tile, only a soft mask). The generator's transition
  graph (`docs/design/editor-generator.md`, "Tile identity") can later insert intermediates; a brush option
  "auto intermediate ring" (BFS over pairs that have combo tiles) is cheap but changes what the user painted, so keep
  it off by default.
- Passability of an edited tile is derived: layered unless all corners share a kind; a flag needs 3 of 4 corners
  (walk also 2 when the base has it); lava or abyss on any corner blocks
  (`src/sim/src/passability.cpp:25-36,47-64`).
- A kind change clears the tile base override and mine-site bits of the 4 tiles (`terrain.hpp:226-228`,
  `src/sim/src/terrain.cpp:54`). Deposits stay.
- **Mine sites.** Mine placement reads the bit (`src/sim/src/build_query.cpp:98`), and only the importer computes it
  (`src/content/src/mission_terrain.cpp:892-912`). Its rule: the base tile is minable at rotation 0, or the two top
  corners are iron/iron-mount (gold/gold-mount) and the two bottom corners are roadable kinds. The editor must apply
  the corner half of this rule after a kind change (move it into a shared function); the tile-id half needs the
  look.
- A stroke back to the original kind restores the original picture (`terrain_appearance.cpp:510-523`), but not the
  cleared tile base or mine bits; only undo (or recompute) restores those.
- Painting over a deposit leaves a deposit tile that draws as deposit (`:503-505`). The brush should remove the
  deposit when the new kind is not its ground.

## 2. Height brushes

### 2.1 Remake behaviour

- [O] Parameters: circle or square, size 1..15, slope 1..15, speed 1..15
  (`gui/pages_maped/terrain/KM_GUIMapEdTerrainHeights.pas:76-92`). Left button raises, right lowers.
- [O] Per update step, per vertex within size: weight `w = 1 - d/size` (Euclidean for circle, Chebyshev for
  square), shaped `w^((slope+1)/6)`, times `4.75/14*(speed-1)+0.25`; fraction is accumulated so slow speeds work;
  clamp 0..150 (`KM_TerrainPainter.pas:1626-1697`, `KM_TerrainTypes.pas:182`).
- [O] Flatten: target is the height under the cursor, no overshoot (`:1660-1693`). "Unequalize" amplifies the
  difference to the north-east neighbour with noise on flat ground (`:1642-1658`). Also: set constant height
  (`:1569-1598`) and raise/lower all vertices of one kind by 1 (`:1600-1618`).
- No smooth brush was found in the height page or painter.

### 2.2 Ours

- Heights are 0..255 with `T = round(R*17/10)` (`terrain.hpp:160-163`, `passability.hpp:44-57`); writer
  `TerrainState::setHeight` (`terrain_state.cpp:12-19`).
- Proposed modes: raise, lower, flatten (target = height under the cursor at stroke start, or a typed value), smooth
  (blend toward the mean of the 4 neighbours plus the two along the mesh diagonal; editor-generator asks for
  diagonal-aware smoothing). Parameters: radius 1..16, shape circle/square, strength (height units per second at the
  centre, time-based not frame-based), falloff (hard, linear, smooth).
- Keep a per-stroke `int32` 8.8 fixed-point buffer of touched vertices (not persistent state): strength accumulates
  there, the terrain gets the rounded value. No float in state; editor-side float is acceptable but not needed.

### 2.3 Slope limits

- Rule (in Remake units after `remakeHeightOf`): left, top, bottom sides and the NW-SE diagonal differ by `< limit`,
  right side and NE-SW diagonal by `< 2*limit` (`passability.cpp:154-165`); walking 25, houses 18, mines 25
  (`passability.hpp:153-157`; [O] `terrain/KM_Terrain.pas:4866-4919`, see terrain-tiles.md section 5).
- Show: overlay layer tinting tiles by class (too steep to walk; walkable but no house; fine) from
  `slopeBelow(…, 25)` and `slopeBelow(…, 18)`, live under the brush. Never show only raw height differences: the
  rule is asymmetric.
- Enforce: off by default, because cliffs are wanted. Optional "keep walkable" toggle: after the stroke sample,
  lower each raise (or raise each lower) until every touched tile passes limit 25; iterate only inside the rect plus
  1 ring, bounded passes. Inference: the simplest form is rejecting the sample's vertex delta when one of its 4
  tiles would stop passing (Remake does this for script height changes, `KM_Terrain.pas:715-752`).

## 3. Object, forest, deposit and biome brushes

### 3.1 Remake

- [O] Single object place/erase, and a scatter brush: per tile and enabled type (trees, flowers, mushrooms, stumps,
  dead trees, stones, bushes, cactus, ruins) chance `min(1, 2/(400 div density))`, density up to 30; "override"
  replaces existing objects, "clean" removes; applied once per cursor cell change
  (`KM_TerrainPainter.pas:1519-1566`, `KM_GUIMapEdTerrainObjects.pas:119`).
- [O] Validity: the type list depends on the vertex kind (mushrooms, stumps, dead trees on grass and dirt families;
  bushes, cactus on sand); flowers need wolf passability; stones and ruins need road-buildable ground; tree species
  comes from the ground, age chosen or random (`:481-539`). Only when the lower-right vertex kind matches (`:481`).
- [O] Deposits are ordinary tiles/kinds (stone stages, ore tiles); there is no separate brush layer
  (terrain-tiles.md section 4). No biome brush; the generator has 24 biomes (terrain-tiles.md section 6).

### 3.2 Writes and rules for our editor

| Brush | Writes | Valid when | Notes |
|---|---|---|---|
| Object | `setObject` (report-only, `terrain_state.cpp:70-77`) + `settleNow` over the tiles | tile on map, no lock, no house footprint; blocking objects not on a unit or a road | Block object is the explicit barrier; erase = `kNoObject` |
| Forest | object = tree of chosen age; tree registry entry | tile walkable and soil (`tileIsSoil`, `passability.hpp:168-170`), no overlay, lock, deposit, object; no neighbour tree (`tree_growth.hpp:83`) | Species from the four corner kinds (`tree_growth.hpp:77-80`) |
| Deposit | `setDeposit(resource, stage)` (`terrain_state.cpp:39-46`); optionally paint the matching kind | stone: stage 1..5; iron/gold: stage or exhausted; coal: stage (`terrain.hpp:72-100`); no house or object | Ore also needs ground kind for mine sites (1.4) |
| Biome / region | nothing of its own | per underlying brush | Preset: weighted kinds + object set + densities |
| Barrier zone | owner question 6 | | |

- **Forest density:** make it a target (percent of valid tiles occupied), decided per tile by
  `hash(x, y, strokeSeed) < density`. Holding the brush then converges instead of filling up, and the result is
  independent of frame rate and visit order. Erase mode removes only the brush's categories.
- **Tree registry:** `m_trees` is filled from terrain objects (`src/sim/src/tree_growth.cpp:136,196`). Whether an
  object written after setup joins it was not traced; the design must give the editor one tree-aware writer
  (or rebuild the registry at commit/test start). Unverified.
- **Deposit ground.** `editor-generator.md` requires ground-under-deposit and post-mountain heights as sim state set
  by the editor. `Terrain` has neither array yet (`terrain.hpp:294-303`), so the deposit brush depends on that slice.
  The brush should store the previous kind as ground.
- Objects, forest and deposit tiles that block must be re-validated by later kind and height strokes: show invalid
  ones in the overlay rather than silently deleting (deposit case in 1.4 excepted).

## 4. Undo and redo

### 4.1 Practice

- [I] Remake stores full snapshots per checkpoint, one per area (terrain, units, houses), terrain including the
  painter's kinds and height fraction; undo restores the previous checkpoint of that area and recomputes the whole
  map (`maped/KM_MapEditorHistory.pas:189-296,822-842`); house undo demolishes and re-adds all houses (`:550-603`).
  Depth 20..1000, default 250 (`common/KM_Defaults.pas:538-540`). Its own comment records a bug when the oldest
  base checkpoint is dropped (`:678-683`). A checkpoint is made on mouse-up (`maped/KM_MapEditor.pas:954-1030`).
- Qt's undo stack (used by Tiled-style editors): command objects with `undo/redo`, opt-in merge and macros
  ([QUndoCommand](https://doc.qt.io/qt-6/qundocommand.html), Qt 6 docs; search summary).
- Record each tile once per stroke: TEdit fixed undo corruption from re-saving painted tiles
  ([release notes](https://newreleases.io/project/github/TEdit/Terraria-Map-Editor/release/5.1.0-beta6), search
  summary). OpenRA's editor history was not checked.

### 4.2 Variants

| | A. Inverse commands | B. Per-stroke sparse diffs | C. 32x32 chunk copy-on-write |
|---|---|---|---|
| Correctness | Weak for brushes: accumulation, clamps and cleared tile base/mine bits make inverses lossy | Exact: restore bytes | Exact |
| Memory per stroke (r=15 over 200 tiles of path, about 6k tiles) | small, but must store old values anyway | about 150 KB | 8 KB per touched chunk, about 80-200 KB |
| Whole-map op 256 / 1024 | trivial if invertible | about 1.5 MB / 25 MB | 0.5 MB / 8.4 MB |
| Simplicity | one inverse per tool | one recorder for all tools | chunk bookkeeping, entity records still separate |
| Refresh after undo | rect | rect from the diff | chunk union |

For comparison, Remake-style full snapshots of our arrays (about 8 B per tile): 0.5 MB at 256x256 and 8.4 MB at
1024x1024 per step, i.e. 50 MB and 840 MB for 100 steps. Sizes are arithmetic from the array layout, not measured.

**Recommend B.** Records: `{vertex, old height, old kind, new height, new kind}` (8 B) and
`{tile, old 6 bytes, new 6 bytes}` for object, overlay, lock, tile base, mine site, deposit (16 B). Runner-up C if
generator regeneration under undo becomes routine.

- **Capture:** in one editor-side wrapper around `TerrainState` mutators (the only write path,
  `terrain_state.hpp:15-21`). `setVertexKind` changes tile bytes as a side effect, so capture the 4 neighbouring
  tiles before calling it.
- **Restore:** write heights and kinds first, then tile bytes (kind writes clear tile base and mine sites).
- **Stroke grouping:** press to release = one entry; a `vertex/tile -> record index` table keeps the first "old" and
  updates "new"; a click with no change adds nothing; Esc during a stroke applies the entry backwards. Mouse released
  outside the map still closes the stroke. Redo stack dropped on a new edit.
- **Limit:** by bytes (e.g. 256 MB) and count (e.g. 500), dropping the oldest entries. With diffs, dropping the
  oldest is safe: there is no base snapshot.
- **Houses and units:** same stack, same entry type, as `add record` / `remove record` pairs holding everything the
  editor can set (type, tile, hand, wares, settings, group size and columns). Refer to entities by type and tile, not
  `EntityId` (a re-added entity gets a new id). Placing a house also changes terrain (locks, flattening, roads), so
  its entry carries the terrain diff and the entity record; undo removes the entity silently (no rubble, no events),
  then restores the bytes. An editor-only silent add/remove API is needed; the existing calls are game actions
  (`src/sim/include/kr/sim/world.hpp:365-379`). Alternative to decide in the design note: the editor keeps entities
  in the map document and `World` only mirrors them.

## 5. Partial refresh

`R` = changed vertex rect `[x0,x1) x [y0,y1)`. Flow for an editor batch: mutators -> `settle()`/`settleNow()` ->
`World::commitTerrainEdits()` (`src/sim/src/world.cpp:1080-1084`; accessor `world.hpp:275`) -> consumers take the
returned rect.

| Derived data | Margin | Rect path today | Whole map today | Cost 256 / 1024 |
|---|---|---|---|---|
| Passability flags | vertex: tiles `x0-1..x1-1`; tile edit: same tile | yes: `terrain_state.cpp:106-116`, `walk_connect.cpp:108-117` | | negligible for brush rects (inference) |
| Connectivity labels (5) and diagonal blocks | whole map | no | `walk_connect.cpp:119-121,138-145`, only when something changed | 1.58 / 24.0 ms |
| GPU heights | R | yes: `terrain_renderer.cpp:253-272,472-474` | | small (inference) |
| Lighting | 1 vertex (reads south, west) | automatic: computed in the shader (`terrain_renderer.cpp:470-471`, `terrain_shaders.hpp:68-96`) | | none |
| Tile looks | tiles around R | yes: `:274-297,478-482`, mask Kind/Field/Deposit | `setTerrain` `:426-451` | whole-map call 1.17 / 20.1 ms (includes all tiles) |
| Road/overlay pictures | +1 tile beyond the looks | yes: `:295-296,483-488` | | small |
| Objects on screen | none | read live each frame (`src/render/src/map_object_layer.cpp:154`; height at `:103`) | | per visible tile |
| Picking, outlines | R | CPU height copy updated with the upload (`:262-267`) | | none |
| Seen-view copy (fog) | R | `src/game/src/seen_view.cpp:123-180` | full copy `:65-70` when rebuilt | not used with fog off |
| Minimap | R | no | `src/game/src/minimap.cpp:227` via `match_screen.cpp:1029-1043`, every 10 ticks | unmeasured |
| Tree registry, mine sites | edited tiles | none | | see 1.4, 3.2 |
| AI capability map | design: changed rect | not built | | |

Timings: `docs/design/terrain-state.md:173-189` (Ryzen 5 9600X, RTX 5070, flat map; renderer figure is a full-map
rect, so a brush rect costs far less).

Gaps to close in the editor slice:

- **Mask coverage.** `TerrainRenderer::update` refreshes looks only for Kind, Field, Deposit (and Overlay); a
  `Lock`-only or `Object`-only report changes no picture, which is correct today. `publishAll` omits
  Object/Deposit/Lock bits (`terrain_state.cpp:137-141`); use `setTerrain` for whole-map replace.
- **Report-only writes** (object, lock, tile base, mine site) do not go through `settle()`; the editor must call
  `settleNow` on their tiles (`terrain_state.hpp:48-54`).
- **Height edits** move objects and sprites through live reads, but entities with cached screen positions were not
  checked (unverified).
- **Minimap:** the editor has no ticks, so the 10-tick key never changes; key it on an edit counter and rebuild at
  most about 10 per second, or add a rect path (tile pixels of R).
- **1024 maps:** the relabel (24 ms) exceeds a frame. Commit looks and heights every frame, but defer `settle()` to
  mouse-up (or throttle to 4 per second). This works because `commitTerrainEdits` returns the report only after
  settling, so the design needs a "settle later" commit for the renderer (today `publishReport` asserts `pending`
  empty, `terrain_state.cpp:131-132`). Alternative: the renderer takes `pending` directly during a stroke. At 256
  settle every frame.

## 6. Questions for the owner (player-visible)

| # | Question | Recommendation |
|---|---|---|
| 1 | Should the kind brush choose the transition style (soft/straight/gradient) like Remake? | Not in the first version; one style (`mkSoft2`) |
| 2 | May the brush add intermediate kinds by itself (grass-sand ring) where no edge tile exists? | No by default; later an option |
| 3 | Should the height brush refuse unwalkable slopes? | No; show them in an overlay, optional "keep walkable" toggle |
| 4 | Undo depth? | By memory, about 500 steps; not a setting at first |
| 5 | Does undo also cover houses and units (one history)? | Yes, one Ctrl+Z for everything |
| 6 | What is the "barrier zone": a block object, or a marked area? | Block object (no new format or graphics) |
| 7 | Should an invalid result (deposit on water, tree on rock) be prevented or only marked? | Prevent while painting; mark those made invalid later |
| 8 | Re-roll tile variants (flowers, pebbles) on demand? | Not now; variants follow position and map seed |
