# Statistics of the hand-made maps

Measured on the maps of KaM Remake r16397 to calibrate the map generator ([editor-generator.md](../../design/editor-generator.md),
"Generator"). Generated maps are judged by the same measures.

## How to run

Build the target `map_stats`, then `map_stats [--data <dir>] [--json <file>] [<kamDir>]` (about a minute, see
[tools/README.md](../../../tools/README.md)). The summary goes to stdout; the JSON (about 1 MB, not committed) has every
map, the 30 x 30 adjacency tables and the height histograms. The measures are pure functions of a loaded terrain and
start tiles (`kr::map_stats::measureMap`, `tools/map_stats/`), so a generator test can call them.

All 412 maps loaded. Groups: **mp_build** (142 maps of `MapsMP/` with economy), **mp_fight** (74, `SET_TACTIC`),
**single** (48 of `Maps/`), **campaign** (148 of `Campaigns/`). Heights are in map editor units (0..~100), distances in
walked tiles (eight-way, diagonal 1.4).

## Definitions

- A start is the location's storehouse, else its camera point, first house or first unit.
- Buildable: the tile alone takes a house (roadable ground, house slope limit, no lasting object). The free margin
  around houses is not counted, so real room for a town is smaller.
- Forest patch: trees at most two tiles apart. Deposit patch: eight-connected tiles of one resource.
- Spread: (max - min) / median between the starts of one map, in percent.

## Terrain

| | mp_build | mp_fight | single | campaign |
|---|---|---|---|---|
| map edge, tiles (median) | 191 | 89 | 143 | 127 |
| players (median) | 8 | 6 | 7 | 6 |
| walkable % of tiles | 76.5 | 66.6 | 63.6 | 68.9 |
| buildable % of tiles | 65.8 | 52.0 | 55.0 | 58.4 |
| water % of tiles | 7.0 | 18.6 | 16.5 | 12.9 |
| trees % of tiles | 1.4 | 1.4 | 1.3 | 1.4 |
| height step between neighbour vertices, median / p90 / p99 | 4/14/42 | 4/14/38 | 3/13/43 | 4/15/42 |
| height of land at water, median / p90 | 23/48 | 24/54 | 22/45 | 11/41 |
| height step at a shore, median / p90 / p99 | 5/16/40 | 4/13/24 | 6/15/28 | 3/12/29 |
| neighbour vertex pairs mixing kinds % | 22 | 18 | 17 | 20 |

Vertex kinds of mp_build, percent: Grass 24.5, Dirt 16.8, Custom 12.1, GrassDirt 5.6, GoldMount 4.2, Water 3.9, Iron
3.8, Stone 2.4, CoastSand 2.4, Coal 2.3, Abyss 2.2, SnowOnDirt 2.1.

Height step within one kind (mp_build, median / p90 / p99): Grass, Dirt, CoastSand, GrassDirt 4/11/18-20; Swamp 3/10/18;
Water 2/8/15; Coal 4/15/47; Iron 3/16/48; Stone, GoldMount, IronMount 14-15/37-38/66-67.

## Transitions

The most common neighbours of a kind (mp_build, percent of its pairs with another kind; the rest includes Custom):

| kind | neighbours |
|---|---|
| Grass, Dirt, GrassDirt | mostly each other; GrassDirt: Dirt 50, Grass 41 |
| Water | Grass 25, Dirt 25, CoastSand 10 |
| CoastSand | Grass 31, Dirt 17, Water 8 |
| Sand | GrassSand3 49, CoastSand 20 |
| Swamp | Grass 94 |
| Coal | Dirt 62 |
| Stone | Grass 34, Dirt 20 |
| GoldMount | Grass 24, Dirt 23, Gold 10 |
| IronMount | Dirt 26, Grass 20, Iron 16 |
| Snow | SnowOnDirt 69, DeepSnow 13 |
| SnowOnDirt | SnowOnGrass 26, Snow 24, Dirt 20 |

## Forests

The median patch is one or two trees; 10 % of patches have 7 or more (mp_build). There, 83 % of trees stand in a patch
of two or more, 35 % in patches of ten or more (other groups 67-86 % and 24-29 %). A map is strewn with single trees and
small groves, with few large forests.

## Deposits and starts (mp_build)

| | stone | coal | iron | gold |
|---|---|---|---|---|
| patch size, tiles, median (p90) | 39 (99) | 170 (352) | 43 (94) | 40 (88) |
| patches per player, median | 1.5 | 1.7 | 1.5 | 1.6 |
| tiles per player, median (p10-p90) | 86 (11-168) | 327 (90-498) | 77 (23-146) | 82 (29-136) |
| walk from start, median (p10-p90) | 9 (5-99) | 13 (4-38) | 20 (10-50) | 16 (8-48) |
| spread of that walk, median % | 98 | 117 | 95 | 92 |
| starts that cannot walk to it (of 1096) | 91 | 62 | 88 | 50 |

| around a start, mp_build | median (p10-p90) | spread, median % (p90) |
|---|---|---|
| buildable tiles within 20 | 873 (619-1006) | 24 (79) |
| buildable tiles within 40 | 2485 (1640-3326) | 34 (93) |
| buildable tiles within 60 | 4328 (2761-6414) | 45 (108) |
| walk to water | 25 (12-62) | |
| walk to the nearest other start | 57 (22-98) | 56 (157) |

Campaign and single maps are far less even (buildable area spread 70-90 %, deposits 2-4 times farther); 5 of the 1096
mp_build starts cannot walk to any other start.

## What this means for the generator

- Calibrate on mp_build. Its targets: about 75 % walkable, 65 % buildable, little water (7 %), 1.5 % trees, edge about
  190 tiles for 8 players, 2500 buildable tiles within 40 of a start.
- Order of deposits by distance: stone (about 10), coal and gold (13-16), iron (20). Coal needs about four times the
  tiles of each ore.
- Hand-made maps are uneven in walking distances to deposits (spread near 100 %). A generator should demand much less;
  a buildable-area spread under 20-30 % within 40 tiles is already at the better end of hand-made maps.
- Heights: keep neighbour steps mostly at or under 14 on buildable ground; only mountain kinds go steep (p90 near 38).
  Water lies at any height (median 18, p90 40), and the shore steps by about 5, so water is not a sea level.
- Transitions: Grass, Dirt and GrassDirt form the core; snow, sand and ore mountains are chains with few exits. Use the
  JSON adjacency table as the allowed graph, dropping rare pairs.

## Caveats

- Custom vertices (about 10 % of mp_build, 2 % of pairs with Grass) are hand-painted tiles with no kind. A generator
  must not learn them as a terrain; they also dilute every share and transition above.
- 317 kind pairs occur, most of them rare hand-made seams, so the raw graph needs a threshold.
- MapsMP holds maps of very different quality and purpose (scenario-like and asymmetric ones included); medians and
  spreads are not a fairness standard on their own.
- Terrain is measured at mission start: mission roads and flattening are in, house footprints do not block walking or
  building. Trees are the choppable species only, so decorative trees are not counted.
- A deposit is "reached" at a tile next to it; whether a mine or quarry fits there is not checked. Iron and gold in the
  table are the ore on the ground, not mine sites.
- Waterfalls are not measured.
