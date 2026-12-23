# Rock edges: faults the owner reported in generated maps

Diagnosis only. Paths under `src/mapgen/src/` unless given. Generated: 36 maps of the release build of 2026-12-23 22:19
(seeds 1-36, 2/4/6/8 players; points 2, 3, 6 figures from seeds 1-12 where marked *12*). Hand-made: 370 maps.
Scripts (session scratchpad `rock/`): `measure.py`, `m2.py`, `m3.py`, on `screenshots/generator/scripts/mountains/load.py`.
Widths and gaps are in vertex steps.

**Collision with the coal-floor work:** points 4 and 5 touch `homes.cpp` and `accept.cpp`; point 2 touches `rimKind`,
`keepEarth`, `separateSoft` in `tiles.cpp`. Points 1 and 5 change `separateHardTile`, probably free. Do them after it.

## 1. Blue band along a barren mountain

**Cause.** `tiles.cpp:151-156` (`separateHardTile`): on a tile with soft ground and two rock kinds, every rock vertex
takes the best one's kind **and rank**. An ore vertex under a deposit ranks highest (`:75-83`), so `Iron` passes to its
`IronMount` neighbour, which then ranks high enough to pass it to the next tile. It runs along the whole foot (and any
soft edge) from one deposit. Interior tiles are exempt (`:148`, Iron/IronMount has a transition).

- Rim vertices of generated maps with ore kind and no deposit: 31,548 against 21,493 rim mount vertices; inside: 3,931
  against 160,967.
- **A picture only.** Mining reads the deposit layer; 7 of 6,719 barren-shaped foot tiles hold one. The blue is the
  `Iron` rock tiles (148-151, 259, 260) and `Iron`/`IronMount` ones (328-330). Gold does the same with gold specks.
- Hand-made barren foot: iron ends in tile 167 (earth) or 168 (grass), gold in 175 or 172. Rim vertices grass/earth:
  iron 31/32 %, gold 36/30 %, rest snow, sand, water, abyss.

**Fix** (one with point 5). In `separateHardTile`, never pass an ore kind on. `Iron` + `IronMount` (and the gold pair)
on a soft tile are one rock: leave them (the renderer draws three kinds with layers, `render/src/terrain_appearance.cpp:406`).
Between different metals or stone, convert only vertices under no deposit, to the winner's **barren** kind
(`Iron` -> `IronMount`), with a barren rank; where both sides hold deposits, open one vertex to earth.
Traps: the loop must still end (each change goes one way); three-kind tiles look different from a transition, check by
picture; the transitions test may count them. Read 250 / write 60.

## 2. Earth ring, straight edges, green strip

**Ring: several steps at once.**
1. `tiles.cpp:339-346` `rimKind`: every outline touching iron or gold is earth, never grass (a choice against a grey
   collar). `:313-316`: an outline reaching coal earth is earth whole; `:283` one kind per connected outline.
2. `ground.cpp:86-103`: an apron of 0-5 vertices of earth round ore rock (noise, narrowed near towns).
3. `homes.cpp:669-726` `bareEarth` and `tiles.cpp:219-251` `keepEarth`: coal earth run up to the rock.
ADR-0058 plays no part: the stored ground under a mountain does not draw.

**The tile set does not need earth:** iron and gold rock have direct transitions to grass (188/168/184, 180/172/176).

| rim of the body | grass hand / ours | earth+worn hand / ours | earth width 10/50/90 hand | ours | rim vertices touching grass, hand / ours |
|---|---|---|---|---|---|
| iron | 31 / 0 % | 33 / 100 % | 0/1/>8 | 1/2/>8 | 48 / 0 % |
| gold | 36 / 0 % | 30 / 100 % | 0/0/>8 | 1/2/>8 | 54 / 0 % |
| stone | 90 / 3 % | 3 / 97 % | 0/0/0 | 1/2/>8 | 96 / 3 % |

Half the hand-made iron and gold mountains have at least 20 % of their rim on grass; none of ours.

**Green strip** (`owner-green-strip.webp`): `ground.cpp:97-101`. Worn grass within 2 vertices beyond the apron is
repainted **grass**, so a band of fixed width is cut between the apron and the worn patch behind it. It follows the
distance to a straight foot, hence level edges and square steps. Of 300 foot rows 9+ wide (*12*), 195 show
earth-grass-earth across 4+ columns (not all from this line; coal earth counts too).

**Straight edges:** the massif's straight foot (point 4); `ground.cpp:28-33` octagonal distance with a width clamped flat
at 0 or 5 over large areas; `keepEarth`'s square 7x7 neighbourhood; `bareEarth`'s 4x4 block per coal tile.

**Fix.**
- `ground.cpp:97-101`: the worn patch merges, `kind = Dirt` instead of `Grass`, so earth ends on the patch's own noisy
  edge. `separateSoft` already settles worn/earth/grass triples.
- Apron: add fine noise to `reach` and let `width` reach 0 along real stretches.
- `rimKind`/`unifyRims`: choose per stretch (noise along the outline), grass on roughly a third to a half of ore rock
  and most of stone, earth where apron or coal reaches. Adopted, although it brings part of the collar back.
- Traps: a grass/earth switch on the rim makes a three-kind tile (layers, or step it where a transition exists);
  tests expecting earth between coal and rock must hold; `rimKind` collides with coal work.
- Size: strip 80 / 5; ring 300 / 80.

## 3. Huge mountains

| | rock+abyss share 10/50/90/max | largest body 10/50/90/max |
|---|---|---|
| ours (36) | 16/31/38/39 % | 3/14/20/25 % |
| hand (370) | 5/14/27/89 % | 0.5/2.4/10/86 % |

**Decides it:** `sketch.cpp:286-288`: the dominant element takes 100-230 per mille of the map (less with many players),
grown at `:294`, stamped at `:394-401`; `chains.cpp:359` main ridge 13-17 wide joins it. `homes.cpp:86-99` makes the
largest body always iron.
**Fix:** draw `share` from about 50-140 and narrow `mainRidgeWidth` (`assets_src/mapgen/generator.json`); judge on a
sheet. Changes every seed; chains and layout tests may move. Read 200 / write 10.

**Abyss (owner's idea).** Known to us: `TerrainKind::Abyss` 22 (`src/sim/include/kr/sim/terrain_kind.hpp:33`), editor
brush (`src/game/src/editor/terrain_page.cpp:132`), impassable and unbuildable (`impassableCorner`,
`assets_src/terrain/terrain_kinds.json:25`). Transitions: to iron (53/50/165), gold (346-348), water (245);
**none to stone or soft ground**. Solid tile 245.
- Hand: 71 of 370 maps use it (share of those 0.1/0.8/28 %); 33 frame it with ore rock. Rock between it and open ground
  2/4/8 vertices (10/50/90). Height against neighbours: median equal (-31 to +11). 13 % lies within 3 of the map edge.
- Generator needs: a pass after `separateKinds` turning iron/gold vertices deeper than about 4-6 inside a body into
  abyss, heights kept; never beside stone, deposits or soft ground. `isMount`, `mapdoc` `isMountainKind`, acceptance and
  groves must be checked for treating it as neither rock nor ground. Read 500 / write 120. A small slice.

## 4. Flat fronts of starting mountains

**The rules** (`assets_src/houses/houses.json:8-9`, `src/content/src/mine_sites.cpp:18-28`,
`src/sim/src/build_query.cpp:93-101`): **iron mine 3 tiles wide, gold mine 2, one row each.** Per footprint tile: both
top vertices that metal (ore or barren), both bottom vertices roadable kinds, corner height spread under 25, object
removable. Ore must lie in the miner's area (iron 7 left, 11 up, 5 right, 2 down; gold 7, 11, 6, 2).

**What makes the front straight** (`homes.cpp`, `Depositor::massif`): `:245-264` row 0 is exactly `x..x+foot`
(`ironFoot` 11, `goldFoot` 8 tiles); `:240,279-280` one height; `:289-316` five or more flat rows in front;
`:989-991` (`settleMountains`) keeps the first ring on that level.

| per mountain (vertex bodies of 40+) | site positions 10/50/90 | legal run 50/90 tiles | longest straight foot 50/90 |
|---|---|---|---|
| iron hand / ours | 0/1/5, 0/9/9 | 1/4, 11/11 | 3/5, 11/11 |
| gold hand / ours | 0/2/7, 0/7/9 | 1/3, 8/8 | 3/5, 8/8 |

Positions overlap and include every mountain, barren ones too; acceptance asks for 3 per metal (`accept.cpp:187-209`).

**Fix.** A foot profile instead of one row: 2-3 level stretches (iron 3 tiles, gold 2; one of them 4-5 so that three
positions survive, or each stretch counts once and `mineSites` stays 3 with 3 stretches), each at its own row and
height, 1-3 rows apart, the foot between them bent with free heights. Change `massif` (`inside`, `ores` and the front
flattening become per column) and the `fill` window's lower edge; `settleMountains` already follows `under`.
Traps: a footprint needs its top vertices in one row, so only stretches must be level; `closeEmptyMineFeet` cuts
vertices afterwards; `limitSlopes` must not tilt a stretch; acceptance rate must not drop; collides with coal work.
Read 450 / write 120.

**Against S3** (`docs/design/generator-scenes.md:181`): S3 builds the body "round the exact ore core and foot"
(`:117-118`), so it would keep the straight front. Do this as its own small slice before S3; S3 then takes the profile.

## 5. Gold rim round a stone deposit

**Cause.** The same lines as point 1: gold under a deposit (rank `3*256+25`) outranks stone (`3*256+19` or barren
`256+19`), and `:151-156` converts without looking at deposits, so gold runs along the stone patch's soft outline.
What lets them meet: `homes.cpp:372-400` `free` keeps stone 0-5 vertices (random) from massifs only, and nothing from
ridge rock (the mount/barrier check at `:385-393` is for coal alone).

- Stone deposit tiles with a gold or iron corner: 1,129 of 15,480 (7.3 %; hand 1.4 %).
- Stone bodies (6+ tiles) with iron or gold within 2: ours 96 of 185 (52 %), hand 389 of 2,125 (18 %). Gap 10/50 ours
  0/2, hand 1/7.
- Quarryable: yes by the rules, digging asks only for a stone deposit (`src/sim/src/stone_dig.cpp:90-95`). How a dug
  tile with a gold corner looks afterwards is untested.

**Fix.** Outline step as in point 1. Gap: in `free`, stone and coal keep **3 vertices** from any rock of another kind,
barrier ridges included (relax in the last seed draws rather than fail). Hand maps do touch in about one case in ten, so
this is a rule for start deposits, not for the whole map. Traps: less room for stone on tight homes, watch acceptance
and buildable floor; collides with coal work (`homes.cpp`). Read 150 / write 25.

## Order

1 and 5 together (one function, most visible), the strip line of 2, then 4, rim grass of 2, 3, abyss.

## Decided by the owner (2026-12-23)

- Between a third and a half of an ore mountain's rim meets grass directly.
- The main feature takes 5 to 14 % of the map.
- Abyss deep inside big mountains, as a slice of its own.
- Three level mine sites per metal; the rest of the foot is free to bend and rise.
