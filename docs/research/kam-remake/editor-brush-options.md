# Remake's terrain brush options

Reference: KaM Remake r16397 copy. `[O]` Observable, `[I]` Internal. `R:` = `kam_remake_ref/src/`. Mask and tile
pictures are binary and were not viewed.

## 1. Transition masks

- [I] 6 mask kinds: none, Soft1, Soft2, Soft3, Straight (pixel masks), Gradient (alpha mask); 7 corner layouts; up to
  3 layers over a base (`R:res/KM_ResTilesetTypes.pas:15,40,126-133`). Listed from "softest" (`:139`).
- [I] Masks are ready tile images; a transition sprite is baked from a kind's base tile and a mask at load
  (`R:res/KM_ResSprites.pas:1758-1846`).
- [O] Brush page: one button per kind plus "magic brush" (`R:gui/pages_maped/terrain/KM_GUIMapEdTerrainBrushes.pas:193-200`).
  The blending slider is hidden (`:215`). Default is none (no initialiser found; inferred).
- [O] Mask none: a changed tile takes the ready transition tile of its kind pair; a pair without one keeps the plain
  brushed tile, a hard edge (`R:terrain/KM_TerrainPainter.pas:429,749-773`). Mask chosen: ready tiles are skipped for
  mixed tiles and layers are laid where a tile disagrees with its neighbours (`:767,1319-1340,1508-1509`).
- [O] Magic brush: applies the chosen mask to painted ground without changing kinds; replaces the kind of existing
  layers; with "none" removes them (`:1350-1373,1478-1483`).

## 2. Ours

- [I] We have masks, the same ready images, composed in the shader (`src/render/src/terrain_shaders.hpp:223-243`).
  Nothing generates a mask shape procedurally in either game.
- [O] A two-kind tile takes the ready transition tile. Diagonals, pairs without one and 3-4 kinds are layered
  (`src/render/src/terrain_appearance.cpp:297-300,357-367,380-436`), always with Soft2, blending 8
  (`assets_src/terrain/terrain_transitions.json:200`).
- [O] All kinds are in the data (`terrain_transitions.json:145-198`), and an imported tile keeps its saved layers while
  its corners are unchanged (`terrain_appearance.hpp:113-116`).
- Visible difference: no choice of edge style; no restyling of existing edges; where Remake's default leaves a hard
  edge or folds a diagonal into a three-corner tile, we blend (deviations.md #5).

**Leave** the choice. It adds no gameplay, `docs/design/editor.md:54,103-105` already rejects it, and it needs a stored
per-tile or per-map style (new brush data, possibly format). If Soft2 looks wrong, change the one data value
(all computed edges at once).

## 3. The checkboxes

**Random elements** [O]. On: a plain tile may take a variant: 1 in 6 for ground, always for ore and mountains
(`KM_TerrainPainter.pas:656-669`, table `:177-205`). Off: the base tile. Rotation is random either way (`:430,758`).
For coal, gold, iron and stone, off also means one amount: base tiles 155, 147, 151, 132 are stages 4, 4, 4, 5
(`assets_src/terrain/deposits.json:2,12,18,24`).

Ours [O]: variants are derived, not stored: hash of (x, y, map seed), same 1 in 6
(`terrain_appearance.cpp:269-281,319-343`, `terrain_transitions.json:126-139`). No roll per stroke; repainting gives the
same picture. "No variants" per stroke has nowhere to be stored, since the brush writes vertex kinds only. A map-wide
switch is possible (map format change). **Leave.**

**Override custom tiles** [O]. Off: hand-placed tiles are not rebuilt or masked around the stroke
(`KM_TerrainPainter.pas:695,1295-1301,1348`); tiles directly under a brush of size 1+ are overwritten regardless
(`:429-431`). Ours: no hand-placed tiles. Saved looks of imported tiles give way once a corner changes. **Leave.**

**Objects on terrain** [O]. While painting, also scatters objects over the brush area each time the cursor moves, with
the objects page's settings; if density is 0 it sets trees and other objects at density 10
(`...Brushes.pas:277-285`, `KM_TerrainPainter.pas:438-443,1533-1565`). At density 10 each enabled type has a 5% chance
per tile; the object suits the kind (`:481-539`). It has a meaning for us: we have tree and object brushes
(`src/mapdoc/include/kr/mapdoc/brush.hpp:54-61`). **Take later**, with the Objects page: medium (which objects per
kind as data, one switch).

**Fix brushes** [O]. After a confirmation, re-derives the brush's vertex kinds over the whole map from the tiles, so the
brush works on loaded or hand-tiled ground (`KM_TerrainPainter.pas:636-653`, `...Brushes.pas:351-361`). Vertex kinds
are our map data. **Leave.**

## 4. Deposit amount

- [O] Remake's brush page has **no amount control** (all its controls: `...Brushes.pas:162-233`). Painting ore picks a
  variant tile, and the tile is the amount (`KM_TerrainPainter.pas:197-204,663-665`). Uniform amount only via "random
  elements" off (above). "No ore" on a mountain is the separate bare gold or iron mountain kind.
- [O] Stages 1-5 each for stone, coal, iron, gold; exhausted pictures exist for gold (157-159) and iron (160-163) only
  (`deposits.json`). [I] Other exact amounts are set in Remake by picking single tiles (inferred, palette not read).
- Ours [O]: amount drawn from the original's mix, fixed by tile index: stone 2-5, others 1-5; same-resource ore keeps
  its amount; bare gold/iron mountain kinds lay "exhausted" over ore (`src/mapdoc/src/brush_kind.cpp:97-165`).
- A control "mix (default), 1-5": an amount field in `KindBrush`; `settleDeposit` must then overwrite existing ore
  (`:149-151` keeps it). The picture follows the amount already (`terrain_appearance.cpp:471-493`); no format change.
  Amount 0: gold/iron would duplicate the mountain swatches; coal/stone have no exhausted state, and coal ground with
  no deposit would likely still show the coal picture (tile 155), which misleads. So no 0.

**Take** (an addition beyond Remake's brush): small, one slice with panel control and a test. It serves fair resource
balance on maps. The panel's ground page already ends at y 296 (`docs/design/editor-panel.md:169`); placement needs a
look.

## 5. Water direction

- [O] Direction is the tile's rotation: animation frames are drawn turned with the base tile
  (`R:render/KM_RenderTerrain.pas:341,366`). The brush rotates plain water at random (`KM_TerrainPainter.pas:758`).
- [O] "Magic water", on the single-tiles page (not the brush), turns all connected water and ice to one rotation, next
  quarter turn per click, and swaps shore tiles 126/127 to match (`:1728-1816`,
  `...KM_GUIMapEdTerrainTiles.pas:122`). Waterfalls are excluded special tiles.
- Ours [O]: computed water also gets a hashed rotation 0-3 (`terrain_appearance.cpp:319-322`); imported tiles keep
  theirs. No control. How visibly the animation flows was not verified.

**Take later**, only if rivers in play look chaotic: medium (a stored per-tile or per-body direction, map format and a
tool). Cheaper first step if it does: one fixed rotation for computed water (small, rendering only, changes existing
computed water).
