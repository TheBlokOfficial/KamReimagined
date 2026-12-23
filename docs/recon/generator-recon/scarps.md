# Scarps (and lava streams): measurement and slice map

Read at main `038e0b6b` (2026-12-23); nothing built, no code changed. Sheet: `screenshots/generator/scarps-handmade.png`
(kept out of git). A scarp: a band of rock with open ground on both sides, higher on one, dropping down to the other.

## How it was measured

370 distinct hand-made maps (`load.hand_maps`). Along every column (and, for east/west faces, row) a run of 1-8 rock
vertices (stone, gold, iron mountain or ore) with soft ground on both sides, the two sides differing by 18+ height
units (33 units lift a vertex by one tile on screen), and no rock more than 12 above the higher side. Sections on
neighbouring lines join into a chain; 6+ lines count. Checked by eye: of the 48 longest, highest finds (one per map)
about 42 are scarps, the rest massif flanks, a castle or walls. The lower ranks were not checked. A diagonal scarp is
counted by both axes. Also looked through: 48 whole-map overviews of other maps and 12 lava crops.

## Numbers

| Facing (side that drops) | Chains | Maps | Chains of 12+ lines / maps |
|---|---|---|---|
| south, towards the viewer | 731 | 194 | 159 / 88 |
| north, hidden | 367 | 138 | 71 / 48 |
| east | 419 | 161 | 76 / 55 |
| west | 330 | 147 | 57 / 46 |

South-facing, p25/50/75 (p90, max) unless said:

- **Length** 7/8/11 columns (14, 36). Joined over breaks of up to 6 columns: extent median 12, p90 23, max 91.
  Visible chains of 8+ per map with any: median 2.
- **Band width** 3/4/5 rock vertices (p90 6). **Drop** 41/56/70 units, about 1.7 tiles of screen (p90 84).
- **Face** largest step per section: median 40, 85 % of sections have a step of 25 or more (unwalkable by height
  alone). All mountain kinds are unwalkable anyway (`terrain_kinds.json`), so only soft ground gets a unit through.
- **Rock kinds**: main kind per visible chain: iron mount (yellow) 41 %, gold mount (grey) 37 %, iron or gold ore
  kinds 17 %, plain stone 4 %.
- **High side**: rises gently to the lip. Height below the lip 1/3/6/10 tiles back: 0/4/13/25 units. It is back within
  a quarter of the drop in only 44 % of sections, after 7/11/16 tiles. That is 2-4 units a tile: walkable and buildable.
- **Low side**: level, slightly dished at the foot; 1/3/6/10 tiles out it is 2/5/7/9 units above the foot.
- **Ends**: where open ground lies past the end, the step left 1/2/3/4/5 columns on is 46/30/19/11/8 % of the scarp's
  drop. About half of all ends instead run into a massif or more rock (430 rock, 412 open ground, 8 water).
- **Passing**: 305 of 465 joined lines are unbroken; the rest have 1 or more breaks. Of the columns in breaks 71 % still
  hold rock (the band turns), 24 % are a walkable ramp. Units mostly go round an end.
- Scarps are 4.6 % of all rock vertices: most hand-made rock is massif, but scarps are common (200 maps have a chain
  of 8+ in some direction).

## Sheet (map, vertex)

Numbers are the sheet's; paths are under the game folder; positions are x,y. Best six:

1. `Campaigns\The Cruel King\TCK03` (18,15): a winding grey band parts a wooded, dirt-patched top from a meadow with a
   lake, and dies out into flat meadow at its right end.
2. `Campaigns\The HeritAge\THA02` (152,21): a headland over a fork of sand roads; the road runs right at its foot, so
   the drop is what a traveller passes, and it ends in a blunt low tip.
3. `MapsMP\Coastal Encounter Scored` (42,17): a horseshoe holding a high meadow open to the back, with the dirt way
   splitting under it: it turns traffic without enclosing anything.
4. `MapsMP\Canyon` (37,95): one band carries a waterfall and its pool, then turns north along a road: scarp, water and
   way are one scene.
5. `Campaigns\The Cruel King\TCK17` (102,146): a wood stands on the top, a path runs parallel below, and a second band
   across the path makes a corridor.
8. `MapsMP\No Escape` (151,54): a U-shaped bastion round a wood, over a river and its bridge: high ground that looks
   onto the crossing.

The rest: 6 `Campaigns\The Federation of Neryn\VAS09` (132,19, a near straight wall between two meadows),
7 `Campaigns\The Horror of the Feudal Vanity\HFV10` (64,156, a headland, drop 128), 9 `MapsMP\Across the Desert`
(74,163), 10 `Campaigns\The Barbarian King\TBK13` (87,106, over a beach), 11 `Campaigns\The Cruel King\TCK06` (14,89),
12 `Maps\Intermediary` (71,102, 36 columns, snow).

## Lava

- **Have it**: kind `tkLava` 29 (`terrain_kinds.json`: base tile 7, `impassableCorner`), in the editor's palette
  (`terrain_page.cpp:132`) and gizmo layer. Transitions exist only over gold and iron mount
  (`terrain_transitions.json:122-123`), so its banks must be mountain.
- **Hand-made**: 76 of 370 maps hold lava; 93 streams (12+ long, at most 6 wide) on 33 maps. Length median 17, p90 38,
  max 99. Width 3 vertices (p75 4). Banks: gold mount 80 %, iron mount 12 %. Bank stands a median 16 units above the
  lava (p10 -6, p90 49), so it often reads as a gorge. Good ones: `MapsMP\The Flaming North` (146,54),
  `MapsMP\A Way East` (159,234), `Maps\The Forbidden Land` (55,58), `Maps\Lava Valley` (104,57).
- **Rules**: nobody walks or builds on a tile with a lava corner; no tree stands there (`mapdoc/validate.hpp:19-22`).
  Nothing burns or takes damage: Remake only forbids it (`KM_Terrain.pas:1550`) and leaves it out of height averaging
  (`:1723`). Whether our renderer animates it was not checked.
- **For the generator**: an ornament inside a broad stretch of rock: a path of width 3 kept 3+ vertices inside the
  rock, ending inside it or at the map edge, so it changes no passability the plan relies on. `isHard`
  (`tiles.cpp:23`) and the separator must learn it. About 120 lines written; after scarps.

## How the generator should make scarps

| Variant | For | Against |
|---|---|---|
| **A. A form of a planned rock border** | Has a job (parts regions), openings, ways and the leak check already; narrower than a ridge, so it frees ground (hand-made 4 vertices, ridges 5-9 plus fringe) | Follows borders only; a north-south border shows its face side-on |
| B. Local relief feature, apart from the plan | Free in shape and facing; easy to drop when it does not fit | Scattered decoration: terrain that serves nothing, eats buildable ground, cuts paths the plan did not price, needs its own keep-off rules |
| C. Both | Matches the hand-made mix | Twice the placement work at once |

**Recommended: A**, with the height and rock shaping written as a function of a line and a high side, so that a later
local use (beauty spots, `Place::rough`, `plan.hpp:119`, "hills and scarps") only has to draw a line. A scarp blocks
along its face like any rock stretch; at its ends the plan's openings and ways pass, where the drop fades to a ramp.
It is chosen per closed rock stretch by the seed, never by a table: eligible when it runs more across the screen than
down it, belongs to no dominant chain, is 12+ tiles long, and has no home or water near. The high side is the north
one, so the drop shows.

## First slice

Start after `feat/mapgen-relief` (rewrites `relief.cpp` noise, adds `raiseStone` to `settleMountains`) and the coal
floor slice (`homes.cpp`) are merged. Paths under `src/mapgen/`; line numbers are of `038e0b6b` and will move.

| Where | Change |
|---|---|
| `include/kr/mapgen/plan.hpp:42` | `Material::Scarp` (a closed stretch only; chains stay `Rock`) |
| `src/work.hpp:172` | `kScarp = 3`; declare `raiseScarps` |
| `src/barriers.cpp:433 closeBorders`, `:233 cutBorder` | pick the eligible stretches, own draw (`Pass::Barriers`, new subject) |
| `src/barriers.cpp:473 rasterise` | scarp core radius 2 vertices, small swing, little fringe |
| new `src/scarps.cpp` | `raiseScarps(context, plan, masks, level)`: signed distance to the line |
| `src/relief.cpp:129 buildRelief` | call it after the home blend, before `content.under` is written |
| `src/homes.cpp:102 buildBarriers`, `:59 ridgeMetals` | mountain kind for `kScarp` too |
| `src/homes.cpp:971 settleMountains` | scarp rock gets jitter only, no fold lift; a crest would make it a ridge |
| `src/numbers.*`, `generator.json` | share, drop 40-70, rise length 16, end fade 4 |

Steps: (1) mask and choice, rock only, look at the sheet; (2) heights: high side +2/3 of the drop at the lip fading
over about 16 tiles, low side -1/3 fading over 4, both tapering over 4 tiles at ends and openings; (3) face jitter;
(4) sheet of 20 and in-game crops beside the hand-made sheet.

Traps:

- `limitSlopes` (`relief.cpp:265`) holds the ground to 16 a step, under the walk (25, `passability.cpp:15`) and house
  (18, `build_query.cpp:12`) limits: the drop needs 4+ steps, so a band of 3-4 vertices carries at most about 64 of it
  in the ground. The rest of the face comes from jitter on `height`.
- `held` clamps ground to 8..74 (`relief.cpp:55`): add the offset after it and clamp to the map's range.
- `closeEmptyMineFeet` (`homes.cpp:1011`) shaves south edges of barren mountain where a mine would fit: that is the
  visible face. A foot step of 25+ (`kMineSlope`) makes no mine legal there; count the shaved vertices.
- Every `== kRock` site must be decided: `crossings.cpp:148,229,255,371` and `ground.cpp:91,210` want scarps too;
  `homes.cpp:215,224` (massifs joining a ridge) must not. `routeWays` already avoids any barrier.
- A radius below 2 vertices lets units through rock (`plan.hpp:194`); the leak check (`accept.cpp:309`) catches it.
- Rock beside water is cut into a cliff (`tiles.cpp:125-144`): keep scarps off water in this slice.
- High ground near a town or mine front: the pads are pinned, and a scarp too close would be flattened into them.
- Editor code that switches on `Material` needs the new value (not read).
- Determinism: integers only, own draws.

Tests (`tests/mapgen/generate_test.cpp`): for seeds that drew a scarp, the median drop across its stretch is 30+, the
ground up to the lip is walkable, and it faces south; the existing determinism, leak and conditions-of-play cases stay
green. No pixel tests.

**Size**: read about 1800 lines, write about 350 (scarps.cpp 130, barriers 60, homes and others 40, numbers 30, tests
80). One agent.

## For the owner

1. Scarps only where the plan parts regions (A, recommended), or also free-standing ones from the start.
2. Lava now or later: recommended later, as a rare ornament after scarps hold up on a sheet.
3. Rock colour: as hand-made, iron or gold mount (recommended: the ridge's rule, iron mostly, gold here and there).

Scripts: `%TEMP%\claude\s\794113380260\scratchpad\scarps\` (`measure.py`, `more.py`, `shoot.py`, `contact.ps1`).
