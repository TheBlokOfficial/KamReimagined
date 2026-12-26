# Groves on hand-made maps: ten places, three samples

Objects and ground read from `.map` files of KaM Remake r16397 (410 maps loaded) through a throwaway dump of the
project's map loader. Ten places chosen by eye and rough filters: a sample, not a rule. A **clump** is trees at most
3 tiles apart (Chebyshev), 8 or more of them; its **area** is the tiles round its trees, gaps closed. Bands by depth
from the area's edge: **rim** 1-2 tiles, **half** 3-4, **core** 5 and more. Densities are trees per tile.

Pictures: `screenshots/generator/grove/hand-<id>.png` (our editor's light, zoom 0.74, about 34 x 24 tiles; the clump
sits a few tiles left of the middle), `sample-a.png`, `sample-b.png`, `sample-c.png`, `sheet.png`. Git-ignored.

## Places

| id | map | tile | character, as seen |
|----|-----|------|--------------------|
| g1 | MapsMP/Shores in Flames | 95,48 | small loose broadleaf clump on grass inside a ring of rock |
| g2 | The Adventurer's Journey | 109,178 | large broadleaf wood on grass, a town cut into it |
| g3 | On the way | 54,118 | conifer belt on grass below rock and water |
| g4 | TSK 15 | 57,82 | open conifer wood on grass |
| g5 | A new Beginning | 96,42 | narrow cypress belts, tight |
| g6 | MapsMP/Ambushed | 93,37 | large conifer wood on dirt (troops stand in it) |
| g7 | MapsMP/Center Castle Looting | 70,12 | pine belt on dirt by rock, young and dead trees |
| g8 | same map | 81,104 | walkable forest with a grass lane |
| g9 | MapsMP/Paradise Island | 163,189 | open broadleaf grove with cypresses, between rocks |
| g10 | MapsMP/Forgotten Lands | 145,104 | mixed woods round a rock and a dirt track |

## Measured

n = trees; l:w from the area's spread; solid = area / convex hull (1 = round or square, 0.5 = deeply lobed); side =
share of trees with a tree on an edge neighbour, diag = on a corner neighbour; young = age 1-2.

| id | n | box | l:w | solid | all | rim / half / core | nearest | side / diag | main look | young |
|----|---|-----|-----|-------|-----|-------------------|---------|-------------|-----------|-------|
| g1 | 19 | 17x13 | 2.0 | 0.70 | .18 | .19 / .16 / - | 1.6 | .11 / .58 | broadleaf 90% | 0 |
| g2 | 131 | 46x33 | 2.0 | 0.63 | .19 | .17 / .13 / .25 | 1.8 | .11 / .42 | broadleaf 100% | 0 |
| g3 | 30 | 28x20 | 3.0 | 0.59 | .17 | .19 / .11 / - | 2.0 | .13 / .13 | conifer 100% | 0 |
| g4 | 75 | 46x21 | 2.4 | 0.76 | .14 | .18 / .07 / .15 | 2.3 | .00 / .11 | conifer 100% | 0 |
| g5 | 23 | 11x18 | 3.1 | 0.71 | .30 | .31 / .27 / - | 1.3 | .35 / .83 | cypress 100% | 0 |
| g6 | 176 | 55x43 | 2.0 | 0.72 | .17 | .17 / .12 / .20 | 1.9 | .18 / .41 | conifer 99% | 0 |
| g7 | 70 | 20x24 | 2.2 | 0.63 | .32 | .28 / .40 / .40 | 1.2 | .83 / .74 | conifer 65% | .49 |
| g8 | 65 | 19x28 | 1.5 | 0.75 | .22 | .20 / .26 / .21 | 1.4 | .55 / .54 | conifer 70% | .34 |
| g9 | 20 | 18x13 | 1.8 | 0.76 | .15 | .15 / .15 / - | 2.4 | .00 / .00 | broadleaf 85% | 0 |
| g10 | 46 | 33x29 | 1.6 | 0.51 | .16 | .19 / .11 / .04 | 1.9 | .11 / .41 | broadleaf 64% | 0 |

| id | ground under the trees | in the area besides trees | beside | height vs. around |
|----|------------------------|---------------------------|--------|-------------------|
| g1 | grass, pale grass | 2 stumps | pebbles, stumps | +5 |
| g2 | grass, moss | 26 mushrooms, 15 stumps, 12 small objects | stumps, mushrooms | +4 |
| g3 | grass | almost nothing | dry bushes | 0 |
| g4 | grass | almost nothing | pebbles | 0 |
| g5 | grass | small objects | pebbles, stumps | +11 |
| g6 | grass-dirt 54%, dirt 24%, grass 20% | stumps, pebbles, mushrooms | same | +5 |
| g7 | dirt 55%, grass 36% | 26 stumps, pebbles, dead trees | pebbles, dead trees | -12 |
| g8 | dirt 54%, grass 42% | 46 stumps, 37 flowers, 35 dead trees | stumps, mushrooms | +27 |
| g9 | dirt 47%, pale grass 45% | 4 stumps | little | +2 |
| g10 | grass 41%, grass-dirt 32% | 33 stumps | stumps, pebbles, flowers | +1 |

## All clumps (5592 on 410 maps; campaign copies counted again)

| trees | clumps | l:w median | density median (p10-p90) | nearest | side / diag median | one look (90%+) | one species (90%+) |
|-------|--------|------------|--------------------------|---------|--------------------|-----------------|--------------------|
| 8-19 | 4069 | 1.75 | .16 (.13-.21) | 2.1 | .00 / .20 | 73% | 11% |
| 20-59 | 1406 | 1.8 | .16 (.12-.20) | 2.1 | .04 / .23 | 70% | 3% |
| 60-199 | 110 | 1.8 | .16 (.13-.22) | 1.9 | .14 / .35 | 56% | 1% |
| 200+ | 7 | 2.0 | .19 (.15-.20) | 1.7 | .29 / .46 | 0 of 7 | 0 |

## What they have in common

Certainty: **high** = all clumps or all ten places agree; **medium** = most; **low** = a few places.

- **High.** Trees are thin on the ground: about one tile in six, nearest neighbour 2 tiles. A wood reads as dense
  from crown overlap, not from filled tiles.
- **High.** Outlines are long and lobed: median l:w 1.8, solidity 0.7; round clumps are rare.
- **High.** A clump has one *look* (broadleaf, conifer, cypress, pale) but mixes 2-5 species of that look. A single
  species is rare, except cypress belts.
- **Medium.** Density does not fall evenly from core to rim: medians are rim .17-.18, half .09-.13, core .13-.20.
  The middle is patchy; thick rows and gaps matter more than a radial gradient. (Band widths are our choice.)
- **Medium.** Young trees are absent (89% of small clumps have none); where present (g7, g8) they are spread over the
  whole clump, not the rim.
- **Medium.** Hand-made maps do stand trees side by side (side .14-.55 in the middle half of large clumps, .83 in the
  g7 belt). Our editor's tree brush and woodcutter planting refuse any neighbouring tree, so density tops out near .25.
- **Medium.** Stumps (in 89% of 20-59 clumps), mushrooms (72%) and pebbles lie in and beside woods; bushes are rare.
  Dead trees belong to woods on dirt.
- **Low.** Ground is often left as it was (g1, g3-g5); darker grass-dirt or dirt under a wood (g6-g9) makes it read as
  forest floor. Height has no rule (-12 to +27 against the surroundings).
- **Low.** Lanes (g8, one place): a winding strip of lighter grass, about 3-5 tiles, through dirt. Seen; the tree
  density on grass and dirt there is not clearly different (.15 and .11).
- **Low.** Loose single trees are few near a clump (median under 1 per 100 tiles within 6 tiles).

## Samples

Meadow of seed 1, 4 players, 141 x 141, round tile 80,80. Trees are placed by our editor's tree brush, so every one
obeys the standing rules (0 refused). Outline = overlapping ellipses warped by two noises (6 and 2.6 tiles).

| sample | shape | trees | density by depth (chance per tile tried) | species | ground and extras |
|--------|-------|-------|-------------------------------------------|---------|-------------------|
| A dense wood | 3 lobes, main 24 x 16 | 69 | core 1.0, half .45, rim .22, loose .025; patchy +-50% | 4 spruces in patches, 4% others | grass-dirt under the core, 9 mushrooms, 7 stumps, 6 pebbles, 3 young |
| B walkable | one lobe, 30 x 20 | 68 | inner .95, rim .3, loose .02 | 3 broadleaves, 7% others | winding lane about 5 wide and two glades (radius 3-3.6), grass-dirt patches under trees, 14 flowers, 10 stumps |
| C clumps | four: radii 8x5, 6.5x4, 3.6x3, 3x2 | 50 | inner .85, edge .4 | each clump one look | 3 cypresses between, 7 loose trees, stumps, mushrooms, pebbles; meadow ground |

A chance of 1.0 still gives at most about .2 trees per tile, because no tree may touch another.

## What still looks wrong

- All: our meadow is brighter and more yellow than the ground under most hand woods, with strong diagonal folds.
- A: even grain in the middle; the floor patch has a soft, shapeless edge and does not reach the rim.
- B: the lane reads as a gap between two woods more than as a path; trees gather in short vertical chains.
- C: the clumps look set down on the meadow: nothing on the ground joins them; the two small ones are thin.
- No sample stands by rock, water or a road, where most hand groves get their shape.

## Second samples

`screenshots/generator/grove2/`: `a2.png`, `b2.png`, `c2.png`, `sheet.png`. Floor first, then trees; all from
`N(w)`, value noise in [-1,1] on a lattice of spacing w tiles hashed from seed, layer and point. No tree is hand-placed.

1. **Floor depth** `f` (tiles, >0 inside). Frame at the grove centre, turned by an angle; point warped by 3.5 N(8).
   Union of three ellipses, depth `(1-d)*sqrt(ab)`: main 0.8a x 0.9b; two lobes (0.48a x 0.62b, 0.5a x 0.6b) at
   u = +-0.55a, v = +-0.45b, opposite sides. Add 2 N(3.2) + 1.3 N(1.6). (a,b): A 17,11; B 18,13; C 18,10.
2. **Ground**, per vertex, later rules win; tone noises read at a point warped by 1.8 N(3). Grass-dirt where f>0;
   dirt where f>1.5 and N(4.5)+0.45 N(1.8) > 0.08; moss where N(3)+0.4 N(1.4) > 0.62; grass glade where
   N(4)+0.45 N(1.5) > 0.66 (B: 0.95); grass where f<2 and N(2.2) > 0.25. Flecks of grass-dirt where -3.5<f<=0 and N(2)>0.42.
3. **Wood** `d = f(without the ragged terms) - m + s N(5)`: m, s = 2.4, 2.4 (A), 1.8, 2.2 (B).
4. **Bunches**: one centre per 4.6-tile cell, anywhere in it; a tile takes the nearest (point warped by 1.2 N(3.5)).
   Tight / loose / empty shares: A .70/.22/.08, B .55/.35/.10. Chance per tile: tight 1.0 within 2.8 of the centre,
   else .4; loose .3; empty .03; x0.6 where d<=1.5. Outside the wood .012 while f>-3.
5. **Tree rules**, tiles tried in hashed order: no tree on the 8 neighbours; no third tree at an even spacing in
   line (step up to 3), which removes the chains.
6. **Species**: 6% guest; of the rest 70% the bunch's own of the clump's 3-4, else any of those.
7. **Lane (B)**: `l = |v - 3.6 sin(u/4.2 + phase) - 1.2 N(6)|`. No tree where l<1.6, but l<0.6 where N(4) along u > 0.35
   (crowns close over). For l<3.8 chance at least .35; empty bunches within 5 become loose. Ground, on l+0.5 N(2):
   grass below 1.6, patchy to 2.2, then no grass or moss to 5, dirt patches 2.2-4.5.
8. **Clumps (C)**, in the floor frame at (u/a, v/b) = (-.45,.15), (.22,-.55), (.45,.45), radius 7.5, 5, 3.3; depth
   `r - hypot(du/1.25, dv) + 2.2 N(3.5)`. The two larger: bunches with tight .6 / .7, loose .3, chance .3 below depth
   1.2. Smallest: 1.0 above depth 0.8, else .4. Loose trees .012 while -3<f<4, 40% cypress.
9. **Objects**, in hashed order: stumps 12-18, mushrooms 10-14 (both gathered by N(3)), pebbles 9-10 at the edge,
   bushes 2-3; flowers along the lane. Stumps and bushes keep off the trees' neighbours.

Trees: 54, 79, 51. Picked by eye: the angles, the three clump places, and B's seed (one of six; in the others tried
the lane reads more as a gap). A generator would need a check or a retry there.

**Still wrong:** A is thinner and patchier than TSK 15, with bright bays in the floor's edge. B's lane shows as a bend
of bright grass, not a path, and B is nearer dense than open. C's small clump reads as a tail of the large one. The
floor is more even in tone than on hand maps, and our meadow is brighter; rock, water and roads are still absent.

## Uncertain

- Ten places picked by eye and filters; l:w and solidity depend on the 3-tile clump rule and the area's closing.
- Clearings could not be measured: the closed area swallows none, and a wider closing was not tried. Lane width is
  read from one picture.
- Campaign folders repeat multiplayer maps, so the all-clump counts weigh some maps twice.
- How side-by-side trees affect walking and woodcutting was not tested.
