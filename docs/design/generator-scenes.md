# Map generator: scenes

Follows [generator-idea.md](generator-idea.md). Extends [map-generator.md](map-generator.md) (run, homes, acceptance) and
replaces the coal scenes slice of the [composition sketch](generator-sketch.md#slices). Decided in
[ADR-0063](../decisions/0063-generator-scenes.md).

A **scene** settles a home's starting deposits together with the landscape round them: the mountain that carries the
mines, the coal along it, the earth that ties the two and what sets them off. Deposits fitted into finished terrain look
like stickers; a scene is planned as one place.

**Sources.** Numbers called measured come from [coal-scenes](../recon/generator-recon/coal-scenes.md),
[foundations](../recon/generator-recon/foundations.md) and [mountain-shape](../research/kam-remake/mountain-shape.md).
Numbers called proposed are starting values. Shapes and shares of a view are judged by eye on the pattern book and stay
estimates.

## Look

Examples of craft, not rules ([idea](generator-idea.md)).

- **Layers.** Mountain, belt of earth, ribbon of coal, earth again. The ribbon follows the line of the mountain and
  unravels at its ends, so it reads as grown from it.
- **The mountain rules the view.** A broad body with arms and bays, often the ore mountain itself. Coal in front of it is
  as usual as coal in a bay or along a flank; the direction of an arc comes from the host or a free draw.
- **Hollow mountains.** A mountain may rise only where a mine stands and sink into a pit behind or beside it, with an
  irregular outline and ore in only part of its rock
  (`screenshots/generator/owner-hollow-mountain.webp`, kept out of git). One form among several for S3.
- **An opening.** At least one side or end of the coal stays open. Tall rock south of coal hides part of it, so such a
  side takes a wider belt or lower, shorter rock.
- **Hierarchy.** One large form, a clear step down to one or two middle ones (coal, a wood), then small ones near them,
  never spread evenly. Tree lines and water repeat the direction of the ridge.
- **One sparing accent** underlines a shape: a few bushes of one kind on the coal, patches of snow on both sides of it,
  or boulders under the rock.
- **Groves are clumps** of one family with a denser core, clearings and a ragged edge, at a coal floor's open ends or
  along its host.

## What a scene must hold

| Subject | Contract |
|---|---|
| Earth | Coal touches only earth: every corner of a tile holding coal, and of the eight tiles round it, is coal or dirt |
| Belt at rock | Between coal and rock at least one tile of earth, usually 1 to 3 (drawn). Where an iron or gold mountain is within 4 tiles of coal, the straight line between them is all coal or dirt |
| Mine front | Its level rows are earth. Coal starts at least 3 vertices below the foot row, at a distance varied by noise, and leaves every mine site it must legal |
| Rim | Earth lies between a mountain and its coal and at the mine front, never as a ring drawn round a mountain that stands in a meadow |
| Distance to mines | Every field's nearest tile is within the map's reach L of an iron or gold mine site of its home, on foot. L belongs to the [map's character](#character-of-the-map) |
| Amount | One coal quota per map, the same for every home whatever its form. Each home has at least 340 of its 370 tiles, its own and reachable on foot; homes differ by at most 5 %, by trimming the others to the least |
| Accent | At most one per scene, never needed for the scene to stand |

The quota follows from the metals and, once it exists, the start setting (steps in
[coal-scenes](../recon/generator-recon/coal-scenes.md), section 4); the floor is then 92 % of it. A home's coal units
cover its gold plus twice its iron.

## Character of the map

Drawn once per map and shared by all its homes, so that players are treated alike without their places being copies:

- **Reach of the coal** (L): often near, sometimes further off. Most hand-made fields lie within 12 walking tiles of the
  mines, with a tail beyond; the data file bounds it.
- **Form of the coal:** a leaning towards one large field or several small ones, bent by the free ground.
- **Shelter:** how enclosed or open the deposits tend to lie.

Coal on the far side of the start from the mines means long hauls through the town, so such a place scores lower but is
not forbidden. How far homes may differ in reach, form and shelter is the balance
[setting](editor-generator.md#generator); until it exists they follow the map's character alike.

## A scene as data

One scene per home, plain integers, part of the generator's working state and not saved with the map.

| Part | Content | May be empty |
|---|---|---|
| `player` | owner | no |
| `mines` | the home's iron and gold mountains: spot, foot, ore core, front | iron, on a map without iron |
| `host` | what the coal follows: ore mountain, ridge, water or none, with the vertices of its outline | yes |
| `fields` | each: seed vertex, coal tiles, belt width, ribbon width | no |
| `earth` | vertices that stay earth | no |
| `body` | rock vertices the scene adds to a mountain | yes |
| `accent` | none, bushes, snow or boulders, with its places | yes |

A **claim mask**, shared by all homes, holds each mountain's core, foot and front, then each field with its earth. Later
choices, added rock and stone keep off claimed ground, so added rock never overwrites ore.

There are no scene types and no table of cases: a ribbon in front of a mountain or a floor in a bay are outcomes of the
ground and the draws.

## Order in a run

Homes are planned in player order, all mines before any coal, all coal before any stone.

| Step | Decides | Reads |
|---|---|---|
| 1 Plan | homes, regions, borders, ridge and river courses, element | as in [map-generator.md](map-generator.md#1-the-plan) |
| 2 Mines | whether a range passing within reach carries them or a mountain is made for the player; spot of each | plan, barrier courses, claims |
| 3 Coal | host, fields, earth | mines, one walking flood per home, claims |
| 4 Barriers | rivers and ridges keep off claims; a range that carries mines takes their metal | claims |
| 5 Body | rock added to the home's ore mountain | claims, openings, budget |
| 6 Terrain | relief, mountains, ore, coal, then stone | the scene |
| 7 Ways, ground, tiles | ways, earth and accent painted, rims | the scene |
| 8 Groves | clumps; the first timber prefers a clump at a floor's open end | earth, openings |
| 9 Acceptance | conditions of play | the finished map |

**Settled together with rivers and ranges.** A range or river that runs there anyway is used as host or as the mines'
range. Where the scene needs the ground instead, the barrier's course bends round the claim. A home for which neither
works rejects the plan, as other measures do. No barrier is thinned or opened to make room for a scene.

**Mines.** Both mountains are sought with a preference for standing near each other, since coal serves both.

**Coal.**

- A walking flood from the start over the planned barriers and mountains, capped at 45 tiles, gives every distance used
  here and in the report; coal behind a mountain counts as far.
- A field's seed is scored by walking distance to the nearest gold and iron fronts, then by the host, then by distance
  from the start. Seeds beyond L of both metals are refused. A further field is sought first at a metal that has none.
- The first host tried is the home's iron or gold mountain, front included; then standing rock or water; then open
  ground. Any side of the host will do within L; a side north of tall rock gets the wider belt.
- A field grows as a ribbon along its host, keeping its belt, and frays at the ends. It grows while the ground near the
  seed has room; what does not fit starts the next field. One large field or several small ones follows from the
  map's character and the free ground. No field is started for less than 40 tiles (proposed);
  stray lumps aside.

**Body.** The mountain's rows and flanks become a body round the exact ore core and foot by the
[outline recipe](../research/kam-remake/mountain-shape.md#recipe), median half-width about 4, with arms drawn towards or
away from the coal. Separate arms only continue a ridge or a body; alone they stay too low to read as mountain.

- Before rock is added, a flood from each region's seed to its openings is taken; an arm that cuts one off is dropped.
- Added rock has a tile budget per home that keeps the buildable floor, and shrinks per attempt. At most one scene per
  home adds rock; further fields use what stands.

## When a scene does not fit

Each step gives way to the next; the conditions of play are never traded for the look.

1. Accent dropped.
2. Added rock: arms dropped one by one, then the body.
3. Mountain: narrower and lower, closer to its neighbours; or the range instead of an own mountain, and the other way
   round.
4. Coal: the next host, ending in open ground; then smaller and more fields. L is not relaxed.
5. Plan candidate rejected (no room for the mines, or for the quota within L).
6. Map rejected by acceptance, then the next attempt, as in
   [map-generator.md](map-generator.md#7-ground-groves-and-acceptance).

## Determinism

- The same seed and settings give the same scenes and map. Integers only; ties broken by vertex index; no iteration over
  hashed containers.
- Draws come from a new `Pass::Scenes`, added at the end of the enum so that other passes keep theirs, with a subject
  range per player wide enough for every field and arm.
- Every seed's map changes.

## Variety and cost

- Parameters drawn per scene, leaning on the sketch's `stone` and `rough`: belt, ribbon width, field length, arm count,
  length and curve, accent. Player preferences later move ranges and pick nothing.
- The report gives per map each scene's host, the rock bearings round it, opening direction, field count and sizes, and
  walk to the mines. Over 50 maps no combination of host, opening side (of 4) and one or several fields holds more than
  a fifth of the scenes (proposed). A report line, never a quota.
- At 256 with 12 players, at most 15 % more time per map (proposed), from `mapgen --stats` in release on an idle
  machine.

## Tests

On the four settings of the existing transitions test unless said otherwise; a violation count is zero. Each is added by
the slice that makes it true.

1. Earth, as in the table above.
2. Coal to iron or gold rock within 4 tiles: only coal and dirt between.
3. Quota floor, 5 % between homes, coal covers the metals **per home**.
4. Every field within L of a mine site of its home, on foot.
5. Every opening is reached from both its regions (acceptance fails otherwise); no leak.
6. At least 3 legal sites per metal and no idle mine site, seeds whose mountain has a bay included.
7. `[slow]`: acceptance stays at 92 % or more and the average number of maps built rises by at most 0.3 (proposed).
   Neither is lowered to fit a slice.

Arm count, curve, clump density and composition shares are not pinned.

## Slices

Lines read / written are estimates. Each ends with a contact sheet of crops round the coal, one per home over at least
12 seeds not chosen for beauty, beside hand-made ones.

| # | Slice | R / W | On the picture | Needs |
|---|---|---|---|---|
| S1 | Coal floor at the player's ore mountain | 1700 / 350 | One brown floor from the mountain's foot through the coal into meadow | none |
| S2 | Scenes planned with the landscape: claims before rivers and ridges, a range carries the mines, mines near each other | 1500 / 400 | No mountain or coal squeezed between barriers; mines in ranges as well as own mountains | S1 |
| S3 | The mountain's own shape: body by the recipe, arms or a bay, opening check, rock budget | 1900 / 500 | A large bent form ruling the view | S2 |
| S4 | Clumped groves, one family, map-wide; clumps at a floor's open end | 500 / 250 | Woods with cores, openings framed | none |
| S5 | One accent per scene | 500 / 200 | A shape underlined by bushes, snow or boulders | S1 |
| S6 | Ridges and water as hosts; chain score towards homes | 900 / 300 | Scenes that are not at a massif | S2 |
| S7 | Satellite rocks, lines of one tree species along a ridge | 700 / 250 | Middle and small forms | S3, S4 |

### S1: coal floor at the ore mountain

The mountain keeps today's shape and placement; only the coal and the ground round it change.

**Scope.**

- Order: massifs, coal, stone.
- A walking flood per home; field seeds as under Coal, with the own ore mountain as the first host and open ground as the
  fallback.
- Coal may take the front of a mine from the third row on and lie beside the massif; the clearance and pricing that push
  it away from massifs go; one vertex of earth from rock stays.
- Front rows are earth.
- The ribbon follows the mountain's outline; field count and size follow from the room.
- Equal quota per home; acceptance counts coal per home by walking; the report prints fields, sizes and walk to mines.
  L and the floor are generator data. Until S2 rejects plans, a home whose quota does not fit within L fails
  acceptance.
- Tests 1 to 4, 6 and 7.

**Done when.**

- The tests pass.
- Over the sample of [coal-scenes](../recon/generator-recon/coal-scenes.md), section 1, the spread of the walk from the
  mines to coal resembles the hand-made one, and on maps with a near reach the coal lies at the mountain's foot.
- The sheet is accepted by eye.

**Leaves for later.** Planning before barriers (S2), the mountain's shape (S3), groves (S4), accents (S5), other hosts
(S6).

**Where it lands.** `src/mapgen`: coal in `homes.cpp` (moving to `scenes.cpp` once scenes are planned, S2), counting in
`accept.cpp`. Code map: [coal-floor-map](../recon/generator-recon/coal-floor-map.md).

### Before later slices

- S2: map how a barrier's course can bend round a claim.
- S3: acceptance prints each home's buildable tiles also when it passes, which sets the rock budget; count outlines that
  hold both rock and water again (today 0 of 12 generated maps). If over 1 map in 10 carries dirt more than 15 tiles
  from its scene along such an outline, a stretch rule is designed first (proposed).
- S5: check that snow has clean transitions to earth and that an object on a coal tile leaves it minable and walkable.
- S7: tree planting needs a way to name the species.

## Not covered

- Water meeting rock with no strip of ground: the tile passes open ground along such a contact beside soft ground.
- Fairness of shelter: it follows the map's character but is not measured, so homes may still differ.
- Calm ground: the sketch's calm places cover it.
