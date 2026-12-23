# Map character: what hand-made maps do, and how to give a generated map one

Measured 2026-12-23 on 370 distinct installed maps (358 without placeholders and tile showcases) and 15 generated ones
(seeds 1-15, 128-256, `mapgen.exe` of that day). Sheets (not in git): `screenshots/generator/character-handmade.png`
(groups, passages, ours) and `character-closeup.png`. Shares are of vertex kinds on soft ground (no water, rock, coal)
unless said otherwise. Groups were set by thresholds on those shares, then checked by eye on overviews of all maps.

## Groups

| Group | Maps | Ground (median) | Trees per 1000 land tiles: broad / pine / palm and savanna | Small objects |
|---|---|---|---|---|
| Meadow (green >= 55 %) | 32 % | green 67, earth 24 | 11 / 5 / 2 | 76: stones, stumps, water plants, mushrooms, flowers |
| Meadow and earth, mottled or split | 26 % | green 44, earth 41 | 6 / 8 / 2 | 90 |
| Earth and pine, the tundra look (earth >= 55 %) | 11 % | earth 71 | 4 / 10 / 0 | 95, more deadwood |
| Dry: steppe and sand (grass-sand + sand >= 30 %) | 7 % | dry 57 | 1 / 0 / 8 | 75: bushes, cactus, deadwood |
| Snow in places (10-40 %) | 10 % | earth 39, green 33, snow 18 | 6 / 8 / 1 | 77 |
| Winter (snow >= 40 %) | 11 % | snow 64, earth 28 | 0 / 10 / 0 | 65: deadwood, no flowers or bushes |
| Novelty | 3 % | | | |

- "Forest" is not a group of its own: no map passes 60 trees per 1000 tiles (median 16, p90 29). It is large woods on
  meadow or earth.
- The second ground follows no single thing: about half of it lies more than 3 tiles from rock, water, trees and coal,
  and near each of these it is about as common as soft ground in general. It is large areas of its own, frayed into many
  small patches (30-75 patches per 10 000 vertices, median 3-4 vertices).
- One zone holds 70 % or more of the soft ground on 26 % of maps.

## Passages

A directional passage (the share of one of two zones falls from >= 75 % to <= 25 % along one of 8 axes) is on 98 of
358 maps (27 %). Widths are from 8-tile bins, so nothing below 24 can show.

| Pair | Maps | Width in tiles, p25 / median / p75 |
|---|---|---|
| earth - meadow | 35 | 32 / 48 / 88 |
| earth - steppe | 23 | 24 / 24 / 40 |
| meadow - snow | 22 | 24 / 24 / 40 |
| meadow - steppe | 9 | 24 / 24 / 32 |
| earth - snow | 9 | 56 / 64 / 72 |

- Snow lies at the top (north) in most meadow-snow passages, and 3-5 height units above the ground it passes from.
- The boundary is ragged (islands of each in the other), crosses open ground, and is seldom drawn by rock or water.
- Snow and dry sand share a map on 35 maps at over 1 % each, 15 at 3 %, 7 at 8 %. None is a direct passage: they lie on
  opposite sides with about 50-60 tiles of earth, meadow or sea between (Babylon, The Last Port), or an inlet (TSK07).
- A cold sea has no sand beach. Shores of winter maps: ice 52 %, earth 25, rock 12, grass 6, coast sand under 1.
  Meadow shores: grass 69, rock 14, coast sand 6. Dry shores: grass-sand 31, coast sand 26.

**Recommended widths.** A step between neighbouring climates: 32 tiles (never under 24), 48 for earth-meadow; each
climate needs about 48 tiles of its own. So 128: one climate, or one step (48+32+48). 192: one step with room, the far
climate may take a third of the map. 256: at most two steps (snow - earth - meadow, or earth - meadow - steppe).
Snow to sand needs three steps, about 4x48 + 3x32 = 288 tiles, more than any map: the owner's rule follows.

## Strongest compositions

Chosen by eye across the groups; a sample of what to aim at, not templates.

| Map (size) | What carries the composition |
|---|---|
| TCK07 (175) | Snow gathers round a moated castle at the top, and one road climbs to its gate from the green south between a grey range and a yellow wall. |
| OER07 (255) | A broad yellow massif lies diagonally across the middle and parts the snowy northern shore from the meadow and river loop of the south. |
| The Last Port (255) | A sea map read north to south: iced islands, an earth and meadow mainland with a walled port, yellow steppe peninsulas. |
| TSK16 (159x175) | A horseshoe of ridges encloses a dark earth basin with one grey spine, snow outside it to the north, open meadow to the south. |
| Atoll (95) | Rings on one centre: sea, cliff wall, steppe, meadow, lake, and a crater island that the eye meets first. |
| TSK12 (143) | One broad river with a single bridge splits a yellow steppe, with grey rock groups on both banks answering each other. |
| Last Fight for Oasis (95) | A single diagonal road crosses the savanna between two ponds, framed by dark ridges parallel to it. |
| Hammerheart (255) | A frozen branching sea cuts the land, snow lines every shore, and green survives inland, so the water reads at once. |
| AED07 (95) | A white basin inside an earth rim, with one branching grey mountain in the middle. |
| OER16 (127) | Long fingers of land reach into an open sea on one side, the other side is calm meadow and woods. |
| The River (159) | One wide winding river with one bridge, yellow cliffs closing the far end, a pale road leading in. |
| TSK07 (127) | A sea inlet with one bridge; a sand spit hooked by a ridge on one side, a snow hill on the other. |

**In common.** One large form that reads from far away (range, sea, river, ring, castle), and the rest gives way to it;
one climate, or a second one kept to one side and explained by the form; large calm areas, frayed only at their edges;
one or two ways or crossings that lead the eye; trees that change with the ground.

## What separates ours from them, in order of effect

1. **No ground dominates and nothing has a place.** Soft ground is earth 55 %, meadow 45 % (base is grass on 8 maps,
   earth on 7), mixed evenly by noise and rock rims. No passage, no snow, no steppe. The second ground is one connected
   net (13 patches per 10 000 vertices against 30-75), seen as wet blots.
2. **No small objects at all**: 0 per 1000 land tiles against 65-95. Close up the ground is bare paint.
3. **Trees do not tell the climate**: broadleaf 5.8 and pine 5.6 everywhere; hand-made winter is 0 / 10, meadow 11 / 5,
   dry is palms and savanna trees.
4. **Rock is the loudest thing**: 29 % of vertices against 14 %, so every map is first a map of yellow massifs.

## Limits of play

| Ground | Fields (corn, vine) | Roads, houses | Trees a woodcutter fells | Hand-made use |
|---|---|---|---|---|
| Grass, moss, pale grass | yes | yes | broadleaf | 51 % of mission corn fields, 76 % of vineyards |
| Grass-sand 1-3 | yes | yes | 2-3: palm and savanna; 1: broadleaf | 20 % of corn fields |
| Grass-dirt, dirt, gravel | yes | yes | pine | 25 % of corn fields; 44 % of pines stand on dirt |
| SnowOnGrass, SnowOnDirt | yes | yes | broadleaf, pine | winter's soil |
| Snow, deep snow | no | yes | none planted | |
| Coast sand | no | yes | none | |
| Sand | no | no | none | scenery |

Deadwood, bushes and cactus are not timber.

- **Fertile starts.** Within 18 tiles of a start, soil is a median 77 % of land on ordinary maps, 74 % on dry, 57 % on
  winter (p10 11 %). Winter starts: snow 26, SnowOnDirt 23, dirt 14, grass 8, rock 12. Dry: grass-sand 45, grass 17.
  So a winter town stands on SnowOnDirt or earth and a dry one on grass-sand, never on snow or sand.
- **Transitions with ready tiles** (`terrain_transitions.json`; computed layers can draw other pairs, less well).
  Snow: grass or dirt - SnowOnGrass - SnowOnDirt - Snow - deep snow; Snow also meets ice. Water meets no snow kind.
  Coal meets SnowOnDirt, not Snow; stone and ore meet both. Sand: grass - GrassSand1/3 - GrassSand2 - Sand; coast sand
  meets grass, dirt and GrassSand2/3; dirt meets no grass-sand; water and ore meet GrassSand2 only of the dry kinds.
- **What the generator lays today**: grass, grass-dirt, dirt, coast sand, coal, rock, water. `tiles.cpp` knows only
  those: `rimKind` chooses among grass, grass-dirt, dirt, and `separateSoft` lowers everything towards grass.

## How a map gets its character

| Variant | How | Against the guiding idea |
|---|---|---|
| **A. Temperature and moisture fields** (recommended) | The seed draws a centre and a span on both; temperature falls towards one edge and with height, moisture rises near water. Ground, trees, small objects and snow are read from the two values at each place. | Continuous, no types, the land explains it, unusual maps arise by themselves. Needs limits on the span. |
| B. One warmth value per map plus noise | One number picks the mix, noise places patches. | Simple and gives dominance, but patches still have no reason and there is no passage. |
| C. Named climates drawn from a list | Meadow, winter and desert recipes. | A table of map types: against the idea. Reject. |

**A in brief.**

- Character: `t0` (centre), `tSpan` with a direction, `m0`. The player's cold / temperate / warm setting moves `t0`.
- The span is limited by size, from the widths above, so snow and sand cannot both occur.
- Coldest to warmest: snow, snowy earth, earth with pine, meadow, grass-sand, sand. Dryness pushes meadow to earth in
  the cool half and to grass-sand in the warm half.
- One dominant ground (60-80 % of soft ground); the second lies where the fields say (higher, further from water,
  towards the cold edge). Fine noise only frays its edge.
- Trees follow the ground (`buildGroves` already takes a wood's family from it). Small objects come from the `byKind`
  lists of `assets_src/objects/object_groups.json`, clumped, about 60-80 per 1000 land tiles.
- Snow: from temperature plus height, so it starts on rises and the far (north) side and ends in islands. Share where
  it is only an accent: 8-15 %.

## Slices

| # | Slice | Change | Traps | Lines read / write |
|---|---|---|---|---|
| 1 | Climate meadow - earth, visible over the whole map | `t0, m0, span` in the plan's character (`Pass::Character`), `generator.json`, `numbers.*`; `buildGround` (`ground.cpp:59-114`) maps plain grass to the field's kind in place of `dirtBias` noise; `rimKind`, `separateSoft`, `tiles.cpp:136,299` aim at the local base instead of grass | Homes and relief write grass meaning "plain" (`relief.cpp:223`, `homes.cpp:278,307,700,738,1021`): keep that until `buildGround`. Lowering towards grass eats an earth base. `crossings.cpp:59-61,550` list soft kinds. Integers only | 900 / 300 |
| 2 | Small objects by ground | New pass after `buildGroves`, own `Pass` value at the end of the enum, data from `object_groups.json` | Keep them off deposits, mine fronts, openings and town cores; only removable, non-blocking objects (houses need it) | 400 / 150 |
| 3 | Dry end: grass-sand | Extend the field mapping, sand trees, bushes and cactus; rims and shores for GrassSand2 | No dirt - grass-sand tile: go through grass or coast sand. Sand takes no road: scenery only, off ways | 600 / 250 |
| 4 | Snow | Snow kinds by temperature and height, chain SnowOnGrass - SnowOnDirt - Snow; pine and deadwood; ice or earth shores | No water - snow or coal - Snow tile. No coast sand on a cold shore (`ground.cpp:89-90`). Towns on SnowOnDirt for soil; `accept` soil floor | 800 / 350 |

Each slice ends with a sheet. Tests: determinism and the existing acceptance over the extremes of `t0` and `span`.

## For the owner

1. How often each character? Recommended: about as hand-made, half green, a fifth earth, a tenth dry, a fifth snowy.
2. Bare sand (no roads, no fields) as ground: recommended only as scenery, never a map's base.
3. Keep the cold / temperate / warm setting: recommended yes, it only moves `t0`.
4. Rock at half the present area: recommended yes, but it is barrier work of its own, not part of these slices.

Not covered: composition of ways, open and closed places; character alone does not give it.

## Decided by the owner (2026-12-23)

- The player sets the map's temperature with a slider from cold to warm, or leaves it to chance.
- Left to chance: about half of the maps green, a fifth earth and pine, a fifth with snow, a tenth dry.
- Bare sand is scenery, never a start.
- Rock takes about half of its present share.
