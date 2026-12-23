# Map generator: the composition sketch

Follows [generator-idea.md](generator-idea.md); extends [map-generator.md](map-generator.md) and
[rivers-ridges](../recon/generator-recon/rivers-ridges.md), and replaces the latter's slice 4 (sea and edge mountain
belt). Decided in [ADR-0062](../decisions/0062-generator-composition-sketch.md).

## Goal

Today the plan starts from the homes (`src/mapgen/src/layout.cpp:35-72`, `:219-264`), so nothing composes the map as a
whole. A **sketch** drawn first gives it one dominant feature, scenes with a character of their own, quiet ground and
things that relate to their neighbours. A scene (a **place**) is about 25 tiles across: about 5x5 places on a 128 map,
8x8 on 200, 10x10 on 256. A larger map gets more scenes, not larger ones: places keep their size, while the dominant
element's area is a share of the map. No trace of this division may show.

## Variants

| | A: grid of roles, blended | B: scattered places, neighbour graph | C: large elements grown first, rest filled |
|---|---|---|---|
| Look | grid survives unless warped by half a cell; belts follow rows and diagonals | no axis or period; places differ in size | best big shapes; the rest is filler |
| Variety | high | high | high, but the few elements decide all |
| Conditions of play | homes simple to space | homes searched round the elements | checked late; a blob may leave no room |
| Determinism | trivial | integers, fixed order | integers, growth order matters |
| Simplicity | simplest | a few hundred lines | two mechanisms (growth, then fill) |

**Chosen: B, taking from C that the large element is chosen before the other places get a character.** Runner-up: C.
B meets the no-grid condition by construction and still gives the relations between neighbours that C's filler lacks;
A has to hide the structure it is built on. Scattered points with Voronoi regions and noise for the shapes is a known
way to get irregular large structure ([Red Blob Games, polygon maps](https://www.redblobgames.com/maps/polygon-map-generation/),
[2022 tutorial](https://www.redblobgames.com/x/2022-voronoi-maps-tutorial/)). Here the cells are never drawn: they only
carry values that are blended.

## Data

Integers only; positions in `Point` (1/16 tile). A `Pass::Sketch` salt, so other passes keep their draws.

- **Sketch**: map width and height, place spacing, the places, neighbour links, the element, warp strength.
- **Place**: centre; town, with its player, or none; two values 0..255: `stone` (how much rock rises) and `rough` (hills
  and scarps); whether the element covers it.
- **Link**: two places whose areas touch.
- **Element**: kind; its places (an area, or an ordered way from source to end); a spine of points; width in tiles.
- **Lookup**: `character(vertex)` blends the places near the warped vertex, weights falling off with distance.

"High rocky land", "calm meadow" and "wild hills" are not types: they are what the values look like. No pass branches on
the kind of the dominant element, only on whether it is an area or a line, so no table of cases grows.

## Order of choosing

The sketch is drawn once per attempt, before the home candidates. The dominant kind is kept for the first five attempts,
like the character (`src/mapgen/src/generate.cpp:18-24`), or retries would favour the easy kinds.

1. **Character of the map**: today's values plus an amount each for sea, mountains and river, any of which may be none.
2. **Places**: points thrown at random, one kept when it is far enough from those kept (spacing drawn, 22..30 tiles).
   Not a jittered grid, which keeps its period. The rectangle thrown into is one spacing larger than the map, so places
   do not crowd along the rim; those outside only carry values. Then links from touching areas.
3. **Dominant element**, one of those with the largest amounts: a sea, lake, massif, edge belt, crossing belt or river.
   Its size comes from `edge^2 / players`, so towns have room before they are sought. A sea grows from an edge or corner,
   a lake or massif from any place, a belt or river as a way over links.
4. **Towns**: see below.
5. **The other places**: values spread from the element over links, fading with each step, plus each place's own draw.

Relations are rules on values and links, never on pairs of named types:

- Neighbours agree: values spread, so foothills stand beside mountains.
- A place may stay calm beside a wild one.
- A town has low stone on its own ground. A stone neighbour above it on the screen, where a mine foot faces down, is a
  preference the seed may ignore; otherwise every town repeats one arrangement.
- A river's way goes away from stone and, where it falls, down the screen. It starts in high rock or at the edge and
  ends in a sea, lake, swamp, streams or another river; the edge is only ever a source.

## Homes, 1v1 to 12 players

Place centres are too coarse a choice: in a simulation of the placement rules alone, they met the 50-tile spacing in
under one draw in ten at 8 players on 200, against nearly all when any point may be a home
([review](reviews/generator-sketch-review.md)).

- Candidates are vertices in steps of 4 tiles, far enough from the edge and outside the element's area.
- Towns are picked one by one, each drawn among the candidates at 92 % or more of the largest distance from those
  picked (not always the farthest, so two players do not always face corner to corner). The places within a town's reach
  become town ground.
- Teams are grouped by nearness: from the outermost home the nearest free ones are added, teams staying equal. Fields
  are seeded from free places.
- The hard check stays `minHomeSpacing` (50 tiles, `assets_src/mapgen/generator.json:10`).
- A home may stand anywhere, the middle of the map included: homes always along the edges and corners make dull maps.
  A map whose homes leave the outer ring has a distinct character of its own that carries this arrangement.
- Homes leave the outer ring only once the **Exposure** and **Solitude** measures (map-generator section 3) exist, so
  they are built with the towns: they reject a home open to enemies all round, or alone among them.
- At 10-12 players the dominant element may be small or missing: at 12 (recommended edge 245) there are about 90 places
  and a home takes 3 to 4, so up to about half are town ground (estimate).

## How the sketch gets onto the map

Rock and water otherwise stand only on borders between regions, so the element has to shape the partition itself.

- **Areas** (sea, lake, massif, edge belt): vertices the partition cannot enter. `rasterise` stamps them into
  `masks.barrier` before `keepOpen`; borders and openings are clipped to them. Relief and deposits then see them.
- **Lines** (crossing belt, river): the partition cannot step across the spine, and the fields on its two sides are
  different regions. The border on the spine carries the element: its material is given, it is closed whatever the
  relation of its sides, with wide openings between allies. Only the chains draw it, never a raster of the sketch:
  `chooseChains` takes such borders as the main chain, and without one its own choice stands. The spine runs straight
  for the length of a crossing.

| Pass or slice | Reads |
|---|---|
| Layout | towns as homes, free places as field seeds, areas and lines as above |
| Borders, openings | `stone` picks a stretch's material, `rough` bends it |
| Sea and edge mountains (rivers-ridges 4) | **replaces its separate draw**: a sea or belt touching an edge gives side, extent and depth; its raster, clipping and room rules stay |
| Passes, valleys (rivers-ridges 6, 7) | a pass where a way must cross a belt; a valley at a calm place ringed by stone places |
| Relief | `rough` and `stone` set local amplitude; calm places stay level. The base stays level: no large terraces |
| Ground, groves | dirt and woods follow `rough` and `stone` |
| Deposit scenes | a home's coal gets a scene chosen by the seed and fitted to the neighbours, such as the foot of ore rock towards the highest-stone neighbour, or a meadow framed by groves; mine massifs and stone lean on the same side |

The sketch proposes and the plan disposes: conditions of play win. The report counts elements asked for and built, so a
sketch that is regularly ignored is seen.

## Variety

"Mountains above, sea below" must be one outcome among many. The dominant kind comes from the amounts; a sea may take
any side or a corner; a belt may lie on an edge or cross the map at any drawn angle; the element need not lie in the
middle, though a massif may stand there. Only a river with a waterfall is tied to the screen. Over 500 seeds the report
gives the share per dominant kind, its position and direction. Mountains on one side facing the sea on the other appear
on at most about a quarter of maps: a report line checks it, never a quota on draws.

## No visible grid

By construction:

1. No lattice: places are thrown with a minimum distance, not placed on cells; spacing is drawn per seed.
2. Sizes differ by the scatter, and linked places of similar values merge into one larger scene.
3. Lookups are warped by noise (up to about 0.4 of the spacing), and values blend: no line where a place ends.
4. The element spans several places; its spine is bent between the points.
5. Nothing is put at a place's centre; scenes are placed by what surrounds them.
6. **Noise is a grid too**: `core::ValueNoise` uses a square lattice from the origin with a fixed cell
   (`src/core/include/kr/core/value_noise.hpp:12-42`), and the passes use it with cells 4 to 44. One helper beside
   `Context::noise` (`src/mapgen/src/work.hpp:50-58`) samples every field through a seeded offset and an integer rotation
   (3-4-5), a different turn per channel, plus the warp for cells of 13 and more. The offset alone would leave the
   lattice axis-aligned within each map. Not observed on a picture.

**Grid test**, on the rock, water, woods and dirt masks of the sketch and of finished maps, at least 300 seeds per map
size: for every period from 4 to a quarter of the measured window and both axes, fold the density (middle of the map,
slow trend removed) onto the period. Compare the largest deviation with the same maps each shifted by a random offset;
fail above the 99th percentile. A deliberate square-grid sketch must fail, since a test that cannot fail it proves
nothing. A pass shows no lattice fixed to the map, not that none is visible: the contact sheet is the judge.

## In the tool

The headless tool draws a third picture beside the plan and the finished map: each vertex coloured by the blended values
(grey stone, brown rough), the element's area or spine, towns in player colours, place centres as small dots. Contact
sheets show sketch and map side by side. An editor view of the sketch is not designed here.

## Rectangular maps

New code takes width and height from the start. The rest of the generator is square (`Plan::size`, `VertexMask` and
`Context::size`: `src/mapgen/include/kr/mapgen/plan.hpp:80`, `:90-97`, `src/mapgen/src/work.hpp:25-37`) and is converted in status row 11.6m, after
slice 1. The map document already has both (`src/content/include/kr/content/kr_map.hpp:78-79`).

## Slices

Lines read / written are estimates; each ends with a picture and leaves `main` green.

| # | Slice | R / W | On the picture | Needs |
|---|---|---|---|---|
| 1 | Places, `stone` and `rough`, lookup; relief, ground, groves read it; noise helper; tool picture; grid test with control | 900 / 500 | Calm and wild country | none |
| 2 | One dominant area blocked in the partition; free town search, teams by nearness, Exposure and Solitude | 900 / 500 (may split) | A dominant feature, homes round it | 1 |
| 3 | Belt and river spines as forced borders, handed to the chains | 800 / 350 | The sketched river or ridge | 2; rivers-ridges 1, 3, 5 |
| 4 | Coal scenes: at the foot of rock, in a meadow framed by groves | 700 / 250 | Coal composed with its surroundings | 2 |
| 5 | Rectangular maps through plan, masks, passes, tool (row 11.6m) | 900 / 500 (may split) | Wide and tall maps | 1 |

The first version has one element per map and no secondary elements or showpiece.

Slice 2 as built differs in four places. The element is stamped into `masks.barrier` after `rasterise`, outside what
is kept open. It is water or rock, grown from a stretch of the outline or a bent line inside, and it is missing when
it would take under 4 % of the map (mostly from 11 players). Exposure and Solitude are judged on the homes alone, by
straight lines: a home needs three of sixteen directions in a row with no near enemy (the element shelters), and the
nearest ally may be at most a quarter farther than the nearest enemy, with no enemy nearer the way than its ends.
Values do not yet spread from the element over links; a rocky one only raises the places beside it.

## Risks

- Blending averages everything into sameness: the very scatter to be cured. Falloff must be narrow, the element strong.
- Regions and barriers from the plan may smear the sketch: the built/asked count and the pictures show it.
- The grid test may also react to the wanted NW-SE grain or home spacing.
- Slices 1 to 3 change every map for a given seed.
