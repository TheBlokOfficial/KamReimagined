# How hand-made bridges and waterfalls are built

## Method and limits

- Parsed 264 maps of `MapsMP/` and `Maps/` of r16397; pictures drawn with the real tiles of `Tileset.rxx` and objects of
  `Trees.rxx`, with vertex heights, by a throwaway script that was not kept.
- Lighting and layered transitions in the pictures are approximate; tile choice, rotation and heights are exact.
- A **bridge** here is a pair of opposite parapets, 2+ rows, with water within 3 tiles outside both sides: 106
  north-south, 160 west-east. 288 with water on one side only are left out, as are wooden decks.
- A **waterfall** is a connected group of white tiles with a lip on top, under 16 x 16: 218 in 77 maps.
- `id.r` = tile id and rotation (clockwise quarter turns). [M] measured, [S] seen in pictures, [I] inferred.

## Verdict on the hypothesis

Mostly holds: a small core is fixed and the surroundings are ordinary terrain. Three corrections:

1. The bridge **deck is not special**: it is ordinary paving and dirt. The parapets and faces make the bridge. [M]
2. The waterfall's white part is **not a rigid stamp**: each column picks its own variants. But its rock flanks and
   the height drop belong to the effect and must be built with it. [M, S]
3. Objects do **not** hide the seams: within 2 tiles of a core they are rarer than on the map as a whole. [M]

## Bridges (stone)

Parts [M, S]: parapet `223` (wall on the bottom edge at r0) and `207` (wall on the top edge at r0), interchangeable
art; side face `206`; face cap or corner `202`; parapet corner `25`; pier `198`+`199` side by side; water `200`,
`194` under and beside them.

**North-south** (seen from above, no piers). One row, west to east, repeated along the whole length:

`206.1 | 223.1 or 207.3 | deck x k | 223.3 or 207.1 | 206.3`

**West-east** (seen from the front). North to south: `207.0 (or 223.2)` / deck rows / `223.0 (or 207.2)` / face
`206.0` / water row with piers `198 199`. Only the south side has a face (125 of 160 have one directly below). [M]

Ends: the parapet just stops on the bank; `202` caps appear on 46 of 106 NS and 39 of 160 WE bridges. The repeatable
middle is one cross-section (a row for NS, a column for WE).

Deck: `215` by far (NS 3592 of 4400 tiles), then `197`, `39`, `38`, `35`, `20`, with random rotations.

| [M] | north-south | west-east |
|---|---|---|
| length along parapet | 2-18, mostly 3-9, peak 6 | 2-24, spread evenly to 16 |
| width with parapets | 2-19, peak 10, then 5-8 | 2-21, peak 5-6 |
| middle higher than ends by 4+ / flat / sunk | 68 / 23 / 15 | 97 / 45 / 18 |
| median rise of the middle (height units) | 8.6 | 6.7 |
| median largest step between deck rows | 6.5 | 6 |

Piers (WE): 0 to 4; short bridges mostly none or one, length 10+ mostly two; spacing 4-5 tiles typical, 2-8 seen.

Other kinds [S]: plank decks of `221`, `222`, `214` (vertical boards with gaps) and `246` (horizontal), used for
wooden bridges over abysses, piers and ships; `246` is 97 % near water. Not counted or dissected. A dedicated broken
bridge was not looked for.

## Waterfalls

Rows, top to bottom [M]: **lip** `216` (plain) or `224` (rocky) / **curtain** `217 218 219` (plain) or `225`-`229`
(with rocks) / **foot foam** `230`, `232`, `233`. Above and below: water `192`.

- Typical columns: `216,217,230`, `216,217,218,230`, `224,225,230`. Plain only 58 falls, rocky only 24, mixed 136.
- Of 179 falls wider than one column, 156 have columns that differ from each other. `219` and `225` are also
  rotated at random in the middle rows; lip and foot keep one rotation.
- Width 1-8 (1: 39, 2: 48, 3: 48, 4: 39, 5: 15, 6: 17, 7+: 12). Height 2-9 (3: 95, 4: 55, 5: 37, 6: 15, 7+: 16).
- Drop between lip vertices and the foot: median 25 units, p10 -4, p90 56, about 6 per tile; 19 % have none or
  rise (flat rapids). Along the lip, heights differ by 5 median, 15 at p90: the lip need not be level.
- Flanks: unwalkable rock tiles (gold-mountain, iron-mountain, stone and snow kinds), raised high; water shore
  tiles in the pools. [M, S]
- Direction: nearly always down the screen. Rotated lips exist (14 falls): sideways and upward ones in Lakeland,
  Trespassers, Myra, Town Defence; they read worse, especially the upward ones. [S]

## Variation and seams

Free between instances [M, S]: width, length, deck mix and rotations, pier count and spacing, caps or none, hump
height, column variants and in-curtain rocks, foam variant, flank rock kind and shape, banks, pool outline, reeds,
trees and rocks around. Bridges also differ by what stands at the ends: nothing, caps, walls continuing sideways
along the bank, towers of face tiles.

Objects within 2 tiles [M]: density 0.067 (bridges) and 0.063 (falls) against 0.093-0.095 on the same maps. Above
average: `61` (invisible blocker, x6 and x3, gameplay only), `9` (x2 and x6), `8` (x1.7, x3.7), bridges also `51`
(x8) and `63` (x2.5), falls `68` (x2.5). Object ids were not identified by name. Seams are carried by tile art, rock
flanks and heights rather than by props. [I]

## Walls and ruins (brief)

The same stone family: parapet `223`/`207` straight (63 %), `25` corner (57 %) or end (25 %); face `206` straight
(83 %), `202` corner (71 %) or end (17 %). [M] So straight, corner and end pieces in four rotations join freely on the
grid, gaps are simply left out, and 7-15 % of pieces touch three or more neighbours. No diagonal piece in this set
[I]. Ruined looks (broken stubs, paving patches) were not analysed.

## Limits for a generator [I]

- Bridges run only north-south or west-east; a diagonal river needs a straight stretch at each crossing.
- The two orientations look different (only west-east has arches and piers).
- A waterfall wants the river to flow down the screen and a cliff about 25 units high with rock on both sides; this
  reshapes the neighbourhood and its walkability, so it must be placed with the terrain, not stamped on afterwards.
- A bridge needs its hump and both banks within a gentle step, and walkable deck tiles over the water.
- Variety is cheap: a grammar (cross-section repeated N times, optional piers and caps; columns of lip, curtain
  variants, foot) gives different instances without prefabs.
