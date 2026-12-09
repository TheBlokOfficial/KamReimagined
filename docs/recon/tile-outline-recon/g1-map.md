# G1 mapping: tile selection outline as one mitred ring

Slice G1 (docs/status.md:54): the cyan tile gizmo is drawn from thick lines, one quad per edge. On uneven terrain
the edges stick past each other or meet at odd angles. Target (owner-approved): one closed ring per shape with mitred
corners (offset along the angle bisector), following terrain height, same thickness as now.

Scope: the cyan `OkQuad` outline (`drawTileOutlines`). The 1 px hover outline (`drawHighlight` part 0) is editor-only
and is not touched.

## 1. What is drawn where (today)

**Who asks for the outline.** The build cursor produces `CursorMark`s for the hovered tile only. The cyan outline is
drawn for the `OkQuad` marks:

- `src/game/src/build_cursor.cpp:64-86`: house mode gives one mark per footprint tile from `checkHousePlan` (Outline
  to OkQuad); erase gives one mark on the hovered tile; road, field and wine give one mark on the hovered tile
  (`canPlanField`). Drags are not accumulated here: a road or field drag shows one cyan tile at a time.
- `src/game/src/match_screen.cpp:722-727`: the marks come from the single hover tile (`m_input.hover()`).
- `src/game/src/game_session.cpp:159-165`: `m_quadTiles` collects the `OkQuad` tile positions, then
  `m_terrainRenderer.drawTileOutlines(camera, map.size, m_quadTiles, {0,1,1,1})`.
- `src/game/src/game_session.hpp:238`: `std::vector<sim::TilePos> m_quadTiles;` (reused every frame).

**Which tiles of a house plan are cyan.** `src/sim/src/build_query.cpp:131-196` (`checkHousePlan`): each footprint
tile that is inside the inset and passes the ground check gets `Outline`, or `Entrance` if its plan tile is the
entrance (`build_query.cpp:194-197`, `failedMark` at 174-178). An entrance tile therefore draws a sprite (GUI 481), not
a cyan outline. Failing tiles and lock neighbours get `Block` (sprite, `build_cursor.cpp`, `game_session.cpp:286-300`).
So the cyan set is the footprint without the entrance tile, plus any passing tile of an invalid plan. Multi-tile
footprints are per-tile quads today: an inner edge is drawn twice (once by each tile), and there is no shape perimeter.

**Per-tile draw (the thick outline).** `src/render/src/terrain_renderer.cpp:537-571`:

```
glProgramUniform1i(program, at.part, 2);
...
glProgramUniform1f(program, at.lineWidth, 2.0F * camera.texelScale());   // line 554
...
for (const sim::TilePos tile : tiles) {
    ...
    glProgramUniform2i(program, at.tile, tile.x, tile.y);
    glDrawArrays(GL_TRIANGLES, 0, 24);                                    // line 566
}
```

Blending is on (`GL_SRC_ALPHA`, `GL_ONE_MINUS_SRC_ALPHA`, lines 557-558). Lines 553-554 record that the width mirrors
Remake's `Zoom * 2`.

**The shader that makes the edges.** `src/render/src/terrain_shaders.hpp:337-372` (part 2, comments at 337-338, 362-363):

- 4 edges x 6 vertices; each edge is expanded as a screen-space quad from `from - along*half` to `to + along*half`
  (line 371), then `vCover = ±(half+1)` (line 372).
- `half_ = uLineWidth*0.5`, `reach = half_ + 1.0` (lines 369-370): the ends overhang by a half width along the edge
  direction, not along the bisector. Adjacent edges overlap in a square at each corner; on uneven terrain the two
  overhangs point in different directions, which gives the stuck-out and odd-angle joins the owner reported.
- Fragment, `terrain_shaders.hpp:397`: `cover = clamp(uLineWidth*0.5 + 0.5 - abs(vCover), 0, 1)`, a 1 px soft edge.
- Corners: `cornerScreen` (`terrain_shaders.hpp:347-350`): `texel = vertex*kTileTexels - (0, height*kTexelsPerHeight)`,
  `screen = uOrigin + texel*uTexelScale`. The heights are the GL texture uploaded by `uploadHeights`
  (`terrain_renderer.cpp:249-258`) from `view.heights`, the same data the CPU has.

**Other highlights (not in G1).** `drawHighlight` (`terrain_renderer.cpp:503-535`): part 0 is a 1 px `GL_LINE_LOOP` on
the hovered tile and part 1 a diamond. Both are drawn only in the terrain editor (`match_screen.cpp:719`, `:729`).
`drawDashedLine` (`terrain_renderer.cpp:573-596`) is unrelated.

**Public contract to change.** `src/render/include/kr/render/terrain_renderer.hpp:143-146` (`drawTileOutlines`, "one
outline per tile"), and the `HighlightLocations` struct at `terrain_renderer.cpp:167-177` (`lineWidth`, `part`).

## 2. Remake r16397 observable look (Observable unless marked)

Reference: `D:\Projekty\kam_remake_ref`, read only.

- **Each footprint tile is its own cyan square.** `src/render/KM_RenderPool.pas:1461-1476`
  (`RenderWireHousePlan`): for each mark with `TC_OUTLINE` it calls `RenderWireTile(fMarksList[I], icCyan)`. Other
  marks are sprites. There is no shape perimeter, so the inner grid is visible in Remake. (Observable.)
- **A tile square is a `GL_LINE_LOOP` through the terrain heights.** `src/render/KM_RenderAux.pas:690-705`
  (`RenderWireTile`): corners `(X-1,Y-1)`, `(X,Y-1)`, `(X,Y)`, `(X-1,Y)`, each lifted by its own `RenderHeight /
  CELL_HEIGHT_DIV`. (Observable: the outline follows the terrain.)
- **Thickness.** `src/render/KM_RenderPool.pas:272-277` (`SetDefaultRenderParams`): `glLineWidth(Zoom * 2)` and
  `GL_LINE_SMOOTH`. Our `2 * texelScale` (`terrain_renderer.cpp:553-554`) matches. (Observable.)
- **Road, field, wine, erase: one cyan tile per cursor cell.** `src/render/KM_RenderPool.pas:1660-1693` and
  `:1694`. There is no drag shape in the cursor. (Observable: matches our one-tile marks.)
- **House highlight: one loop per house.** `src/render/KM_RenderPool.pas:1407-1432` (`RenderHouseOutline`): one
  `GL_LINE_LOOP` over the house's `Outline` list, lifted by the terrain. It is used for the entity highlight at
  `KM_RenderPool.pas:386`. This is the only perimeter-style outline in Remake. (Observable, a different feature from the
  plan.)
- **Internal:** Remake uses `GL_LINE_LOOP` per tile. Our quads are a core-profile stand-in for wide lines
  (`terrain_shaders.hpp:362`). Both are Internal.
- **Changelog.** A grep of `D:\Projekty\kam_remake_ref\Changelog.txt` for outline, wire, cursor, house plan and
  highlight found no entry that changes the tile outline after r16397 (the entries found, e.g. lines 1685, 1955, 1991,
  are about other things). Not a full read.

**Consequence.** Remake draws the plan as a grid of squares. Keeping one outline per tile would keep the look exactly,
but the owner asked for the outer perimeter. The owner must decide the inner edges (section 7).

## 3. Proposed geometry

**Pure function, no GL.** New module code in `src/render/` (`tile_outline.hpp/.cpp`):

- Input: the set of tiles (deduplicated, sorted, on the map), a callable `corner(vertexX, vertexY) -> {x, y}` giving the
  screen point of a map vertex (the caller supplies `origin + texel*texelScale` with the same heights as
  `cornerScreen`), the half width `h` in pixels, and a bool `innerEdges` (section 7).
- Output: a triangle list `std::vector<OutlineVertex{x, y, distance}>` (`GL_TRIANGLES`), `distance` the signed pixel
  distance from the edge centre line, `±(h+1)`, which keeps the existing fragment soft edge.

**Algorithm.**

1. **Boundary edges.** For each tile `(x,y)` take its four edges in clockwise order. An edge is on the boundary when the
   neighbour across it is not in the set. Orient each boundary edge so the shape is on one fixed side. Inner edges
   (both tiles in the set) are dropped, or kept once when `innerEdges` is set (owned by one tile, not by both).
2. **Loops.** Chain boundary edges head-to-tail into closed loops. At a pinch vertex (two tiles touch diagonally, four
   boundary edges meet) choose a fixed turn rule, e.g. always turn right, so the result is deterministic. A shape with a
   hole gives two or more loops.
3. **Mitre per vertex.** For loop vertex `P_i` with incoming unit direction `d0` and outgoing `d1`, normals `n0`, `n1`
   (`(-dy, dx)`). Mitre vector `m = (n0 + n1) / (1 + dot(n0, n1))` (the bisector scaled so both offset lines meet).
   Points `P_i ± m*(h+1)`. In screen space this uses the projected corners, so uneven terrain gives the right angle.
   Apply a miter limit (e.g. 4h, otherwise bevel) to avoid spikes on near-degenerate screen angles.
4. **Triangles.** For each segment `i -> i+1`: quad with corners `P_i + m_i*(h+1)`, `P_{i+1} + m_{i+1}*(h+1)`,
   `P_{i+1} - m_{i+1}*(h+1)`, `P_i - m_i*(h+1)`, as two triangles. Adjacent quads share exact edges at the mitre
   points, so there are no overlaps at corners and no gaps. Distances are `+(h+1)` on the outer side and `-(h+1)` on the
   inner side.
5. **Inner edges (if kept).** Each drawn once as a segment from its start to its end. The ends stop on the boundary
   vertex (a T-junction), inside the outer stroke. No mitre needed there.

**Why this cannot overlap.** The quads are cut at the shared mitre points, so the only double coverage is the 1 px
soft fringe. The current code double-draws every inner edge and the corner squares.

**Cost.** Up to 16 tiles for a house (4x4 plan, `build_query.hpp:70`) and one tile for a drag step. Per frame CPU work is
trivial, and no hashed containers are needed (sorted vectors).

## 4. Critical test

One test file: `tests/render/tile_outline_test.cpp`, Catch2, registered in `tests/CMakeLists.txt` (next to
`render/tile_overlays_test.cpp:169`). Geometry only, no GL, no scenario (a render helper):

- **Loop topology.** For a single tile: one loop of 4 vertices. For an L-shape: one loop of 6. For a ring (3x3 minus
  centre): two loops, the outer of 8 and the hole of 4. A diagonal pinch: a single chain split by the fixed turn rule,
  deterministic across runs.
- **Each boundary edge used exactly once.** Sum of the segment quads' outer edges equals the perimeter; no two quads
  overlap in area (sum of quad areas equals the area of the mitred ring, within rounding).
- **Mitre position.** On uneven corners (heights 0,3,0,0 on a tile), each mitre point is the intersection of the two
  offset lines of its adjacent edges (checked numerically to 1e-4 px).

This test is worth writing because the join and loop bugs appear only on some shapes and would hurt later; pixel
appearance is not tested (CLAUDE.md, Tests).

## 5. Files to read and write

Read (line counts from the current tree):

| File | Lines | Why |
|---|---|---|
| `src/render/src/terrain_shaders.hpp` | 321-400 (80) | part 2 shader to replace |
| `src/render/src/terrain_renderer.cpp` | 165-180 (16), 249-258 (10), 335-349 (15), 384-410 (25), 503-571 (70) | uniforms, heights upload, draw |
| `src/render/include/kr/render/terrain_renderer.hpp` | 128-153 (26) | public API |
| `src/game/src/game_session.cpp` | 145-169 (25) | caller |
| `src/game/src/game_session.hpp` | 236-240 (5) | `m_quadTiles` |
| `src/sim` terrain view header (`TerrainView`, `heights`) | ~40 | CPU heights for the caller |
| `tests/render/tile_overlays_test.cpp` | first ~40 | Catch2 style |
| `tests/CMakeLists.txt`, `src/render/CMakeLists.txt` | ~20 each | registration |

Read total: **~430 lines** (Remake references in section 2 already read, no need to re-read).

Write:

| File | Lines | Change |
|---|---|---|
| `src/render/include/kr/render/tile_outline.hpp` (new) | ~70 | pure API, contract comments |
| `src/render/src/tile_outline.cpp` (new) | ~180 | sections 3.1-3.5 |
| `tests/render/tile_outline_test.cpp` (new) | ~110 | section 4 |
| `src/render/src/terrain_shaders.hpp` | 321-400 edit, ~60 | part 2 becomes pass-through of the CPU mesh |
| `src/render/src/terrain_renderer.cpp` | 167-180, 537-571 edit, ~80 | VBO of the mesh, one draw call |
| `src/render/include/kr/render/terrain_renderer.hpp` | 139-146 edit, ~10 | `drawTileOutlines` takes the shape |
| `src/game/src/game_session.cpp` | 159-165 edit, ~12 | build the shape, call once |
| `src/game/src/game_session.hpp` | 238 edit, 1 | type of `m_quadTiles` if changed |
| `src/render/CMakeLists.txt`, `tests/CMakeLists.txt` | 1 line each | registration |

Write total: **~530 lines** (new ~360, edits ~170).

## 6. Size and split

Total read/write = **430 / 530 lines**, about 960 in all. Fit: 150k - 88k fixed - 40k build leaves about 22k for
lines. 960 lines of C++ at 15-20 tokens per line is 14-19k, too close to the limit for one agent.

**Recommendation: split into two slices along the pure-function seam.**

- **G1a** (sonnet): `tile_outline.hpp/.cpp` and its test, not wired into any caller, so `main` stays green. Read ~80,
  write ~360 (about 480 lines, fits).
- **G1b** (sonnet, after G1a): the shader and VBO wiring, `terrain_renderer.*`, `terrain_shaders.hpp`, `game_session.*`.
  Read ~350, write ~170 (about 520 lines, fits).

## 7. Owner decisions (before G1b)

1. **Inner edges.** (a) Perimeter only: the grid of squares disappears on multi-tile plans, a visible change from
   Remake (`KM_RenderPool.pas:1471-1473`). (b) Keep inner edges, each drawn once, no overlaps: the look matches Remake
   apart from the joins. **Recommendation: (b)**, because the brief asks to keep what the player sees apart from the
   joins; (a) can follow if the owner wants a cleaner plan.
2. **Miter limit.** Recommend 4h (SVG default); near-degenerate screen angles fall back to bevel. Owner to confirm if the
   look must stay sharp on steep terrain.
3. **Editor hover outline** (`drawHighlight` part 0, 1 px): not in G1. Owner to say if it should follow.

Status: research only, no code changed. Build and tests not run.
