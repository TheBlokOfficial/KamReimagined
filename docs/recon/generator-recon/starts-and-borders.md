# Starts and borders on hand-made maps

Read from `.map`/`.dat`/`.txt` of KaM Remake r16397 `MapsMP` by throwaway scripts. Distances in tiles. Spreads are
p10/p25/p50/p75/p90 unless said. Certainty: **high** = counted over all, robust to the rules; **medium** = depends on a
detection rule or a chosen line; **low** = judgement or few cases. Pictures: `screenshots/generator/starts/`.

## Which maps

Rule: every location a person can take has a storehouse, and no location (AI included) has any house besides
storehouse, school, inn, barracks or watchtower. **95 of 215 pass; 90 are measured** (one old-format `.map` unreadable,
four same-terrain same-start variants dropped). Players: 2 (6 maps), 3 (1), 4 (12), 6 (15), 8 (43), 10 (2), 12 (11).
Two are co-op maps (Castle Defenders, Invasion) and stay in. Median map side 207.

**Stated teams.** The `.dat` alliances are all "enemy" except on the two co-op maps. A description states a set-up on
13 maps: 11 by location (or "left vs right"), 2 only as a team size. Two more are stated by a dropped or variant copy.

## Method (medium)

- Walkable = Remake's rules: tile flag, slope limit 25, blocking objects from `mapelem.dat`. Shallows are walkable.
- **Near neighbours**: two starts with no third start inside the circle on their segment, at most 3 times the
  nearest-start distance apart.
- **Border line**: the cheapest fence to build between the two, inside the middle band (|distance to A - to B| <= 0.35 of
  their distance) and outside third players' nearer ground. Blocked ground is nearly free, so the line follows rivers
  and ridges; open tiles on it are the **ways**. Openings parted by under 5 closed tiles count as one way. Width = chord
  across the opening at its narrowest. It is the best line a defender could hold, so open share is a floor.
- Checked on pictures. It goes to the map edge through ground nobody uses, which counts as open too.
- Band 0.2 / 0.35 / 0.5 gives, for enemy borders: ways median 2/2/2 (stable), width median 12/10/9, open share
  .51/.37/.31. **Widths and open share are soft by about a third.**

## Starts (high)

Nearest other start:

| players | tiles | share of side (p25/50/75) | second nearest (share, p50) | smallest/largest nearest in a map (p50) |
|---|---|---|---|---|
| 2-3 | 45/56/107/150/173 | .62/.82/.82 | .81 | 1.00 |
| 4 | 14/45/70/96/109 | .26/.40/.58 | .69 | .95 |
| 6 | 41/48/61/70/96 | .24/.33/.38 | .55 | .61 |
| 8 | 33/42/50/65/79 | .19/.24/.28 | .36 | .68 |
| 10-12 | 39/45/51/59/66 | .18/.20/.23 | .27 | .59 |

- To the map edge: 13/18/24/32/50 tiles, share .06/.08/**.11**/.14/.21. To the centre: share .31/.37/**.43**/.48/.53.
  Almost nobody starts in the middle or in the outer 5 %.
- **Layout is roughly regular, seldom exact.** Best mirror or turn symmetry, mean miss as share of side: "regular"
  (<= .03), "near" (<= .07), else "loose".

| players | regular / near / loose | median miss | random starts, median | ring (radius spread < 12 %) | grid |
|---|---|---|---|---|---|
| 4 | 10/1/1 | .016 | .064 | 10 of 12 | 7 |
| 6 | 5/9/1 | .041 | .083 | 8 of 15 | 3 |
| 8 | 18/23/2 | .040 | .090 | 12 of 43 | 8 |
| 10-12 | 3/5/5 | .058 | .087 | 0 of 13 | 1 |

Turn and mirror are about equally common. Authors stray by about 4 % of the side (8 tiles) from a regular figure.

## Teams

19 maps judged by eye from distances and barriers (13 sure, 6 unsure), 11 from the description: 30 maps with teams.
Five of the stated ones were also looked at; the eye was not blind to distance.

- Sure: Canyon, Mighty Kingdom, Warfare in the Wilderness, Valley of the Equilibrium, Blood River, Petra, Europe, Tale of
  Two Lands, Ending the Tyranny, Twin Peaks, Cursed Ravine, W12, Death Swamps. Unsure: Border Rivers, Wilderness,
  Riverlands, Defending the Homeland, Golden Cliffs, Nomad.
- **Allies sit together.** Nearest ally 40/44/**56**/73/96, nearest enemy 89/106/**130**/152/164. Enemy/ally
  1.0/1.6/**2.2**/3.1/3.7. Nearest start is an ally for 92 % (93 % on stated maps alone, so not only my bias) (high).

| | ally borders (191, 30 maps) | enemy borders (85, 26 maps) |
|---|---|---|
| start to start, median | 63 | 122 |
| main barrier: rock-slope / water / mixed / none | 76 / 17 / 3 / 4 % | 52 / 39 / 2 / 7 % |
| share of closed line that is water / rock | 27 / 66 % | 40 / 50 % |
| borders with >= 10 % water | 55 % | 64 % (band 0.2: 48 %, so weak) |

Rivers divide enemies more often than allies (medium). Rock is still the commonest closer. Woods close almost nothing
(1 % of the line): trees hardly block walking.

## Openness

| | all near (781) | enemy (85) | ally (191) |
|---|---|---|---|
| ways: 1 / 2 / 3 / 4+ (%) | 23/29/25/21 | **36/32/18/12** | 12/22/34/31 |
| way width p10/25/50/75/90 | 2/5/10/17/27 | 2/5/**10**/17/26 | 3/5/9/15/24 |
| total open width, p25/50/75 | 18/30/45 | 12/25/36 | 23/33/47 |
| open share p10/25/50/75/90 | .14/.27/.41/.56/.71 | .14/.23/**.37**/.55/.71 | .18/.28/.39/.49/.64 |
| closed stretch between ways p25/50/75 | 8/12/18 | 10/14/22 | 8/12/18 |
| middle to middle of ways p25/50/75 | 18/24/33 | 20/**27**/35 | 18/23/31 |
| defender's walk, way to next way, p25/50/75 | 17/23/33 | 18/**27**/39 | 17/23/32 |

- By players (all near borders): ways median 2-3 and width 9-11 at every count. Hand maps do not change the border
  with the player count, only the distance (high for ways).
- Walk start to start / straight: 1.03/1.05/**1.08**/1.10/1.22 (enemies). Maps are not mazes (high).
- Start to a way on its border: 0.5-0.9 of the start distance (p25-p75 all), enemies about .65.
- Walk between neighbouring ways on the inner side equals the straight line (ratio p50 1.0, p75 1.15): the defender's
  side is rarely cut up. 1.5 and more is the tail.
- Line ends on the map edge for 29 % (enemy) to 38 % of ends; the rest run into a third player's ground.
- Between "1 way" and "wide" there is no single style: 7 % of enemy borders are over 80 % open, a third have one way.

## Land nearer than anyone else (high)

Smallest share / largest within a map (p25/50/75): 2-3 players .84/.93/.98; 4 .71/.78/.85; 6 .58/.63/.74; 8 .35/.40/.53;
10-12 .29/.31/.37. Coefficient of variation median .01/.10/.16/.28/.39. Tiles per start median 4000-5700, about the same
from 4 players up. Equal land is normal only in small games; large maps leave some players far more (ground is not
value: resources were not weighed).

## Five balanced, four extremes (judgement, low-medium)

Balanced = 2-4 ways per enemy border, widest about 20 or less, a quarter to a third open, fair land.

| map | enemy borders | why |
|---|---|---|
| Forgotten Lands (4) | 4 ways, widest 15, open .31, land .91 | several narrow gates, stated teams |
| Riverlands (6, unsure) | 3, 8, .35, .78 | river and ridges, gates spread along the line |
| Wilderness (4, unsure) | 3.5, 15, .29, .71 | rock bands with regular gaps |
| Golden Cliffs (6, unsure) | 2.5, 12, .23, .57 | river with a few crossings |
| Defending the Homeland (6, unsure) | 3, 21, .37, .69 | water border, one broad gate and small ones |

Deadlock: **Border Rivers** (1 way of 10, open .14) and **Blood River** (1 way of 13, open .20 on every enemy border).
Wide open: **Nomad** (widest 30, open .70, loose barriers) and **Across the Desert** (29, .60; teams not judged).

## Targets for the generator (my proposal from the owner's description, not a measurement)

| per enemy border | target | hand maps (p25/50/75) | firmness |
|---|---|---|---|
| ways | 3 (2-4), never 1 | 1/2/3 | medium |
| width of a way | 6-14, one may reach 20 | 5/10/17 | low-medium |
| total open width | 25-35 | 12/25/36 | low-medium |
| open share of the line | .25-.35 | .23/.37/.55 | low |
| between middles of ways | 22-35, closed stretch >= 10 | 20/27/35 | medium |
| defender's walk between ways | <= 1.2 x straight | ratio .9/1.0/1.15 | medium |

Starts: enemy at least twice as far as the nearest ally; about .1 of the side from the edge or more; a turn or mirror
figure disturbed by about 4 % of the side. These rest on measurement and are firmer than the border targets.

## Not measured

How the borders play (no games run, no AI routes); fog and sight distance; resources and building room; whether a way
is a bridge, a shallow or a land gap; forest as a sight screen; second lines of defence and ways round through a third
player's land; team verdicts on 60 maps (their borders are only in the "all near" column).
