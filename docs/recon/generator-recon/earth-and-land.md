# Bare earth and the land between towns: what hand-made maps do

Measured 2026-12-24 on 206 hand-made maps of the meadow (113) and meadow-and-earth (93) groups of
[map-character.md](map-character.md), and 10 generated maps (seeds 1-10, 2-8 players, 128-224). The generator binary
was a local release build of 2026-12-24 11:13 that lays no small objects. Sheet: `screenshots/generator/earth-handmade.png`.

Terms: **earth** = grass-dirt, dirt, cobble and gravel vertices (sections 1-2: the first two only); **soft** ground =
not water, rock or coal. Figures are medians over maps or outlines unless said otherwise. A rock mass with gold or iron
rock kinds is a **mountain**; one of the stone kind alone is a **stone deposit**.

## 1. Earth is a main ground or a road

A **road** = a band of earth or sand 2-13 tiles wide, 32+ long and 4+ widths long, with other soft ground on both
sides for half its length or more. **Main** = earth inside a 12x12-tile square at least 90 % earth or sand.

| Hand-made | All | Meadow | Meadow-and-earth |
|---|---|---|---|
| Maps with a road | 71 % | 73 % | 69 % |
| All earth: in roads / in main ground / rest | 16 / 34 / 50 % | 23 / 19 / 58 % | 10 / 46 / 44 % |
| Road networks that are mostly sand | 21 % | 15 % | 29 % |

- The rest: coal halos 11 % of all earth, ragged edges of main ground 4 %, small patches, short bands and areas under
  300 vertices 35 %. So half of the earth is clearly one of the two; the detector misses wide, short and forked pieces
  (with width capped at 8 it finds roads on 58 % of maps and half the earth in them).
- Ours: 2 % of earth passes as road (2-3 wide, under 50 long: frays), 16 % is main ground, 82 % is neither.

| Roads | Hand |
|---|---|
| Networks on a map that has any: p25 / med / p75 | 1 / 2 / 3 |
| Longest path of a network | 40 / 53 / 86 tiles |
| Width p10 / med / p90; variation along one road (sd/mean) | 3 / 5 / 8; 0.47 |
| Turn per 12 tiles; straight distance over 24 tiles of road | 27 degrees; 0.84 of the way |
| Forks per network (36 % have none) | 0 / 1 / 2 |
| Distance to nearest rock or water | 7 / 9 / 12; within 3 tiles for 12 % of length (p75) |
| Where 1393 ends lie | map edge 24 %, at rock 18, start 16, into main ground 15, fades 13, water 7, pass 5, bridge 2 |

## 2. Where earth lies, and what it rings

| Share within 3 tiles (start, edge: 16) | rock | water | coal | stone deposit | trees | start | map edge |
|---|---|---|---|---|---|---|---|
| Hand earth / hand grass | 17 / 21 | 3 / 11 | 14 / 1 | 0 / 5 | 30 / 30 | 18 / 17 | 38 / 35 % |
| Ours earth / ours grass | 34 / 10 | 9 / 3 | 15 / 0 | 3 / 3 | 25 / 28 | 8 / 16 | 35 / 44 % |

- Earth is 22 % of soft ground on meadow maps and 36 % on meadow-and-earth (ours 58 %). It lies 2 height units (of
  100) below grass, more often in a hollow, and is as steep. Broad areas (4+ tiles wide) are about 2:1 long.

Width of earth going straight out from each vertex of an outline; "bare" = grass touches it directly.

| Outline | Count | Bare share | Width p10 / med / p90 | Spread (sd/mean) | Ring on 75 %+ / bare on 75 %+ |
|---|---|---|---|---|---|
| Stone deposit, hand / ours | 347 / 40 | 100 / 0 % | 0/0/0 / 1/3/9 | - / 0.75 | 2 / 98 % and 72 / 28 % |
| Mountain, hand / ours | 1756 / 166 | 55 / 0 % | 0/0/2 / 1/4/9 | 1.45 / 0.7 | 16 / 51 % and 100 / 0 % |
| Coal, hand / ours | 710 / 66 | 2 / 0 % without earth | 1/3/8 / 2/5/12 | 0.78 / 0.55 | - |

- Mountains meet grass directly on 74 % of the outline on meadow maps, 32 % on meadow-and-earth.
- Shore with any earth behind it: hand 7 % (meadow 2 %, meadow-and-earth 20 %), ours 100 %, 3 tiles wide.

## 3. Mountains of one map share a manner, mostly thickness

Maps with 4+ mountains of 60+ vertices (hand 152, ours 10; mirrored copies counted once), against the same number drawn
from all maps. Spread = sd of the logarithm; thickness and length in tiles.

| | Within a map | Drawn at random | Ratio | Map medians p10 / med / p90 | Ours, map medians |
|---|---|---|---|---|---|
| Thickness | 0.38 | 0.48 | 0.78 | 5 / 7 / 13 | 9 / 9 / 11 |
| Length (area / thickness) | 0.55 | 0.60 | 0.90 | 16 / 23 / 37 | 17 / 18 / 21 |
| Elongation | 0.36 | 0.40 | 0.90 | 1.7 / 2.2 / 3.2 | 1.7 / 1.8 / 2.2 |
| Direction concentration (0 none, 1 parallel) | 0.54 | 0.48 | - | 38 % of maps reach 0.6 (random 26 %) | none reaches 0.6 |

Colour (gold or grey) is not shared (ratio 1.02). Ours differ within a map as much as the maps differ: nothing does.

## 4. Other grounds

Share of hand maps with 0.5 %+, typical share and patch: moss and pale grass in grass (87 %, 4 %, 6 vertices), coast sand
on shores (79 %, 6 %, 9), grass-sand in grass (65 %, 5 %, 5), cobble in earth (52 %, 2 %, 7), gravel in earth (42 %,
1 %, 3), swamp in grass (23 %, 2 %, 30), sand alone (20 %, 1 %, 8). Dug ground on 8 of 206. Ours has next to none.

## 5. Land between towns

24x24 squares whose centre is over 30 tiles from every start (hand 3958, ours 208).

| Square holds | rock | water | wood | deposit | second ground | small objects | relief (10+ units) |
|---|---|---|---|---|---|---|---|
| Hand / ours | 71 / 78 | 53 / 40 | 52 / 44 | 44 / 34 | 62 / 66 | 89 / not in binary | 94 / 94 % |

- No hand-made square is plain; 93 % hold three or more of the seven.
- Largest square with no rock, water, coal, tree or deposit: hand 23 tiles, ours 20. Counting small objects as content:
  hand 12, ours 20. Large forms are not what ours lacks; the small filling is.

## 6. Rock beside water, crossings, shapes

- Rock mass and water body within 12 tiles: hand touch in 40 % of pairs (runs 5 / 10 / 19, 18 % of the facing front),
  gap 1 / 2-3 / 4-5 / 6-12 tiles in 5 / 10 / 9 / 36 %. Ours never touch; gap 1 in 42 %.
- Stone bridges by longer side (under 112 / 112-143 / 144-179 / 180+): on 10 of 54, 10 of 38, 17 of 38, 47 of 76 maps;
  median 1 / 1 / 2 / 2 (p75 4). Nearest other bridge 15-19 tiles on maps of 144+. Passes (rock within 8 across, open 7
  both ways; rough) median 2 / 6 / 11 / 30, about 12 apart. Ours: 1-3 crossings.
- Bays and headlands of large water and meadow contours do not differ from plain value noise, so this measure cannot
  say what reads as shapeless. A large meadow ends at rock 34 %, wood 23 %, a rise 22 %, water 16 %, earth alone 5 %.

## Rules for the generator

1. **Every piece of earth is main ground or a road** (coal halos aside). No frays and rings laid for their own sake.
2. **Roads:** 1-3 networks, 40-90 tiles, 3-8 wide (median 5) and uneven, bending about 27 degrees per 12 tiles, 0-2
   forks. From edge, start or rock mouth to another such place or into main ground; mostly 7-12 from rock and water.
   Earth, one in five sand. On meadow maps roads are the main use of earth.
3. **Main ground:** a whole region, on low ground (basin and valley floors, foot of a range), about 22 % of soft ground
   on meadow maps and 36 % on meadow-and-earth. Trees and starts do not steer it.
4. **No rings.** Stone deposits stand in grass. A mountain touches earth only where a road or main ground runs into it
   (about a tenth of its outline on meadow maps, two fifths on meadow-and-earth), at a width of 0 to 8+.
5. **Water has no earth fringe**; earth on under 10 % of shore (20 % on meadow-and-earth). Coal keeps an uneven 1-8.
6. **One mountain manner per map:** draw thickness once (median 5 to 13 across maps) and keep its spread at about 0.4
   in the logarithm; length follows loosely; prefer a common direction on 4 maps in 10. Colour is free.
7. **Fill in layers.** Each 24x24 square between towns holds three of the seven in section 5. No square over 12 tiles
   without even a small object, none over 24 without a landscape feature.
8. **Rock and water touch or stand apart:** meeting along 5-19 tiles, or 4+ tiles of ground; no 1-tile slot.
9. **Crossings are few:** 1 bridge under 144, 2 from 144, up to 4 from 180, 15+ tiles apart.
10. **Variants stay in their ground** (section 4), and each large shape gets a cause: a meadow ends at rock, wood, a rise
    or water.
