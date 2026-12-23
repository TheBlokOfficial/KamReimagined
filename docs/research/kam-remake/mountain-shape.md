# Shape of hand-made mountains: folds, outline, ore

Measured on the maps of the r16397 installation (370 distinct `.map` files; "hand") and on 8 generated maps (4 players,
size 160; "ours", `homes.cpp`). Mountain: connected vertices of iron and gold kinds (ore and barren), 60 or more, unless
said otherwise. Depth: 8-neighbour steps from the nearest other vertex (1 = rim). `\` is the tile diagonal (top left to
bottom right). Pictures were taken in our editor.

## 1. Folds

| Measure | Hand | Ours |
|---|---|---|
| Height step between neighbours, mean: E / S / `\` / `/` | 20 / 18 / 20 / 22 | 7 / 8 / 11 / 11 |
| Vertices lit below -0.5 (dark) / above 0.5 | 28 % / 32 % | 7 % / 19 % |
| Lighting autocorrelation, lag 1: E / S / `\` / `/` | -0.18 / -0.06 / **0.29** / -0.12 | 0.26 / 0.23 / 0.61 / 0.38 |
| Height minus 7x7 mean, standard deviation | 19 | 10 |
| Crests per 100 vertices, scanning along `/` | 9.0 (spacing 2-4, median 3) | 1.2 |
| Mean height over the ground at depth 1 / 2 / 3 / 4 / 5+ | 10 / 28 / 35 / 39 / 40 | 0 / 26 / 43 / 56 / 62 |

Lighting is Remake's `(h - (h_below + h_left) / 2) / 22`, clamped to -1..1 ([terrain.md](terrain.md) section 4).

- A hand-made mountain is a **low rugged plateau**, not a summit: the mean level stops rising at depth 4, and the relief
  on it is vertex-to-vertex jitter. There is no crest line and no spur: the height autocorrelation is near zero from lag
  2 on, and the highest vertex lies anywhere (north half in 50 %; median 61 over the rim, ours 62).
- The **grain** is real but short: dark hollows (one per 36 vertices, median 5 vertices, 74 % elongated) lie mostly
  along `\` (65 % within 23 degrees of it), 1 tile wide and 2-3 long. The long "folds" seen on screen are chains of
  these, drawn out by the height shift and the diagonal strokes of the textures.
- Rim: over the ground 2 tiles outside, it is +10 on north, +7 east, +4 west and +1 south faces (median 8, 3, 2, -2).
- Periodic ridged folds along `\` (spacing 3-5) were tried and fit worse than filtered noise: they look regular.

## 2. Outline

Areas of all rock kinds, 150 vertices or more.

| Measure | Hand (MapsMP) | Ours |
|---|---|---|
| Outline length / circle of the same area, median | 1.83 | 1.46 |
| Area / convex hull | 0.65 | 0.77 |
| Bays filled by closing with radius 2 / 4 / 8, share of area | 9 / 16 / 23 % | 3 / 7 / 10 % |
| Areas with an enclosed meadow (4+ vertices); its share of area | 22 %; 5 % | 9 %; 0.2 % |
| Length : width, median; widest half-width, median | 2.1; 4 | 1.85; 5 |
| Deviation from smoothed outline, window 5 / 17 | 0.40 / 1.41 | 0.36 / 1.46 |
| Straight run (within 1 tile), median / p90 | 4.2 / 9 | 4.5 / 10 |
| South edge in straight horizontal runs of 6 or more | 11 % | 19 % |

- The fine raggedness is **the same as ours**. The difference is large: arms, deep bays, enclosed meadows, thinner
  bodies. It is shaped by where rock was painted, not by a finer noise.
- No tile-diagonal preference: long axes are east-west 46 %, `\` 21 %, south 18 %, `/` 16 %; straight runs, spurs and
  bays point every way. North and south sides are equally ragged (1.28 and 1.31), east and west a little more (1.57).
- Water, map edge or another ridge beside it does not straighten the outline. Coal does not shelter in bays (2.5 % of
  bay vertices against 5.8 % of the map).
- **Bays do not line up with hollows** and spurs are not the ends of crests (2-3 tiles inside, height is +8 behind a bay
  and +4 behind a spur). One skeleton for outline and folds is **not supported**: the two are independent.

## 3. Ore

Tiles whose four corners are of the deposit's kind, MapsMP. In the original a tile's picture is its amount, so they
never differ (except a transition tile showing ore, which holds none).

| | Stage shares 1/2/3/4/5 (5 = rich) | Same stage as neighbour (chance) | Mean stage at depth 1/2/3/4+ | Ours |
|---|---|---|---|---|
| Iron | 7/10/12/**65**/6 % | 74 % (46 %) | 3.6/3.6/3.5/3.2 | thirds of 3/4/5, rich in the middle |
| Gold | 6/7/10/**68**/8 % | 77 % (49 %) | 3.7/3.7/3.6/3.4 | same |
| Stone | 3/14/12/15/**56** % | 57 % (37 %) | 4.1/4.1/4.0/3.8 | same |
| Coal | 12/22/27/**36**/3 % | 60 % (27 %) | **2.1/3.2/3.8/4.0** | same |

- Iron and gold are **uniform**: half of all deposits have 80 % or more in one stage, nearly always stage 4. No poor
  rim. Coal alone is graded, poor rim to rich middle. Stone is mostly full, with patches of lower stages.
- Barren: 42 % of iron (41 % of gold) mountains hold no ore; 29 % (35 %) are 90 % or more ore; over all tiles, ore is on
  33 % (44 %). In a mountain with ore, about 63 % (73 %) of the tiles in the 5 rows above the south edge hold it, 38 %
  (54 %) in row 7, 15 % (32 %) from row 8: deep rock is left barren.
- Ours: 28 % of iron-kind and 24 % of gold-kind full tiles carry no deposit, yet `randomTiling` can give them an ore
  picture (read from the data, not checked in play). Painting those vertices as the barren kind removes this.

## 4. Tile pictures

Barren tiles: iron 160-164, gold 156-159 and 201, rotations uniform; a right neighbour is identical in 14-16 %. Our
`randomTiling` already uses the same sets. **Tiles are not what is missing**; heights are.

## Recipe

All integer; numbers go to the generator's data file.

**Heights** (rim unchanged, so mine feet stay as legal as now):

1. Per vertex, noise `n` uniform in `[-61, 61]` from the generator's RNG.
2. `jitter = (5*n(x,y) + 2*n(x,y-1) + 1*n(x-1,y) + 2*n(x-1,y-1)) / 10`.
3. Depth 1: `height = under`. Depth 2 and more:
   `height = clamp(under + lift[depth] + jitter, max(0, under - 8), 255)` with `lift` 22 at depth 2, 32 at 3, 38 from 4.
4. Replaces `climb` and the `crest` swell. `settleMountains` must **assign** this height, not take
   `max(height, under + climb)`, which would fill every hollow. `limitSlopes` shifts by the ground's change and keeps
   the jitter.

Applied to a generated map: dark 28 %, bright 36 %, step 21, `\` autocorrelation 0.35, `E` -0.13, `/` -0.12.

**Outline** (vertex mask; separate from heights):

1. A spine about 24 tiles long in steps of 3, a disc of radius 2-3 at each, heading turning by up to 30 degrees a step.
2. 4 arms from random spine points, 8-14 long, radius 1-2, leaving at 90 +/- 30 degrees.
3. Keep the present fine edge noise on top. Draw the number of arms (2-4) and the radius per massif.

It gives bays 8 / 16 / 25 %, length/circle 1.85, hull 0.62, half-width 4, size 270. It does not make enclosed meadows on
purpose, and by eye the bare silhouettes are more knobbly than hand ones: judge on pictures.

**What must stay:** vertices at depth 1 on the ground; a mine plan stands on the rim tiles (slope limit 25), so its
straight foot is needed only as wide as the plan and the rest of the massif may be ragged; run `closeEmptyMineFeet`
after the outline; keep the deposit tile count per player and room in the miner's rectangle.

**Ore:** iron and gold: per deposit 75 % stage 4, 8 % stage 5, 17 % stages 1-3, laid in connected patches of 3-8 tiles,
independent of depth (mean stage about 3.7, ours now 4.0). Stone: 55 % stage 5, the rest patches of 2-4. Coal: keep the
gradient, rim 2, next ring 3, inside 4 (mean about 2.9, so less coal than now: a balance decision).

## Not verified

Play on the recipe's heights (mine placement, stone digging, drawing of units behind peaks) was not run. Numbers are
means over all maps, weak ones included; MapsMP alone differs by little. The outline fit is statistical.
