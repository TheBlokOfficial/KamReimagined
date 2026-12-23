# Depth on open ground and the edge of mountains

Pinned to `ebed3806`. Each fact is **[M]** measured or read in code, or **[A]** assumed.

## Sample and method

- **[M]** Hand-made, 12 maps of the installation, the ones with most good pictures in `screenshots/inspiration`: TSK07,
  A Way East, Border of Life, Decay, Isles of Sydrian, PlanktonS 12P, Crystalline Falls, Twin Peaks, TCK07,
  A War of Justice, Coastal Expedition, The Maze.
- **[M]** Generated: `mapgen --seed 1..8 --players 4` (141x141), `build/debug` binary built after `ebed3806`
  (`build/package` holds an older one).
- **[M]** Heights are in Remake units (the generator's map units; sim heights are x1.7). Step = height difference of two
  orthogonal neighbour vertices, both open ground (no rock, no water). Town = within 12 of a start (`!CENTER_SCREEN`,
  map `camera`); mountain or water = within 4 of it; wild = the rest.
- Scripts in `screenshots/generator/scripts/mountains`: `depth_relief.py <generated dir>`, `depth_limits.py <dirs>`,
  `depth_rims.py <generated dir>`, `depth_tiles.py <out.png>`; readers in `depth_data.py`.

## 1. Relief of open ground

**[M]** Height steps, median/p90:

| Zone | Hand | Generated |
|---|---|---|
| all | 4/11 | 2/6 |
| town | 4/10 | 1/3 |
| wild | 4/11 | 2/6 |
| near mountain | 4/11 | 2/6 |
| near water | 5/11 | 1/6 |

- **[M]** By ground kind there is no difference to copy: hand grass, dirt, worn grass 4/11, coal and sand 4/10;
  generated all 2/6. Per hand map the range is 4/9 to 5/13.
- **[M]** Energy by wavelength, rms of the height difference between successive masked blurs (square window, radius r):

| Band | Hand all / town / wild | Generated all / town / wild |
|---|---|---|
| single-vertex grain (finer than r=1) | 4.5 / 4.2 / 4.4 | 2.1 / 1.0 / 2.4 |
| r 1-2 | 2.7 / 2.4 / 2.6 | 1.8 / 0.8 / 1.9 |
| r 2-4 (middle bumps) | 3.9 / 3.4 / 3.4 | 2.7 / 1.3 / 2.7 |
| r 4-8 (swells) | 5.0 / 4.3 / 4.0 | 3.6 / 1.8 / 3.4 |

  Hand ground is grain first: the mean difference of neighbours (5.2) is already a third of that at 16 apart (16.7).
- **[M]** No direction: rms difference 4 apart is 13.4 to 14.4 over E, S and both diagonals; per map the largest is at
  most 1.17 times the smallest. Generated is equally isotropic.
- **[M]** A hand-made mountain's foot does not swell into the plain: open ground 1 vertex from rock lies 1.7 **below**
  the ground 14-20 away, 2-3 away 1.0 below (median of 470 mountains). Generated lies 3.5 **above**, fading out by 10
  (`footRise` 16).
- **[M]** Light (`src/render/include/kr/render/terrain_shading.hpp:27-41`, `src/render/src/terrain_shaders.hpp:128-131`,
  `:278-284`): per vertex, slope = h - (h_south + h_west)/2, light = slope/22 clamped to -1..1, brightness =
  1 +- max(0, floor(256*|light|)*1.0625 - 16)/255. A slope under about 1.4 units changes **nothing**.

| Brightness factor b on open ground | Hand | Generated | Generated town |
|---|---|---|---|
| rms of b-1 | 0.215 | 0.093 | 0.029 |
| share with b = 1 | 0.19 | 0.48 | 0.66 |
| share with abs(b-1) > 0.1 | 0.54 | 0.19 | 0.03 |
| share with abs(b-1) > 0.25 | 0.24 | 0.04 | 0.00 |
| rms of b-1 averaged over 3x3 (patches) | 0.100 | 0.055 | - |

## 2. Limits

- **[M]** Slope rule `src/sim/src/passability.cpp:154-165`, strictly below the limit on the tile's edges and one
  diagonal, twice the limit on the right edge and the other diagonal. Walking 25 (`:15`), house 18, field 25, iron or
  gold mine 25 (`src/sim/src/build_query.cpp:12-14`).
- **[M]** Hand-made soft ground still takes building: in towns 99.7 % of tiles pass 18 (99.0 % of 3x3 blocks entirely);
  elsewhere 96.7 % (87.6 % of blocks). Generated: 100 %. There is much room.
- **[M]** `limitSlopes` caps neighbouring vertices of the base ground, diagonals too, at `maxStep` 13
  (`src/mapgen/src/relief.cpp:240-271`); `held()` keeps heights within 8..74 (`relief.cpp:15-17`, `:55-64`).

## Recipe A: relief (data only, then measured)

In `assets_src/mapgen/generator.json`, object `relief`:

| Number | Now | Set to | What it does (`relief.cpp`) |
|---|---|---|---|
| `grain` | 5 | 18 | single-vertex noise, `:182-183` |
| `bumps` | 18 | 30 | 4-vertex noise, `:178-179` |
| `hills` | 24 | 30 | 13-vertex noise |
| `calm` | 70 | 100 | least strength on dry ground, `:175-177` |
| `footRise` | 16 | 0 | removes the swell round rock, `:186`; the shoulder roughness (`:171`) stays |
| `maxStep` | 13 | 16 | so that the cap does not cut the grain; still under the house limit 18 |

**[M]** Result on the same 8 seeds (a copied data directory, no code change): step 3/11 (town 3/9, wild 5/12), bands
4.0 / 2.5 / 3.4 / 4.0, rms b-1 0.210 (town 0.172), b = 1 on 0.29, abs(b-1) > 0.25 on 0.24, foot swell gone, soft ground
passing 18 still 100 % (99.9 % of 3x3 blocks outside towns), buildable share unchanged (652 per mille), 8 of 8 accepted.

A milder set (`grain` 12, `bumps` 24, `calm` 90, `footRise` 0) gives 3/9 and rms 0.155: too weak.

Optional, **[A]** not tried: the town stays a little smoother than hand towns (rms 0.17 against 0.20). Lower the calm
factor at `relief.cpp:174` from 7/10 to 1/2 and the blend at `:226` from `weight / 2` to `weight / 3`.

**[A]** Not checked: other player counts and sizes, water banks by eye, the generator's tests. The single-vertex noise
in `relief.cpp:182` is scaled by `(20 + max(rolling, calm*3/2))/200`, so `calm` also strengthens it.

## 3. Rims

**[M]** Soft or water vertices 8-adjacent to the rock, share by kind:

| Mountain | dirt | grass | water | sand | snow | coal | worn grass |
|---|---|---|---|---|---|---|---|
| hand iron | 0.42 | 0.16 | 0.11 | 0.13 | 0.08 | 0.04 | 0.01 |
| hand gold | 0.39 | 0.16 | 0.15 | 0.08 | 0.09 | 0.03 | 0.01 |
| hand stone (19) | 0.03 | 0.85 | 0.04 | 0.05 | 0 | 0 | 0 |
| generated iron | 0.05 | 0.62 | 0 | 0 | 0 | 0 | 0.33 |
| generated gold | 0.01 | 0.59 | 0 | 0 | 0 | 0 | 0.40 |
| generated stone | 0.21 | 0.79 | 0 | 0 | 0 | 0 | 0 |

(iron = kinds 21 and 26, gold = 20 and 25: barren and ore share their transition tiles. "Other" kinds fill the rest.)

- **[M]** Length of one kind along the outline, at a random point of it (vertices, median/p90): hand dirt 42/137, grass
  59/146; generated grass 126/458, worn 195/349.
- **[M]** Vertices from a rim vertex to the nearest grass (0 = the rim is grass; capped at 20), over rims of grass, dirt,
  worn grass and coal. Hand iron and gold: median 7, p90 20 or more, at least 2 on 70 %. Hand stone: 0 (97 %). Generated
  iron and gold: median 0, p90 3.

**[M]** Transition tiles (tileset sprites; ids for one, two, three rock corners):

| Pair | Tiles | Look |
|---|---|---|
| iron on grass | 188, 168, 184 | brown-orange fading into green |
| iron on worn grass | 354, 355, 356 | brown |
| iron on dirt | 191, 167, 187 | browner still (brown pixels 0.66) |
| gold on grass | 180, 172, 176 | **grey pebbles on bright green**: the grey collar |
| gold on worn grass | 351, 352, 353 | grey pebbles on olive-brown |
| gold on dirt | 183, 175, 179 | grey pebbles on dark brown |
| stone on grass | 274, 139, 138 | dark grey-olive rubble on green |
| stone on dirt | 282, 278, 277 | the same on brown |

Gold rock keeps its grey pebbles on every ground; only the ground between them turns brown. No rim kind removes them.

## 4. The `unifyRims` cause

- **[M]** True: one unbroken outline gets one kind (`src/mapgen/src/tiles.cpp:218-249`), so a stretch can be hundreds of
  vertices long and a joined massif has one rim.
- **[M]** False: a contact does not force grass. Coal is not hard (`tiles.cpp:23-25`). Stone and water have no worn-grass
  transition (`assets_src/terrain/terrain_transitions.json`), so they exclude `GrassDirt`, but both pair with `Dirt`,
  and every mountain kind does.
- **[M]** The real cause: `rimKind` (`tiles.cpp:269-304`) picks by **majority of what is already painted**, and nothing
  paints dirt at rock: `ground.cpp:63-64` paints only `GrassDirt`, only near ridge rock (`masks.barrier`), on specks;
  massifs from deposits are not in that mask. Grass wins the vote.
- **[M]** Generated outline vertices beside rock: about 42 % end in grass in outlines touching stone or water, 21 % in
  grass in iron/gold-only outlines (pure vote), 31 % worn grass, 6 % dirt.
- **[M]** False: iron meeting grass is not drawn grey. Editor shots of the generated maps show a brown edge on iron and a
  grey rubble collar on gold mountains (grey-white rock with gold veins).
- **[A]** The golden mountain with a grey collar in `screenshots/generator/coal-compare.png` and `grey-collar.webp` was
  not reproduced: the same seed rendered now shows iron with blue ore and a brown edge at that coal field. The collar
  matches the gold tiles; the pictures probably come from another run or a gold-kind rim.

## Recipe B: earth at the foot of ore mountains

1. `tiles.cpp`, `rimKind` (`:269-304`): after the `CoastSand` branch (`:293-296`), if `touched` holds `IronMount`,
   `Iron`, `GoldMount` or `Gold`, return `TerrainKind::Dirt`. Dirt pairs with all of them, stone and water, so `fits`
   cannot fail. Outlines of stone or water alone keep the vote (hand stone rims are grass).
2. `ground.cpp`, `buildGround` (`:45-68`): widen the brown apron. Before the loop, `flood` (`work.hpp:117`) the distance
   from every vertex whose kind is ore or barren ore mountain (not `Stone`). Add a value noise (`Pass::Ground`, a new
   channel 3, cell 11). Width `w = clamp((noise - 70) * 9 / 185, 0, 9)` vertices: none on about a quarter of the
   outline, up to 9 elsewhere. A grass vertex with distance <= w becomes `Dirt`, one at w+1 (when w > 0) `GrassDirt`.
   Start numbers **[A]**; target: at least 2 vertices of earth on about 70 % of ore rims, median width 5-7.
3. Order: this override goes after the `patch` choice (`ground.cpp:54-65`) and replaces the sand and speck branches
   near ore. `separateSoft` (`tiles.cpp:309-350`) already resolves the edges without a transition; rims stay.
4. Keep the `GrassDirt` speckle beside ridges (`ground.cpp:63-64`) only for stone.

Effect on play **[A]**: dirt and worn grass are soil, walkable and roadable like grass, so build and walk shares should
not change; groves near ore take the tree family of dirt ground (`ground.cpp:87-91`).

Limit: with one kind per outline, every rim that touches ore is dirt all round, sand-less and grass-less, where
hand-made rims are about 70 % dirt, 30 % grass. Stretches of both need tiles holding rock, dirt and grass, which the
renderer draws with mask layers (`src/render/include/kr/render/terrain_appearance.hpp:61-63`) but the generator
forbids (`tiles.cpp:216-217`). Step 2 already varies the apron width, so try it first **[A]**.

Check after B: `depth_rims.py` (dirt share of iron and gold rims, widths), one editor shot each of an iron and a gold
mountain, and the `mapgen` module's tests.
