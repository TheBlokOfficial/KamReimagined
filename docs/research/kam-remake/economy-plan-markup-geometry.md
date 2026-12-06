# Plan markup and fence geometry (G2-17)

Source: Remake checkout `c24539f`. Files: RT = `src/render/KM_RenderTerrain.pas`, RP = `src/render/KM_RenderPool.pas`, T = `src/terrain/KM_Terrain.pas`, HC = `src/hands/KM_HandConstructions.pas`. No changelog entry after r16397 touched these (not checked line by line). Tags: **O** Observable, **I** Internal.

**Conventions.** Tile (pX,pY) 1-based spans x in [pX-1,pX], y in [pY-1,pY] (tile units; `CELL_SIZE_PX=40`, `CELL_HEIGHT_DIV=33.333`, `src/common/KM_Defaults.pas:13-14`). Screen y = row - `h`/33.333 (smaller y is higher on screen). `h` = `LandExt[row,col].RenderHeight` of the corner node at the tile's top-left index (the node is at x=col-1, y=row-1). Names: TL=`h[pY,pX]`, TR=`h[pY,pX+1]`, BL=`h[pY+1,pX]`, BR=`h[pY+1,pX+1]`. All quads are terrain-following (every vertex uses a corner height). All are rendered with immediate-mode quads, plain texture with the previous blend state (`SRC_ALPHA, ONE_MINUS_SRC_ALPHA`, RT:1172 sets it back after terrain) and white colour (`glColor4f(1,1,1,1)` last set RT:1062/989 area; no colour call inside the markup/fence procedures). Colour/blend in these two procedures is not set explicitly: inferred white, alpha-blended **I**. Sprites are whole GUI sprites (`u1,v1,u2,v2` of the atlas entry), no cropping except the vertical fence below.

## 1. Markup quads (road 105, corn 107, wine 108) RT:1412-1439 **O**

Texture ids `(none,105,107,108,none)` by field type (RT:1414). Two quads per tile, drawn as an X of two diagonal strips. Vertex lists in draw order; "dy" is added to the screen y after the height term (negative = up on screen). Quad strip thickness is 0.25 tile at both ends but sheared by 0.10 vs 0.

| Quad | Vertex | x | y = row-term - h/33.333 + dy | UV |
|---|---|---|---|---|
| A (TL to BR) | 1 | pX-1 | (pY-1) - TL + 0.10 | (u2,v1) |
| | 2 | pX-1 | (pY-1) - TL - 0.15 | (u1,v1) |
| | 3 | pX | pY - BR - 0.25 | (u1,v2) |
| | 4 | pX | pY - BR + 0.00 | (u2,v2) |
| B (BL to TR) | 1 | pX-1 | pY - BL + 0.00 | (u2,v1) |
| | 2 | pX-1 | pY - BL - 0.25 | (u1,v1) |
| | 3 | pX | (pY-1) - TR - 0.15 | (u1,v2) |
| | 4 | pX | (pY-1) - TR + 0.10 | (u2,v2) |

- The sprite is mapped with u across the strip and v along the diagonal, so the sprite is stored with its long axis horizontal (u runs v1 to v2 along length means the texture is rotated 90 degrees relative to its stored layout, as for horizontal fences). Not flipped otherwise; no per-tile variation. **I** (inferred from UV assignment)
- Vertices sit exactly on tile corners in x, so adjacent road tiles join end to end. Heights are the same nodes the terrain uses (terrain-following). **O**

## 2. House-plan rope RT:864-902, 1341-1409, HC:873-906 **O**

Edge list per plan: for each of the 4x4 `BuildArea` cells that is set, an edge is added where the neighbour cell inside the 4x4 grid is empty or outside the grid: N if `J=1 or HA[J-1,K]=0`, E if `K=1 or HA[J,K-1]=0`, S if `J=4 or HA[J+1,K]=0`, W if `K=4 or HA[J,K+1]=0` (HC:893-903). Cell position = `Loc.X+K-3, Loc.Y+J-4`. The plan list is drawn through the same `RenderFence(fncHousePlan,...)` procedure as fences, texture 105 on N/S, 117 on E/W (RT:1353). So the rope geometry is the fence geometry of section 3 with kind = plan, with no side bitmask and no fog test on the tile (RT:901). Edges are outlines only (no inner edges). Visible only to owner and allies (see economy-construction-render.md row).

## 3. Fences RT:864-887, 1341-1409, T:5007-5057 **O**

**Kind per tile** (T:5009-5021): corn field tile, then wine field tile, then `TileLock in [tlFenced, tlDigged]` (house site), else none. Texture per kind and direction (RT:1352-1355):

| Kind | N/S edge | E/W edge |
|---|---|---|
| house site (WIP planks) | 463 | 467 |
| house plan (rope) | 105 | 117 |
| wine | 462 | 466 |
| corn | 461 | 465 |

**Edge rule** (T:5023-5048): `Side` bit is set when the neighbour in that direction is **not** the same kind of field: corn vs corn, wine vs wine, and (fenced or digged) vs (fenced or digged) suppress the edge; everything else (other tile type, other field type, map border) draws it. Bits: N=neighbour (X,Y-1), E=(X-1,Y), W=(X+1,Y), S=(X,Y+1) (T:5044-5047). Note the names are mirrored: "E" is the geometric west neighbour. `UpdateFences` runs for the tile and its four neighbours whenever terrain changes (T:5050-5056). Rendered per tile only when `TileHasToBeRendered` (fog rule); one call per set bit (RT:877-884). Corn and wine tiles of different crops get a fence between them. **O**

**Geometry.** Constants `FO=4`, `VO=-4` (height units, so 0.12 tile); fence is a flat-textured terrain-following quad, not an upright sprite. `dirS` moves to tile (pX,pY+1) and draws its N edge; `dirW` moves to (pX+1,pY) and draws its E-type edge. `w` = sprite pixel width / 40 (tile units; the sprite's width is its thickness).

| Edge | Drawn at | Vertices (x, y) with UV | Heights |
|---|---|---|---|
| N (and S after shift to pY+1) | top edge of tile (pX,pY') | (pX-1-3/40, y1) (u2,v1); (pX-1-3/40, y1-w) (u1,v1); (pX+3/40, y2-w) (u1,v2); (pX+3/40, y2) (u2,v2), with y1 = pY'-1 - (h[pY',pX]+VO)/33.333, y2 = pY'-1 - (h[pY',pX+1]+VO)/33.333 | node heights at the two ends of the edge, lowered by 4 units |
| E-type (geometric west edge of tile (pX,pY)) | left edge | x1 = pX-1+3/40-w, quad [x1, x1+w]; y1 = pY-1 - (h[pY,pX]+FO+VO)/33.333 = top node height exactly; y2 = pY - (h[pY+1,pX]+VO)/33.333 | strip extends outward (west) of the edge |
| W-type (geometric east edge, drawn at tile pX+1 left edge) | right edge of tile | x1 = pX'-1-3/40 where pX'=pX+1, quad [x1, x1+w]; heights from column pX' | strip extends outward (east) of the edge |

- Horizontal fences are 6 px longer than the tile (3 px each end) and extend **upward** on screen by `w`; u is across the strip, v is along the edge (texture rotated vs stored). No cropping. **O**
- Vertical fences: u across x (u1 left, u2 right), v along y from v1 at top; the bottom UV is cropped, not stretched: `v_end = Mix(v2, v1, heightPx/spriteHeight)`, `heightPx = Round(40*(1+(h[pY,pX]-h[pY+1,pX])/33.333)+4)` (RT:1385-1389). Quad corners: (x1,y1) (u1,v1); (x1+w,y1) (u2,v1); (x1+w,y2) (u2,v_end); (x1,y2) (u1,v_end). Fence ends at the lower node height minus 4 units (VO), so a slope shortens or lengthens the used texture. **O**
- VO exists so that a unit standing behind a fence, drawn later over it by Z-sort, does not show visible overlap (RT:1344 comment). **I**

## 4. Pass order and fog RP:308-365

Terrain base (RT:1240-1266) runs first, then (only if the "overlays" layer is on) `RenderFences`, then `RenderPlayerPlans` (field markups first, then house ropes) with depth test off (RP:318-324). After that: debug, background UI, sorted sprites (objects, houses, units), then `RenderFOW` (RP:354), which multiplies the frame by the fog mask (`glBlendFunc(GL_ZERO, GL_SRC_COLOR)`, RT:1072). So in code order both fences and plans are drawn **before** the fog pass and the fog darkens them; the RT:890 comment "render them on top of FOW" contradicts the order, so the claim in economy-construction-render.md that plans are over fog does not hold for RP:354. Plans exist only where the owner placed them, usually in explored terrain, so the difference is small; fences are additionally skipped on tiles that fail `TileHasToBeRendered`, while plans have no such test. **I**

## For the G2-17 implementer

- Quads: all terrain-following on corner heights, in terrain pass after base terrain, before sprites; no new sprite art needed (GUI atlas ids 105/107/108/117/461-467 only).
- Pin with a test: edge rule (T:5044-5047) and house-plan outline edges (HC:893-903); geometry is visual, check in-game.
