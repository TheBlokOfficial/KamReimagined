# Ground relief on hand-made maps: ten places

Heights read from `.map` files of KaM Remake r16397, one window of 34 x 24 tiles (35 x 25 vertices) per place. **Unit: the
Remake height unit (the byte in the file); multiply by 1.7 for simulation units.** Ten places chosen by eye and by rough
filters: a sample, not a rule. Vertices within a tile of rock, water or other non-open ground are left out.

Pictures: `screenshots/generator/relief/<id>.png` (our editor's lighting) and `<id>-height.png` (heights only, grey =
128 + 3 x (height - median), same scale for all, no light). Both folders are git-ignored. The other pictures there are
rejected candidates (`cis/` holds the whole-map picture and tries for c1-c3).

The owner's pictures come from `MapsMP/Complication in Simplicity`, confirmed by eye and, for the hollow, by all 17 tree
positions matching: c1 is the owner's meadow with rocks, c2 the big folds, c3 the hollow.

## Places

| id | map (under the Remake folder) | tile | cover | character, as seen |
|----|------------------------------|------|-------|--------------------|
| g02 | MapsMP/Mercenary Invasion | 55,62 | grass | calm, small soft mottling, a few trees |
| c1 | MapsMP/Complication in Simplicity | 128,126 | grass | owner's meadow: streaks between four rocks |
| c2 | same map | 125,150 | grass | owner's big folds: a tall jagged cluster on a meadow |
| c3 | same map | 78,14 | grass | owner's hollow among trees (a sunken road and a wall share the window) |
| g06 | Campaigns/The HeritAge/THA04 | 199,56 | grass (yellow) | rounded larger swells |
| g07 | Campaigns/The HeritAge/THA01 | 97,152 | grass | one long diagonal ridge and trough on calm ground |
| g12 | MapsMP/PlanktonS 12P | 163,140 | grass | parallel diagonal folds (a wall in one corner) |
| s1 | MapsMP/Chlyssich in the Desert | 145,122 | sand | dense folds, open |
| w2 | MapsMP/TPR 10 | 43,44 | snow | large deep folds, two ridges |
| d4 | MapsMP/No.51 | 103,50 | dirt | very calm, faint folds |

## Measured: size

Step = absolute difference between neighbouring vertices along an axis. Calm = share of vertices whose four axis
neighbours all differ by **4 or less**; "pairs <=2" = share of neighbour pairs differing by 2 or less. House / walk =
share of tiles passing `slopeBelow` with limit 18 / 25 (heights only; a house needs all its tiles to pass, so whole
plots are rarer than the tile share suggests).

| id | min-max | 5-95% range | step mean / median / p90 / max | calm | pairs <=2 | house | walk |
|----|---------|-------------|--------------------------------|------|-----------|-------|------|
| g02 | 0-49 | 23 | 4.1 / 3 / 8 / 17 | 18% | 37% | 99% | 100% |
| c1 | 6-62 | 29 | 4.8 / 4 / 11 / 26 | 20% | 34% | 95% | 100% |
| c2 | 0-100 | 50 | 6.7 / 5 / 13 / 85 | 11% | 28% | 86% | 93% |
| c3 | 0-84 | 61 | 6.0 / 4 / 14 / 39 | 19% | 35% | 82% | 96% |
| g06 | 0-79 | 52 | 5.0 / 4 / 10 / 20 | 12% | 32% | 100% | 100% |
| g07 | 0-78 | 55 | 5.0 / 4 / 10 / 46 | 17% | 34% | 95% | 96% |
| g12 | 0-100 | 44 | 6.5 / 5 / 13 / 40 | 5% | 26% | 89% | 97% |
| s1 | 0-93 | 58 | 6.8 / 6 / 14 / 24 | 4% | 24% | 84% | 100% |
| w2 | 0-100 | 70 | 6.7 / 6 / 15 / 28 | 11% | 31% | 78% | 99% |
| d4 | 0-45 | 30 | 3.7 / 3 / 8 / 19 | 26% | 45% | 99% | 100% |

With a threshold of 2 instead of 4 for "calm" the share is only 1-7% everywhere: there are no real flats.

## Measured: shape

- Crest spacing and trough-to-crest: median along lower-left to upper-right lines, a turn counted from 4 units.
- Alike over: distance at which the relief (lightly smoothed, broad level removed) stops resembling itself (correlation
  below 0.5), along / across the upper-left to lower-right diagonal. Patch = median length x width of raised areas, tiles.
- A/M: mean difference between diagonal neighbours, lower-left-upper-right pair divided by upper-left-lower-right
  pair. Above 1 = folds run from upper left to lower right. "Smooth" = the same after 3 x 3 smoothing.
- Angle / strength: dominant fold angle below horizontal (45 = that diagonal) and its coherence, 0 (none) to 1.
- Rough: RMS difference from the 3 x 3 smoothed surface; "relief" is the RMS of what that surface does above the broad
  level. Rough includes the sharpness of very short bumps, not only noise.

| id | spacing | trough-crest | alike over | patch | A/M raw / smooth | angle / strength | rough / relief |
|----|---------|--------------|------------|-------|------------------|------------------|----------------|
| g02 | 7 | 11 | 1.8 / 1.8 | 7 x 4 | 1.01 / 1.01 | 89 / 0.06 | 2.4 / 4.7 |
| c1 | 6 | 11 | 1.9 / 2.1 | 8 x 4 | 1.12 / 0.97 | 97 / 0.08 | 3.1 / 5.3 |
| c2 | 7 | 21 | 2.7 / 2.1 | 11 x 5 | 1.17 / 1.34 | 55 / 0.22 | 5.3 / 9.5 |
| c3 | 7 | 30 | 2.6 / 2.1 | 10 x 4 | 1.24 / 1.31 | 52 / 0.21 | 3.4 / 12.7 |
| g06 | 6 | 16 | 2.2 / 1.9 | 8 x 4 | 1.18 / 1.21 | 37 / 0.20 | 2.7 / 7.3 |
| g07 | 11 | 32 | 3.3 / 1.8 | 8 x 5 (longest 42) | 1.56 / 1.88 | 28 / 0.53 | 2.9 / 9.2 |
| g12 | 6 | 16 | 2.1 / 1.9 | 8 x 5 | 1.33 / 1.24 | 13 / 0.27 | 3.6 / 10.3 |
| s1 | 6 | 16 | 2.0 / 1.9 | 9 x 5 | 1.14 / 1.05 | 32 / 0.07 | 3.7 / 9.5 |
| w2 | 10 | 26 | 2.4 / 2.3 | 12 x 7 | 1.03 / 1.04 | 175 / 0.06 | 3.2 / 14.0 |
| d4 | 6 | 11 | 2.3 / 2.1 | 8 x 5 | 1.12 / 1.08 | 25 / 0.10 | 2.3 / 5.4 |

## Direction: partly real, mostly exaggerated by the light

- Measured, ten places pooled: diagonal difference 6.4 along upper-left to lower-right, 7.6 across it (ratio 1.18);
  horizontal 5.5 and vertical 5.6 are alike. Per place 1.01 to 1.56: g02, w2 and (after smoothing) c1 have no
  direction, one place is clearly directed (g07).
- Control against choosing by eye: all open 34 x 24 windows of the 183 maps in the picture index. Median per map of the
  ratio on grass is 1.06 (116 maps: 61 above 1.05, 15 below 0.95); sand 1.03, dirt 1.04, snow 1.03.
- From the light formula: light = height minus the mean of the south and west neighbours. For equal slope, folds on the
  upper-left to lower-right diagonal respond 0.71, horizontal and vertical ones 0.5, the other diagonal 0.
- Seen: c1, the owner's own meadow, shows strong streaks towards the lower right in the lit picture, and its height
  picture shows round, directionless blotches.
- Inferred: hand-made relief has a real but weak lean to that diagonal, stronger in some places and authors; most of the
  parallel look comes from the light, which hides the folds running the other way.

## What good relief consists of

Seen in the height pictures, supported by the numbers:

- Short round or slightly oval lumps, about 4-5 tiles wide, 8-12 long, crests 6-11 tiles apart. Not long parallel
  waves; g07's single long ridge is the exception.
- A broader, uneven level underneath that the lit picture hardly shows.
- Strong vertex-to-vertex irregularity: the difference from a smoothed surface is a quarter to over a half of the relief.
  No place is a clean smooth shape.
- A few sharp steps (max 40-85) that make the hard shadow lines of c2, g07 and g12.
- Set pieces on calm ground. c2 (read from the raw heights): about 16 x 14 tiles, ground near 30, single vertices from
  0 to 100 next to each other, so a jagged cluster rather than smooth ridges. c3: about 14 x 10 tiles, a ring-shaped
  trench down to 0 round a low central knob (about 35), banks of 45-55 on the west and south; not a plain bowl.
- Inferred: the look resembles strokes of an editor's height brush laid unevenly, not one regular noise.

## Covers

- Chosen places: grass step 4.1-6.7, sand 6.8, snow 6.7 with the largest range (70), dirt 3.7 and calmest.
- All open windows, median step / 5-95% range: grass 5.2 / 45 (116 maps), sand 6.6 / 54 (18), snow 5.5 / 38 (25), dirt
  5.3 / 52 (81). So sand is rougher in general; the calm of d4 and the depth of w2 are those places, not their cover.
- Open places: sand and snow have good ones. Large open bare dirt with visible relief is poor; d4 is dark and faint.

## Uncertain

- Ten places picked by eye (three are the owner's own taste, from one map), so they may favour what the light shows
  well.
- Which tiles count as which cover was learned from the maps' editor layer; mixed tiles go to the majority kind.
- Many windows reach exactly 0 or 100, which looks like an editing floor and ceiling that may flatten some shapes.
- Lit pictures come from our editor, whose brightness curve differs from the Remake's.
- How much the fine irregularity matters to the eye has not been tested (same place lit with and without it).
