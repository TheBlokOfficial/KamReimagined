# Map generator: the composition sketch

Follows [generator-idea.md](generator-idea.md); extends [map-generator.md](map-generator.md) and
[rivers-ridges](../recon/generator-recon/rivers-ridges.md). Proposal, not yet accepted.

## Goal

Today the plan starts from the homes (`src/mapgen/src/layout.cpp:35-72`, `:219-264`), so nothing composes the map as a
whole. A **sketch** drawn first gives it one dominant feature, scenes with a character of their own, quiet ground and
things that relate to their neighbours. A scene (a **place**) is about 25 tiles across: about 5x5 places on a 128 map,
8x8 on 200, 10x10 on 256. No trace of this division may show on the map.

## Variants

| | A: grid of roles, blended | B: scattered places, neighbour graph | C: large elements grown first, rest filled |
|---|---|---|---|
| Look | grid survives unless warped by half a cell; belts follow rows and diagonals | no axis or period; places differ in size | best big shapes; the rest is filler |
| Variety | high | high | high, but the few elements decide all |
| Conditions of play | homes simple to space | homes chosen among places, spacing checked | checked late; a blob may leave no room |
| Determinism | trivial | integers, fixed order | integers, growth order matters |
| Simplicity | simplest | a few hundred lines | two mechanisms (growth, then fill) |
| Rectangular maps | rows and columns follow the shape | scatter in any rectangle | any rectangle |

**Recommendation: B, taking from C that the large elements are chosen before the other places get a character.**
**Runner-up: C.** Deciding reason: B meets the no-grid condition by construction and still gives the relations between
neighbours that C's filler lacks. A has to hide the structure it is built on.

Scattered points with Voronoi regions, then noise for the shapes, is a known way to get irregular large structure
([Red Blob Games, polygon maps](https://www.redblobgames.com/maps/polygon-map-generation/),
[2022 tutorial](https://www.redblobgames.com/x/2022-voronoi-maps-tutorial/)). Here the cells are never drawn: they
only carry values that are blended.

## Data

Integers only; positions in `Point` (1/16 tile). New `Pass::Sketch` salt, so other passes keep their draws.

- **Sketch**: map width and height, place spacing, the places, neighbour links, the elements, warp strength.
- **Place**: centre; size weight; **task** (none, town with its player, showpiece); **character**, four values 0..255:
  `stone` (how much rock rises), `water`, `rough` (hills and scarps), `wood`; the element it belongs to, if any.
- **Link**: two places whose areas touch.
- **Element**: kind (sea, mountain belt, massif, lake, river); its places (an area, or an ordered way from source to
  end); a spine of points; width in tiles; whether it is the dominant one.
- **Lookup**: `character(vertex)` blends the places near the warped vertex, weights falling off with distance and size.

"High rocky land", "sea", "calm meadow" and "wild hills" are not types: they are what the four values look like (high
stone; high water in a sea; all low; high rough). This keeps a table of cases out.

## Order of choosing

1. **Character of the map**: today's values plus an amount each for sea, mountains and river, any of which may be none.
2. **Places**: points thrown at random into the rectangle, one kept when it is far enough from those kept (the spacing
   is drawn, 22..30 tiles). Not a jittered grid, which keeps its period. Then links from touching areas.
3. **Dominant element**: one of those with the largest amounts, grown over linked places. A sea grows from an edge or
   corner, a lake or massif from any place, a belt or river as a way over links.
4. **Towns**: see below.
5. **Secondary elements**, at most two, smaller, kept off town ground. A river starts at a stone place or the edge and
   ends in water or the edge, preferring ways that pass between teams; how it may end is rivers-ridges section 4.
6. **The other places**: values spread from the elements over links, fading with each step, plus each place's own draw.
7. **Showpiece**: one place with no other task, where neighbours differ most (water beside stone), not beside a town.

Relations, as rules on values and links, never on pairs of named types:

- Neighbours agree: values spread, so foothills stand beside mountains and wet meadow beside water.
- Calm has room: a place may stay calm beside a wild one; at least one group of calm places is kept besides the towns.
- A town has low stone and water on its own ground and a stone neighbour, preferably above it on the screen, where a
  mine foot faces down.
- A river's way goes away from stone and, where it falls, down the screen.
- One dominant: other elements are capped at a fraction of its size.

## Homes, 1v1 to 12 players

- Candidates are places far enough from the edge and outside water and mountain elements.
- Towns are picked one by one, each drawn among the candidates farthest from those picked (not always the farthest, so
  two players do not always face corner to corner). Teams are assigned by the order around the towns' middle point, so
  allies stand next to each other. This replaces the square outline of today.
- The hard check stays `minHomeSpacing` (50 tiles, `assets_src/mapgen/generator.json:10`). If it fails, shrink the
  dominant element, then drop it, then reject the sketch.
- At 12 players (recommended edge 245) there are about 90 places and a home takes 3 to 4, so up to about half are town
  ground (estimate). The dominant element shrinks by itself there.
- Play itself is still judged by the plan's measures (map-generator section 3) and by acceptance.

## What later passes read

| Pass or slice | Reads |
|---|---|
| Layout | town places as homes. The Dijkstra partition stays, seeded from places; step cost is raised across element spines, so fronts meet along them |
| Borders, openings | stone against water picks a stretch's material; `rough` bends it |
| Chains (rivers-ridges 3) | borders near a river or belt spine are cheaper, so the main chain follows the sketch |
| Sea and edge mountains (rivers-ridges 4) | **replaces its separate draw**: sea and belt elements touching an edge give side, extent and depth; its raster, clipping and room rules stay |
| Passes, valleys (rivers-ridges 6, 7) | a pass where a way must cross a belt; a valley at a calm place ringed by stone places |
| Relief | `rough` and `stone` set local amplitude; calm places stay level. The base stays level: no large terraces |
| Ground, groves | dirt under rough and stone, sand near water, woods by `wood` |
| Deposit scenes | a home's coal shelf faces its highest-stone neighbour: raised dirt closed by a half ring of ore rock; mine massifs and stone lean on the same side |
| Showpiece | stays empty until a component offers to fill it |

The sketch proposes and the plan disposes: conditions of play win. The report counts elements asked for and built, so
a sketch that is regularly ignored is seen.

## Variety

"Mountains above, sea below" must be one outcome among many. Which element dominates comes from the amounts; a sea may
take any side, a corner or be an inner lake; a belt may lie on an edge or cross the map at any drawn angle; a massif may
stand in the middle. Only a river with a waterfall is tied to the screen. Over 500 seeds the report gives the share per
dominant kind, its position and direction; the slope composition should stay under about a quarter (proposed).

## No visible grid

By construction:

1. No lattice: places are thrown with a minimum distance, not placed on cells; spacing is drawn per seed.
2. Sizes differ (size weight), and linked places of similar character merge into one larger scene.
3. Lookups are warped by noise (up to about 0.4 of the spacing), and values blend: no line where a place ends.
4. Large elements span several places; their spines are bent between the points.
5. Nothing is put at a place's centre; scenes are placed by what surrounds them.
6. **Noise is a grid too**: `core::ValueNoise` uses a square lattice from the origin with a fixed cell
   (`src/core/include/kr/core/value_noise.hpp:12-42`), and the passes use it with cells 4 to 44. Each field used by
   the sketch and by terrain passes gets a seeded offset, and warping bends the lattice. Not observed on a picture.

Measured on the rock and water masks, both of the sketch and of finished maps, at least 300 seeds:

- **Fixed grid**: for every period 8..64 and both axes, fold the density (middle of the map, slow trend removed) onto
  the period. Compare the largest deviation with the same maps each shifted by a random offset; fail above the 99th
  percentile.
- **Grid that moves with the seed** (folding cannot see it): autocorrelation of each map's mask, lag divided by that
  map's spacing, averaged. A grid leaves bumps at 1 and 2 along its axes.
- **Controls**: a deliberate square-grid sketch must fail both tests, and uniformly random places set the pass level.
  A test that cannot fail the first proves nothing.
- Contact sheet by eye, as the idea demands.

## In the tool

The headless tool draws a third picture beside the plan and the finished map: each vertex coloured by the blended
character (grey stone, blue water, brown rough, dark green wood), elements as thick spines, towns in player colours,
the showpiece marked, centres as small dots. Contact sheets show sketch and map side by side.

Later the editor could show the sketch and let the user set places by hand; not designed here.

## Rectangular maps

The sketch takes width and height from the start. The rest of the generator is square (`Plan::size`, `VertexMask` and
`Context::size`: `plan.hpp:80`, `:90-97`, `work.hpp:25-37`), so rectangles are a slice of their own. Whether the map
document and editor already take any rectangle was not checked.

## Slices

Lines read / written are estimates; each ends with a picture and leaves `main` green.

| # | Slice | R / W | On the picture | Needs |
|---|---|---|---|---|
| 1 | Places, links, four values, blended lookup, tool picture, both grid tests with controls; map unchanged | 800 / 500 | The sketch beside today's map | none |
| 2 | Relief, ground, groves read the lookup; noise offsets | 800 / 350 | Wild and calm areas | 1 |
| 3 | Towns from places replace the outline; partition seeded and weighted by the sketch | 900 / 450 | Homes follow the composition | 1 |
| 4 | Elements: dominant and secondary, sea, belt, massif, lake, rasterised | 900 / 500 | A dominant feature | 3, rivers-ridges 2 |
| 5 | River element guides the chains | 800 / 250 | The sketched river on the map | 4, rivers-ridges 1 |
| 6 | Deposit scenes and showpiece place | 800 / 350 | Coal shelf in a half ring | 3 |
| 7 | Rectangular maps through plan, masks, passes, tool | 900 / 500 (may split) | Wide and tall maps | 1-4 |

Slice 1 is independent of the chains work except for the tool file. Rivers-ridges slice 4 should wait for slice 4 here.

## Risks

- Blending averages everything into sameness: the very scatter to be cured. Falloff must be narrow, elements strong.
- Two masters: regions and barriers from the plan may smear the sketch. Mitigation: the built/asked count, pictures.
- Town ground plus a dominant element may not fit on small or crowded maps; the shrink-and-drop steps cover it.
- The grid tests may also react to the wanted NW-SE grain or home spacing; the control with random places calibrates.
- Slices 2 to 4 change every map for a given seed.

## Open for the owner

1. Is the scene size fixed in tiles, so a larger map has more scenes (recommended), or the count fixed?
2. Must every map have a dominant feature (recommended: yes, though it may be modest), and is a quarter a fair ceiling
   for mountains-to-sea?
3. May homes stand away from the outer ring when the play measures pass (recommended: yes; 16 of 18 studied hand-made
   maps keep them outside, `../research/kam-remake/map-composition.md:66`)?
