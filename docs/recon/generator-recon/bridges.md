# Stone bridges and river crossings

Pinned to commit 03fbf865. [M] measured, [A] assumed or judgement. Goal of the slice: rivers that stay irregular up
to a crossing, and a stone bridge as the usual crossing, a causeway (bare land) as the rare one.

## Method

- [M] `screenshots/generator/scripts/water/bridges.py` and `banks_ends.py` read every `.map` of the r16397
  installation (near-duplicates dropped): 322 stone bridges on 129 maps (124 north-south, 198 west-east). Bridge =
  opposite parapets (tiles 223/207), 2+ tiles long, water within 3 tiles outside both.
- [M] Generator: `build/package/tools/mapgen/mapgen.exe --seed 1..8 --players 4 --teams 2 --size 160` (built 23.12
  18:09, after the last `src/mapgen` commit; [A] equal to 03fbf865). Crossings found from the dirt strip with
  water on both sides; 4 of 20 hits were false (lakes) and dropped by hand.
- Not done: no screenshots compared; causeway shape of hand maps not measured; no walk test in the game.
- **NS** = deck runs north-south (river flows west-east). **WE** = deck runs west-east (river flows north-south).
- `id.r` = tile id and rotation (quarter turns clockwise). **L** = tiles along the deck, **W** = tiles across,
  parapets included.

## 1. How a stone bridge is built

No object and no overlay: a bridge is tile art plus vertex heights. [M] 0 of 322 bridges has road overlay. No
diagonal piece exists (see `docs/research/kam-remake/bridges-waterfalls.md`), so a bridge runs along rows or columns.

### NS (seen from above) [M]

One row, repeated L times, west to east:

```
water | 206.1 | 207.3 or 223.1 | 215.r x (W-2) | 207.1 or 223.3 | 206.3 | water
         face    parapet           deck          parapet           face
```

206 is the outer face, present in 82 % of rows. Take 207 or 223 once per side.

### WE (seen from the front) [M]

North to south, each row L tiles wide:

```
(optional)  206.2 x L            north face: 38 % of bridges; otherwise water 192/194
            207.0 or 223.2 x L   north parapet
            215.r x L            (W-2) deck rows
            223.0 or 207.2 x L   south parapet
            206.0 x L            south face, 85 % of tiles
            194 ... 198 199 ...  water row with piers: 198 then 199 side by side are one pier
```

Piers by L: up to 5 none, 6-9 one, 10+ two (3 from 12 on), 4-5 tiles apart. Water tiles of this row: 194 (31 %),
198/199 (24 %), 192 (7 %), 211 (5 %).

### Sizes [M] (p10 / median / p90)

| | NS | WE |
|---|---|---|
| L | 3 / 7 / 12 | 3 / 8 / 15 |
| W | 4 / 7 / 10 | 3 / 6 / 9 |
| L minus water width beside it | -1 / 1 / 4 | -2 / 1 / 5 |

The last row covers river bridges only (water 14 or less: 79 NS, 68 WE on 51 maps each). So: L = water + 1.

Deck tile 215 is the most common one on 103 of 124 NS and 133 of 198 WE bridges (next: 197). Rotation is random.

### Ends [M]

The parapets and faces just stop on the bank. The next row is ordinary paving (215) with cobble-to-dirt tiles
(39, 38, 35) at the corners. Nothing is under the ends: they sit on ground at deck height. Caps (202, 25) are
optional. Median end height 33 (NS), 37 (WE) of 0..100; the two ends differ by 5 median, 13 at p90.

### Heights (file units, the same as `Content::height`, `work.hpp:162`)

- [M] Across the strip the deck and both parapets are level (median offsets within 3). The drop is in the face
  tile: its outer vertex line is at water level, median 25-35 below the deck (NS, both sides).
- [M] Along the strip the middle rises above the mean of the ends by 1 / 9 / 23 (NS) and 1 / 13 / 31 (WE)
  (p10/50/90). Largest step between neighbouring deck vertices: median 11, p90 16 (NS), 20 (WE). A step of 25 is
  unwalkable.
- [M] "Raised along one side": NS is symmetric (east parapet higher by 3+ on 32, west on 19, level on 72). WE leans
  to the south parapet (higher on 90, north on 40, level on 68), by a few units, and only the south side always
  has a face. So the visible raised side of a WE bridge is the south; a NS bridge has a face on both.

Example, Paradise Island (NS, tile x 62-68, y 141-146). Vertex heights of x 61..69, `*` = water:

```
y 141    2*  23  31  31  31  31  30  30  31
y 142    3*  27  31  31  21  23  24  36  31
y 143    3*  26  27  27  21  25  31  34  31
y 144    2*  24  33  33  28  31  35  36  31
```

### Twelve bridges [M]

Water = unbroken water vertices along the deck axis in the vertex lines 0..6 outward from the parapet, first side
(west / north) then second.

| map, tile | axis | L | W | rise | water, side 1 | water, side 2 |
|---|---|---|---|---|---|---|
| Another Day in Hell 109,70 | WE | 9 | 6 | 26 | 5 4 3 4 4 4 4 | 2 5 5 4 4 4 4 |
| Death Swamps 50,100 | NS | 5 | 7 | 9 | - 6 6 5 6 6 5 | 6 6 6 6 5 4 4 |
| Friend of the Forest 163,144 | WE | 10 | 6 | 17 | 9 6 6 6 7 8 7 | 3 11 12 10 8 8 12 |
| Golden Cliffs - Bonus 107,159 | WE | 9 | 5 | 18 | 9 8 7 8 8 9 9 | 4 9 9 9 8 8 8 |
| Lakeland 108,110 | NS | 9 | 7 | 17 | - 7 6 8 8 10 9 | 6 6 10 13 15 17 21 |
| Octopia 37,203 | WE | 7 | 5 | 14 | 5 6 8 6 8 10 10 | 2 7 8 9 9 9 6 |
| Paradise Island 62,141 | NS | 6 | 7 | 3 | - 7 6 6 6 6 6 | 6 7 6 7 7 10 10 |
| Petra 35,145 | NS | 9 | 5 | 13 | - 9 7 7 8 7 10 | 9 10 8 7 7 5 5 |
| Shores in Flames 75,85 | WE | 10 | 7 | 32 | - 10 11 13 13 12 11 | 2 10 12 11 12 17 18 |
| The Evil King 98,47 | NS | 8 | 6 | 19 | - 9 5 3 4 5 7 | 6 7 7 6 6 5 5 |
| THA01 90,93 | NS | 6 | 6 | 4 | 7 6 3 4 3 4 2 | 4 1 2 1 2 3 3 |
| Tumult of the Slaves 152,90 | WE | 8 | 6 | 15 | 6 6 8 8 8 9 9 | 2 11 10 10 12 12 11 |

`-` and very small numbers in line 0 are the face or pier line, not the river.

## 2. Banks within 6 tiles [M]

| river bridges and crossings | hand NS | hand WE | generator |
|---|---|---|---|
| median water width, lines 1..6 | 6 5 5 5 6 6 | 7 8 8 8 8 8 | 7-12, one value per crossing |
| width max-min per side, p10/50/90 | 1 / 2 / 5 | 1 / 3 / 7 | 0 for most |
| sides with no variation at all | 14 of 158 (9 %) | 5 of 136 (4 %) | 20 of 32 (63 %) |

Bank edge movement from one vertex line to the next, all hand bridges, 0 / 1 / 2 / 3+ vertices: NS 60 / 28 / 5 / 7 %,
WE 41 / 33 / 9 / 17 %. Generator median: 86 % of steps unchanged.

There is no narrowing rule: width at line 6 minus line 1 has median 0 (p10..p90: -3..4).

### Generator crossings [M]

12 of 16 are diagonal, where no bridge can stand. Water width (tiles) on lines 2..7, both sides:

| seed, vertex | flow | side 1 | side 2 |
|---|---|---|---|
| 1 (26,62) | diagonal | 9.9 x6 | 9.9 x6 |
| 1 (24,145) | axis | 5 x6 | 5 x6 |
| 2 (14,146) | axis | 5 5 5 5 7 5 | 5 x6 |
| 4 (64,146) | diagonal | 12.7 x6 | 12.7 x6 |
| 5 (16,46) | diagonal | 7.1 x6 | 7.1 x6 |
| 6 (106,121) | diagonal | 9.9 x6 | 9.9 x6 |
| 7 (22,76) | axis | 5 5 5 5 5 4 | 5 5 5 5 5 3 |
| 7 (79,118) | diagonal | 7.1 7.1 7.1 7.1 8.5 11.3 | 7.1 x6 |
| 8 (123,102) | axis | 5 5 5 5 8 9 | 5 x6 |

## 3. Ground at the ends [M]

Share of the deck-width strip beyond an end, by tile 1, 2, 3, 4, 5, 6, 8, 10, 12:

| | NS | WE |
|---|---|---|
| dirt or cobble corners % | 90 85 84 80 77 73 64 58 54 | 85 82 79 75 70 66 57 53 46 |
| paving tile 215 % | 66 58 50 39 32 27 19 15 15 | 63 54 44 32 27 22 14 11 9 |
| grass corners % | 0 0 2 5 8 11 18 24 29 | 0 0 2 4 6 8 12 16 21 |

Unbroken dirt beyond an end (p25 / median / p75): NS 4 / 9 / 12+ tiles, WE 1 / 8 / 12+. So: paving runs on about
3 tiles, then a dirt track about 8 tiles that breaks into grass. No road overlay (2 of 644 ends near one).

## 4. Passability

[M] Walk rule of the game applied to the footprints (tile `Walkable` in `tiles.json`, no corner step of 25+,
`src/sim/src/passability.cpp:150-194`):

| part | walkable NS | walkable WE | `tiles.json` Walkable / Roadable |
|---|---|---|---|
| deck 215 | 5220 of 5250 | 6734 of 6826 | yes / yes |
| parapet 223, 207 | 1793 of 1796 | 3306 of 3312 | yes / **no** |
| face 206 | 41 of 1796 | 235 of 3312 | no / no |
| water, piers 198, 199 | no | no | no / no |

- Units walk on deck and parapet tiles: the walkable width is W. 312 of 322 bridges are crossable end to end.
- A road can be built on a 215 deck (`tileRoadable`, `passability.cpp:197-200`), not on parapets. Deck 197 is
  walkable but not roadable, so use 215 only.

### What the code needs for tile art [M, code]

- The generator writes vertex kinds only, so tiles are derived from kinds. A bridge needs, per footprint tile, a
  saved look (`data::TileLook{.baseTile, .rotation}`, `src/data/include/kr/data/tile_look.hpp:31`) and a tile base.
- `document.map.look.looks`: size W*H, `baseTile = data::kNoSavedLook` everywhere else; `look.kindSnapshot` = the
  final vertex kinds. Looks are written only if the vector is non-empty (`src/mapdoc/src/document.cpp:360`).
  Entry point: `toDocument`, `src/mapgen/src/document.cpp`.
- Tile base: `sim::encodeTileBase({false, flags of the tile definition})`, as `tileBaseOf` does
  (`src/content/src/mission_units.cpp:46-57`, a private header). Definitions: `rules.import.tileDefinitions`.
- Set it also in `toTerrain` (`src/mapgen/src/accept.cpp:215-235`), else `accept` sees water under the bridge and
  fails reach.

## 5. What makes the canal

| cause | where |
|---|---|
| Course bent onto an exact axis or diagonal over `opening.gap + 4` tiles each way, fading over 9 more (`kBlend`) | `straighten`, `src/mapgen/src/crossings.cpp:101-141`, called at `src/mapgen/src/barriers.cpp:264` |
| River radius pinned to `opening.water` up to `gap + 3`, blending over `kNeck` = 10 | `rasterise`, `barriers.cpp:511-517` |
| Every vertex with `abs(v) <= half` made water and the margin outside it cleared, for `gap + 3` tiles up and down: ruled banks, overwriting the ragged fringe (`barriers.cpp:524-531`) | `layCrossings`, `crossings.cpp:143-166`; zone and half in `frameOf`, `crossings.cpp:44-64` (`kZone`, line 13) |
| One grass kind along both banks and water heights evened over the zone and 6 more tiles | `paveCrossings`, `crossings.cpp:199-218` |
| Diagonal strips | `straighten`, `crossings.cpp:115-122` |

`layCrossings` and `straighten` give the ruled outline; the radius pin gives the constant width.

## 6. Recipe for the generator

Choices in this section are [A] unless a number above backs them.

1. **Leave the river alone.** Remove the call of `straighten` for water and the zone rewrite of `layCrossings`.
   Keep a mild radius pull at the opening at most (target the natural width, never a constant).
2. **Shrink the keep-open stamp** (`barriers.cpp:533-540`) to the strip and its approaches. As it is, it would bite
   round holes into the banks once `layCrossings` no longer refills the water.
3. **Find the strip after the water mask is final**, along rows and columns only. Around the opening, try both axes
   and offsets of up to about 10 tiles along the river. For W = 5 or 6 (deck 3-4) measure the water run in each of
   the W+1 vertex lines. Score: shortest longest-run, smallest spread between the lines.
4. **Bridge fits** when all hold: longest run at most 11 (L at most 12); the W+1 lines' banks differ by at most 3
   vertices per side; dry ground on both ends for L+2; no junction, map edge or rock within 3 tiles; river at least
   3 wide. Axis: water flowing west-east gives NS, north-south gives WE.
5. **Otherwise a causeway**: diagonal reach with no passing line, run of 12 or more, or another constraint. It is
   also along one row or column, W 4-5, land only, edges ragged by at most one vertex, never diagonal. If not even
   that fits, move the opening. Target: bridges at nearly every crossing; report the share in `Report` or a test.
6. **Footprint.** L = longest run + 1 (min 3). Deck ends one tile on each bank. Fill water vertices left under the
   first and last deck row so both ends are dry. Banks beside the bridge keep their natural shape.
7. **Heights.** Ends at the bank height h. Deck vertex lines rise by up to 8-12 in the middle
   (`rise * sin` over L, step at most 12). Parapet lines equal the deck. Outer face lines (NS: one beyond each
   parapet; WE: south, and north if it has a face) are water, at `deck - 20` or lower. Ease water height back over
   about 6 tiles. Pin all these vertices against `limitSlopes`.
8. **Tiles.** Stamp section 1 with one parapet id per side, 215 with random rotation, faces; WE adds piers by L.
   Vertex kinds under deck and parapets: cobble; under outer face lines: water. No object or deposit on the
   footprint and one tile around.
9. **Approaches.** 3 tiles of 215 paving (vertex kind cobble is enough) beyond each end, then dirt 5-8 tiles,
   breaking into grass-dirt specks; reuse the speck noise of `paveCrossings` (`crossings.cpp:220-238`). No road
   overlay.
10. **Tests.** Same seed gives the same map; a bridge tile is walkable and a road plan is accepted on the deck; the
    looks survive save and load; `accept` reaches across every bridge. A contact sheet judges the look.

## Open decisions for the owner

1. **Water depth.** A face needs water about 20-30 below the deck; the generator's banks stand 6 above the water
   (`kShoreStep`). Options: sink the whole river (changes every bank), sink it only near crossings (recommended), or
   accept a low face.
2. **"Raised along one side".** Hand-made NS bridges are symmetric; only WE shows one raised side (south).
   Recommended: follow the hand-made pattern. If the rule meant causeways, their edge shading is still unmeasured.
3. **Piers and north face.** Recommended: piers by L as measured, no north face.
