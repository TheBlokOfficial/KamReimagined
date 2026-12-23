# Coal around a start: hand-made against generated

Input to the scenes design. Pinned to main `23eca479` (2026-12-23). Script: `screenshots/generator/scripts/ore/coal.py`
(`python -I -B coal.py <generated maps>`; not tracked by git).

**Sample (measured).** 20 hand-made multiplayer maps, 145 starts, picked by catalog grade, few or no prebuilt houses:
Decay, Twin Peaks, A War of Justice, Crystalline Falls, The Last Port, Coastal Expedition, A Clash of Kings, Defending
the Homeland, Ending the Tyranny, Florescence One, Forgotten Lands, Mega Land, Iron&Gold, Nibenay Basin, Rebound, Tale of
Two Lands, Valley of the Equilibrium, Volcano Valley, A Midwinter's Day, Back in the Desert. 12 generated maps, 60
starts: seeds 1-12, three each with 2, 4, 6, 8 players, default teams and size; all accepted.

**Method (assumed where it departs from the game).**

- "Usable" is within 45 walking tiles of the start (the acceptance radius). Every start that reaches a thing uses it;
  no nearest-start attribution. "Shared" amounts give each of the reaching starts an equal part.
- Walking ignores trees, houses and slopes. A mine site is a south-facing ore foot with 12 ore tiles in the digging
  rectangle (house placement not replayed). Usable iron and gold are the ore inside usable sites' rectangles.
- A field is coal tiles at most 3 apart; "big" is 10 tiles or more. Amounts are dig stages (a stone stage gives 3 wares).
- Gap is the number of whole tiles between a coal tile and the nearest tile with a rock corner.

Tables give median [p25-p75], p90 where it matters; all figures in this file are measured unless marked.

## 1. Distance between coal and mines (walking tiles)

| Per start | Hand-made | p90 | Generated | p90 |
|---|---|---|---|---|
| Start to nearest coal | 13 [9-19], range 2-41 | 25 | 11 [9-12], range 8-19 | 14 |
| Start to nearest iron / gold site | 21 / 17 | 35 / 26 | 20 / 21 | 29 / 34 |
| Best iron site to coal | 1 [0-6] | 9 | 8 [4-16] | 22 |
| Best gold site to coal | 2 [0-8] | 18 | 8 [6-18] | 26 |
| Worse of the two metals | 6 [1-10] | 19 | 15 [8-22] | 28 |
| Usable coal tile to nearest iron site: the start's median | 16 | 35 | 33 | 46 |
| Same for gold | 23 | 41 | 36 | 55 |
| Usable coal tile to nearest iron / gold site: the start's p90 (median over starts) | 33 / 37 | | 51 / 52 | |

| Per big field, to the nearest usable site of either metal | Hand-made | p90 | Generated | p90 |
|---|---|---|---|---|
| From the field's nearest tile | 2 [0-7] | 12 | 12 [6-23] | 31 |
| From the field's median tile | 11 [7-16] | 23 | 24 [16-35] | 45 |
| The start's farthest field (nearest tile) | 4 [1-9] | 17 | 23 [14-31] | 42 |

**Proposed limit L:** every field's nearest tile within 12 of an iron or gold site (90 % of hand-made fields; three in
four within 7). Today about half of the generated fields are beyond it.

## 2. Fields

| Per start | Hand-made | Generated |
|---|---|---|
| Big fields usable: 1 / 2 / 3 / 4 or more | 31 / 40 / 17 / 12 % | 0 / 57 / 30 / 13 % |
| Field size, tiles | 218 [133-317], p90 420, max 1824 | 204 [164-248], p90 354, max 467 |
| Field amount | 600 [334-846] | 509 [413-635] |
| Amount per tile, fields of 100 tiles or more | 2.6-2.7 | 2.4-2.6 |
| Largest field's share of the start's coal tiles | 67 % [52-100] | 52 % [41-59] |

A field counts in full for every start that reaches any of it.

**Large field and wide town ground: no link on hand-made maps.** Rank correlation of a start's largest field with its
buildable tiles within 30 walking tiles: -0.05. Of field size with buildable tiles within 24 of the field: 0.10; with
the buildable share of the 8-tile ring round it: -0.17.

| Hand-made field size | Fields | Buildable share of the ring | Buildable tiles within 24 |
|---|---|---|---|
| 40-99 | 36 | 0.70 | 1073 |
| 100-249 | 110 | 0.66 | 976 |
| 250 and more | 91 | 0.62 | 1030 |

So "large field on wide ground" would be a rule of ours (assumed to be wanted), not something these maps show.

## 3. Coal and rock (big fields)

| | Hand-made (238) | Generated (110) |
|---|---|---|
| Smallest gap to any rock: 0 / 1 / 2-3 / 4-6 / more | 81 / 13 / 4 / 1 / 0 % | 0 / 80 / 12 / 6 / 3 % |
| Smallest gap to iron or gold rock: 0 / 1 / 2-3 / 4-6 / more | 81 / 12 / 5 / 1 / 1 % | 0 / 67 / 14 / 8 / 11 % |
| At the foot or side of an ore mountain (ore rock within 3) | 66 % | 60 % |
| In a rock hollow (rock on 9 or more of 16 bearings) | 32 % | 22 % |
| Beside stone only, or rock 4-6 off | 2 % | 15 % |
| Open ground (no rock within 6) | 0.4 % | 3 % |
| Ground in gaps of 1-5 tiles, coal left out: earth / grass / other | 79 / 18 / 3 % | almost all earth |
| Where coal meets rock, the tile's third ground: earth / none / grass | 66 / 33 / 1 % | no contact |
| Side of the coal the rock is on: N / S / W / E | 39 / 31 / 17 / 12 % | 25 / 34 / 23 / 18 % |

On hand-made maps coal usually touches the rock: in one transition tile with earth, or directly. A gap of 2 or more
tiles is rare (6 %). The generator's earth ring keeps every field at least one tile off.

## 4. Amounts per start (calibrates modest / normal / rich)

Hand-made, shared, median [p25-p75]:

| Resource | Tiles | Amount | Generated amount, shared |
|---|---|---|---|
| Coal | 369 [321-439] | 965 [848-1131] | 981 [807-1139] |
| Iron | 82 [58-108] | 300 [232-393] | 290 [284-295] |
| Gold | 83 [62-104] | 300 [240-378] | 308 [295-315] |
| Stone | 93 [75-122] | 405 [347-472] | 345 [345-345] |
| Coal / (gold + 2 x iron) | | 1.09 [0.91-1.29] | 1.12 [0.96-1.37] |

Everything reachable, not divided (hand-made, median): coal 449 tiles / 1154, iron 90 / 316, gold 92 / 332, stone
116 / 470. Starts with no usable site: iron 8 of 145, gold 2 (generated: none).

**Proposed steps** (the hand-made quartiles, rounded; amounts per start):

| Step | Coal | Iron | Gold | Stone | Coal / need |
|---|---|---|---|---|---|
| Modest | 850 | 230 | 240 | 350 | 1.2 |
| Normal | 1000 | 300 | 300 | 400 | 1.1 |
| Rich | 1150 | 390 | 380 | 470 | 1.0 |

The last column follows from the others (need = gold + 2 x iron). Keeping coal / need at 1.1 instead means coal of about
770, 1000 and 1280 (assumed preference: none yet).

## 5. Other numbers the review asked for

**Buildable ground per home**, a proxy: buildable tiles within 45 walking tiles and nearer this start than any other.
It is not the region the acceptance counts, and ignores trees and objects.

| | p10 | Median |
|---|---|---|
| Generated | 3076 | 3610 |
| Hand-made | 1779 | 2423 |

Within 30 walking tiles: generated 2095, hand-made 1616. The acceptance floor is 1300. The review's "200-300 tiles to
spare for added rock" looks too low, but the region itself must be printed by `accept` to settle it.

**Outlines holding both rock and water.** Counted: connected rock with iron or gold, with coal within about 7 tiles.

| | Generated | Hand-made |
|---|---|---|
| Maps where such an outline also meets water | 0 of 12 | 15 of 20 (97 of 506 outlines) |
| Its length, vertices | - | 57 [33-92], p90 203 |
| Part farther than 15 tiles from that coal | - | 0 [0-12], p90 47 |

The threshold of 1 map in 10 is not reached today (0 of 12, a small sample). Bodies of rock that come nearer water would
change this, so count it again after the mountain slice.
