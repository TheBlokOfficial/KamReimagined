# Rivers on hand-made maps

Read from `.map`/`.dat` of KaM Remake r16397 by throwaway script. Counts and numbers: the 172 distinct multiplayer
(`MapsMP`) maps, 342 rivers on 113 of them. Lengths and widths are in tiles. Certainty: **high** = counted over all of
them, robust to the rules; **medium** = depends on the detection rules or on a majority; **low** = seen in a few places.

## Rule for "river"

Water is the vertex kinds water, fast water and grassy water. **Lake or sea**: water covered by a disk of radius 8
lying wholly in water, so wider than about 17. The rest is cut into connected pieces, pieces facing each other across a
gap of up to 22 are joined (bridges and land gaps), and the longest skeleton path is the course. A **river** has a course
of 40+ and at least 6 times its mean width. A **long river** is at least 0.6 of the map's side. Ditches in rock count as
rivers; many short ones are decoration (medium). Width = water vertices on a ray square to the course.

## How many, how big

| | value | certainty |
|---|---|---|
| maps with 0 / 1 / 2 / 3+ rivers | 58 / 31 / 28 / 55 | medium |
| maps with 0 / 1 / 2+ long rivers | 123 / 41 / 8 | medium |
| water, share of the map (p10/50/90, all maps) | 1 / 6 / 22 % | high |
| river water on maps with a river | 1 / 4 / 9 % of the map, 41 % of their water | medium |
| longest river / map side | p25 .34, median .54, p75 .81, p90 1.06 | medium |
| course width, median per river | p25 3.5, median 5, p75 6.5, p90 8.5 (long rivers 4 / 5 / 7) | medium |
| along one river: narrow (p10) / wide (p90) | medians 2.5 / 9; narrowest 1.5, widest about 14 | medium |
| width variation along a river (stdev / mean) | median .45 | high |

Ends (all / long rivers): map edge 32 / 44 %, mountain rock 31 / 22 %, another water 14 / 11 %, lake or sea 12 / 15 %,
on bare land 11 / 8 %. Edge to edge is the pair of ends for 13 % of all, 20 % of long rivers. A tenth have a side branch
(a third of long ones). 94 rivers have waterfall tiles in them. **A river rarely just stops in a meadow** (medium).
Mountains are within 12 tiles of most of the course (median 91 % of samples): hand rivers run along rock (medium).

## Course

- Winding, length / straight distance: median 1.2, p75 1.4, p90 1.7; long rivers 1.36, p90 2.6 (medium).
- Bends: half a wave every 22 tiles (p25 14, p75 33), swing 3.6 tiles either side (p90 7) (medium).
- Heading change per 8 tiles: median 16 degrees, p90 49; the sharpest turn of a river is 50 (median), 88 (p90).
- Width against bends: ratio bent/straight median 1.1 (wider 118 rivers, narrower 63 of 276). Weak (low).
- Position: nearest point to the map's centre, as a share of the half size: median .53, long rivers .38 (medium).

## Edges

- At the water: grass 47 %, dirt 16 %, gold/iron mount rock 15 %, coast sand 7 %, ice 6 %. Where a kind starts at the
  water it runs median 3-4 tiles back. **No sand beach as a rule** (high for the kinds; strip width medium).
- The rim is tile art, not a kind: grass over grassy water (tiles 120-122), grass over water with pebbles (123, 125,
  126) and dirt over water (105-107) make up over half of the bank tiles (high).
- Shoreline: from one tile to the next the bank stays put 66 %, moves 1 vertex 24 %, 2+ 8 %; mean offset from a
  7-tile running mean .63 (p90 1.2). Ragged, not noisy (medium).
- Water plants: objects 62, 60, 61 stand on water and rim tiles, about 10 objects per 100 such tiles (all kinds);
  pebbles and dry bushes (195, 196) and object 5 on the bank within 3 tiles, about 12 per 100. That 60-62 look like
  reeds is from the pictures (low for the names).
- Small grass or rock patches inside the water are usual: 96 % of rivers have one of 4+ vertices, about 4 of 30+ per
  100 tiles. Mostly the speckle of shallows, seldom a true island (low).

## Relief

Heights are file units (0..100).

- Water is not level: a river's water vertices span 18 between p10 and p90 (median river), neighbours differ by 3; the
  level at the bank moves 36 from one end to the other (median) (high). Median water height 13.
- The bank rises above the water's edge by 5 at 1 tile, 14 at 2, 16 at 3, 17 at 4, then flat to 12 tiles (long rivers
  the same). So **the ground sinks to the river over about 3 tiles, a drop of about 16**; p10 rivers have 4-6 (medium).
- Tiles fully in water: 192 67 %, 196 9 %, grassy 122 4 % and 48 4 %, 208 3 %, grassy-water mix 114, 115, 119 6 %.
  Moving-water 209/244 are under 1 %. All water tiles animate in the Remake.
- Flow direction of 208/209: every rotation occurs on courses of both axes; no rule found that the art follows the
  course. 209 leans to rotations 1 and 3 on west-east reaches. Not established (low).

## Crossings

A crossing is a straight walkable line over the course by the Remake's tile flags; 22 doubtful hits of 314 are left out
below. Diagonal or bent wades can be missed (medium-low on counts).

| kind | count | share | what it is |
|---|---|---|---|
| shallows | 170 | 58 % | tiles 120-122, green water that **units walk through** |
| land gap | 81 | 28 % | the water is interrupted: grass, dirt, sand, ice |
| stone bridge | 35 | 12 % | see [bridges.md](bridges.md) |
| wooden deck (tiles 221/222) | 6 | 2 % | |

- Per river 0 / 1 / 2 / 3+: 172 / 93 / 50 / 27; about 1.05 per 100 tiles of course (long rivers the same, 23 of 61
  with none found). Spacing median 26 (p25 18, p75 36); first crossing about a third of the way from an end.
- Walkable stretch along the river: median 8 (shallows 12, gap 8, bridge 7); p90 30.
- The river at a crossing is narrower: .88 of its median width (long .79). Bridges stand 25 above the bank level,
  gaps 7, shallows 1. Bridges lie on cobble; shallows and gaps have no pavement.
- Only way: closing one crossing parts two starts that were connected on 3 maps (No Escape, Northern Islands I, The
  Maze). Closing every found crossing parts any pair on 7 of 113 maps. Elsewhere players go round a river end, or
  through a wade the detector missed. **A river makes a border, seldom a wall** (medium-low).

## In play

- Straight line between two starts crosses a river an odd number of times for 27 % of pairs, 11 % of nearest
  neighbours. No hand map read has alliances in its script, so "between teams" could not be measured.
- Start to the nearest long river: p10 15, median 48, p90 110; within 15 tiles for 10 % of starts.
- Start to any water: median 17 (p10 8, p90 35), so fishing water is near; water within 30 of a start is 3 % of the
  ground (p90 14 %).
- Ground lost: a long river takes median 4 % of the map (p90 9 %), plus about 3 tiles of slope on each side.

## Seen closely

Editor pictures in `screenshots/generator/river/` (git-ignored; `sheet.png` has six): Complication in Simplicity (r1a-c,
winding through shallows, falls with two bridges), Tale of Two Lands (r2), Riverlands (r3), Blood River (r4: straight
canal, square causeway-bridges with towers, arena style), Petra (r5), Ending the Tyranny (r6), Defending the Homeland
(r7), Border Rivers (r8), Europe (r9), A Clash of Kings (r10, road along a shallow river), Drastic Measures (r11), Cold
Steel Mountains (r12, snow and ice), Pirate Bond (r13, wooden decks), A New Dawn (r14), Unknown Danger (r15).

What makes them look right (judgement): deep water and green shallows alternate in irregular patches; the rim breaks
into specks and plants; the valley is a soft 3-tile slope lit on one side; rock, woods or a dirt patch interrupt the
bank; a river enters and leaves through rock, falls or the edge. Blood River, ruled and even, looks like a canal.

## Against the earlier notes

- [rivers-ridges.md](rivers-ridges.md) §2, "there is no walkable shallow water; a ford is land": on hand maps the
  commonest crossing is walkable shallow water, tiles 120-122 (flagged walkable in the Remake). In our sim a tile
  without a saved look is judged by its corner kinds, under which 121 and 122 are closed; a map's saved tile base uses
  the tile's own flags. So a generator needs the saved look, as for bridges (read from code, not run).
- Same note, §3 start values: main river 7..11 wide is above the hand median of 5 (p90 8.5).
- [bridges.md](bridges.md) stands for stone bridges; they are only one crossing in eight here.

## Not measured

Team relations (no alliances in the scripts); crossings in the game itself (no walk test); flow direction of animated
water; names of the bank objects; shallows' exact vertex pattern; `Maps` and `Campaigns` (read, not analysed: 113 of
182 have a river).
