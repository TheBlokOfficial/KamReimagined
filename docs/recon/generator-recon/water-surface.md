# Water surface: hand-made against generated

Measured 2026-12-23: 370 hand-made maps (near copies removed) and 24 generated ones (seeds 1-24, six each with 2, 4, 6,
8 players, `build/release` mapgen of that day). Heights in Remake units. Water = `Water` and `FastWater` vertices.
River = channel narrower than about 12 vertices, lake = wider water under 2500 vertices, sea = the rest.
Sheet (not in git): `screenshots/generator/water-handmade.png` (rows: rivers, lakes, seas, ours).

## What the eye sees

- Hand-made water is covered in soft swells 3-6 tiles across, on seas as much as on rivers, up to the shore. On many
  maps they read as streaks from top left to bottom right. Some seas have a flat part beside a textured one (THA05).
- Ours: the great water is one flat colour with a light seam along the shore. Rivers are either just as flat or carry
  hard ridges and dark pits in patches.

## Numbers (median over maps)

| | river hand / ours | lake hand / ours | sea hand / ours |
|---|---|---|---|
| maps / vertices | 264, 305k / 24, 24k | 162, 197k / 2, 2.4k | 50, 434k / 6, 25k |
| step between neighbours, mean | 3.9 / 4.9 | 3.5 / 0.0 | 2.5 / 0.3 |
| step p90 / p99 | 9, 17 / 14, 26 | 8, 14 / 0, 0 | 6, 10 / 0, 13 |
| height range in a 9x9 window, median / p90 | 16, 25 / 21, 54 | 14, 21 / 0, 0 | 12, 19 / 0, 9 |
| std after removing the 9x9 mean | 5.5 / 9.0 | 4.9 / 0 | 4.1 / 2.7 (shores only) |
| light term `h - (S+W)/2`, rms | 4.7 / 7.3 | 3.6 / 0.8 | 2.7 / 1.5 |
| light rms, shore (depth 1) -> middle | 5.5 -> 3.2 / 8.7 -> 4.7 | 4.2 -> 2.9 / 2.4 -> 0 | 3.9 -> 2.4 / 6.0 -> 0 |
| step along / across the channel axis | 3.8 / 4.7 ; ours 6.6 / 7.5 | 4.1 / 4.2 | 3.2 / 4.2 |

- **Size of a swell:** correlation of the detrended surface at lag 1, 2, 4 vertices is about 0.6, 0.2, -0.1 (all three
  kinds), so crest to crest is about 6-8 vertices.
- **Direction:** no diagonal preference in the heights (both diagonals correlate alike). The diagonal look comes from
  the light, which compares a vertex with its south and west neighbours. On maps with 500+ vertices of a kind the height
  correlation is strongest W-E on 93 river, 40 lake, 17 sea maps, N-S on 37, 30, 12, diagonal on 3, 8, 6, none on
  52, 18, 15: a mild stretch that differs between maps.
- **Spread between maps** (mean water step over all water): p10 1.6, p25 2.3, median 3.3, p75 4.1, p90 4.7 (253 maps).
  Water step / land step on the same map: median 0.67 (ours 0.44).
- **Flat large water:** more than half of the inner 5x5 windows flat on 5 of 50 sea maps (over 90 %: none), 0 of 134
  lake maps, 2 of 150 river maps. Ours: all 6 seas and both lakes (5 and 2 over 90 %).
- **Against the shore:** first water vertex below its nearest dry vertex by 3 (median; p10 -5, p90 19; higher than the
  shore on 24 %). Ours 10 (p10 -2, p90 27; higher on 11 %).
- **Rock:** of water steps of 12+, 37 % hand-made and 16 % of ours lie within 4 of rock. Ours has three times as many
  such steps (6 % of pairs against 2 %), so rock is not their source.

## Rendering

Water is lit like land with the light term scaled by 1.3 and raised by 0.1 (`terrain_shading.hpp:18-19`,
`terrain_shaders.hpp:71-80`). Animation only cycles the tile art; heights never move. So the vertex heights are the only
shape larger than a tile: flat heights are flat colour, and every bump shows stronger than on grass.

## Why ours looks like this

The water has no surface of its own: it is the land's noise, or nothing.

- **Flat middle:** the sketch's great water is set to one constant, `held(38 - valleyDepth)`, with no noise
  (`relief.cpp:202-212`), then lowered by `kShoreStep` (`homes.cpp:112-115`) to about 10. Only the slope limiter shapes
  the shore, hence the seam.
- **Random ridges and pits:** other water gets the land formula (`relief.cpp:178-201`). `calm` is 0 at water, so strength
  is the land's `rolling`, which follows the sketch's roughness under the river (`reliefScale` 8..208): none in one
  place, hills of 30, bumps of 30 (cell 4) and per-vertex grain of 18 in full force in another.
- It gets worse where the random valley strength is weak (30-60 %): `shoulder` (`relief.cpp:186-188`) adds up to 90 to
  the roughness of the water itself, and the valley depth swings 7..37 along the river (`:178`, `:200`).

## Recommendation

One surface for all water, made after the land is finished, in a new file `src/mapgen/src/water.cpp`
(`shapeWater(context, masks, content)`), so `relief.cpp`, which another branch is changing, is not touched.

1. **Calm the base:** replace each water height by the mean of its water neighbours (3x3, integer, about 16 passes,
   double buffer), then raise it to at least 16. This removes the land's bumps and grain and leaves a gentle slope; the
   floor gives the swell room below and halves the deep bank of the great water.
2. **Swell:** add two octaves of `ValueNoise`, cell 2 and cell 5, each +/-10, plus grain +/-1. A simulation of this
   gives mean step 3.6, p90 8, detrended std 5.2, light rms 3.2, correlation 0.69 / 0.24 / -0.06: close to hand-made.
3. **Character per map** (one draw): strength 60..125 % (mean step about 2.2..4.5), and one of: even, streaked along one
   of three directions (W-E, N-S, NW-SE). A streak is a third octave +/-6 sampled with one rotated axis divided by 3.
   Scale the whole swell to keep the strength.
4. **Per kind, by the same rule:** strength by distance to the dry vertex: 100 % up to 4, easing to 75 % at 10 and
   beyond. That gives rivers the most, the open sea the least, as hand-made. No river/lake/sea switch is needed. Do not
   fade the swell out at the shore: hand-made is strongest there. Stretch along the river's course is left out (the
   along/across gap is mild); `flowTurns` could supply it later.

All integers, noise read with `.toInt()`, keys `Pass::Relief` with unused salts 7-10 (no new `Pass` value, which would
collide with the coal work). Deterministic by construction.

## Slice

| Change | Where |
|---|---|
| new `shapeWater`, its numbers as constants | `water.cpp` (+ the mapgen CMake source list) |
| declaration | `work.hpp` |
| call between `buildGround` and `paveCrossings` | `generate.cpp:134-135` |

Traps:

- **Before `paveCrossings`, never after:** it eases the water to `level - drop` under and around a bridge
  (`crossings.cpp:599-621`), which fades the swell out where a step would show as a line beside the deck. Check the bridge
  on the sheet: the easing weight runs over only 8 vertices, and `behind` uses the smaller drop.
- Change only vertices of kind `Water`; dry shore heights stay, so walkable tiles, mine sites and house ground do not
  move. Set `height` and `under` together. Clamp to 0..150.
- Water vertices must not take part in the mean from dry neighbours, or the shore is pulled into the water.
- The floor of 16 may lift water above a low shore; hand-made does that often, but look at the banks.
- `limitSlopes` must not run after it. Fords and pass openings are dry and untouched.
- Rock beside water keeps its own heights (`tiles.cpp:185-205` raises cliffs afterwards from banks, not from water).

Tests (`tests/mapgen/generate_test.cpp`): on a few seeds, mean water step within 1.5..5.5, p99 at most 18, no 9x9
all-water window flat; the existing same-seed and bridge tests cover determinism and crossings. Then a sheet beside the
bottom row of the one above, over maps with a sea, a lake and bridges.

Size: read about 950 lines (`relief.cpp`, `work.hpp`, `crossings.cpp` 547-660, `generate.cpp` 120-140, `homes.cpp`
100-120, the tests, this note), write about 180 (`water.cpp` 110, test 50, rest 20). One agent.

## Limits

Ours has only 2 lakes and 6 seas in 24 maps. The recipe was simulated in Python with its own noise, not run in the
generator, and the streak was not simulated: amplitudes are a starting point to settle by eye. The channel axis and the
river/lake/sea split are heuristics.
