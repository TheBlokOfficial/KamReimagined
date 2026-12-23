# Map generator: scenes

Follows [generator-idea.md](generator-idea.md); details slice 4 of the [composition sketch](generator-sketch.md#slices)
and widens it from coal to rock, earth, water and trees composed together. Proposal, not yet decided.

**Goal.** A player sees one thing: a mountain that bends round its coal, earth that ties the two, water at the rock and
trees that frame the opening, with calm ground beside it. Today each pass places its own thing and they stand apart.

**Sources.** 25 pattern-book pictures judged by eye (0046, 0087, 0104, 0143, 0158, 0174, 0181, 0186, 0188, 0190, 0192,
0201, 0203, 0212, 0231, 0245, 0247, 0266, 0272, 0319, 0338, 0339, 0340, 0343, 0347). All distances are estimates to
about a tile; a view is about 27 x 20 tiles. No map file was measured.

## Relations

**Rock embraces, coal fills.** The host is the largest rock near: an arc (0192, 0190), a C with arms of unequal length
(0186), two walls with a floor between (0201, 0266), a ring with a mouth (0046), one side of a range with coal in the
bays between its spurs (0174, 0347). The coal takes the shape of the hollow, long axis along the rock. Water can host
or close a side: a river bend (0104), a headland with rock landward (0158), a lake at one end (0190).

**Always an opening.** At least one side or end stays open, about 4 to 8 tiles wide, often two (0188, 0201). It faces any
way the host leaves: down the screen is common, an end of a diagonal floor too. Tall rock south of a field hides some of
it, so that side is usually lower, shorter or farther (0188: main ridge behind, a smaller rock in front).

**Earth ties.** Coal touches only earth. Between coal and the host lie 1 to 3 tiles of dirt, sometimes 1 (0046); the rock
has its brown rim; nowhere does grass come between them. On open sides the dirt reaches 2 to 6 tiles past the coal and
then frays through worn grass into meadow. Water comes right up to rock, with no strip of ground.

**What never touches.** Coal with grass, rock, water or sand. A living tree with coal or rock tiles. Dead trees and dry
shrubs may stand on coal or its rim (0046, 0104): they are the earth's decoration, not a grove.

**What fills the gap.** Bare dirt first; a few small grey stones, stumps and dry shrubs; a pine clump at an open end. Gaps
are not filled with grass.

**Sizes.** A coal field reads as 8 to 14 tiles long and 4 to 9 broad, about 50 to 120 tiles. Its host ridge is 1.5 to 2
times as long as the field and 3 to 6 thick; a massif is 3 to 10 times the field's area. A home's 370 coal tiles are
therefore **three or four such fields, or one very large field under a very large mountain**. Today's two patches of 150
to 260 tiles are each as large as a whole view, which no host can embrace.

## Hierarchy

**One large form, then a clear step down.** In the best views the large form (range, massif, lake) covers 35 to 60 per
cent and runs off the view. One or two middle forms (coal field, second ridge, wood) cover 10 to 20 per cent each and
are about half as long. Small forms (satellite rocks of 2 to 4 tiles, a clump of 5 to 9 trees, one islet) cover a few
per cent and stand near the large or middle ones, never evenly over the free ground (0339, 0342).

**Calm ground is 25 to 40 per cent, and in one piece.** It lies away from the opening's frame and carries at most strays.
A view without a mountain may be 70 per cent calm (0212), and then the one form is diagonal and isolated.

**Lines.** Ridges are arcs and diagonals, mostly falling from top left to bottom right, parallel where several (0343).
Earth, tree lines and water repeat the direction of the ridge (0212: a pine belt follows it 3 to 6 tiles below). This
echo is much of what reads as one composition.

## Groves

**Clumps, not a spread.** A wood is 15 to 80 trees; trunks 1.5 to 2.5 tiles apart, denser at a core, with clearings 2 to
4 tiles and a ragged edge ending in singles (0231). Between woods is nothing, or a loose line.

**One kind per clump.** Pine woods are pine alone, on a dirt floor. Broadleaf mixes two or three neighbouring species on
meadow or dirt (0245, 0247). Cypresses are not a wood: they are lines of 3 to 20 along a ridge's foot, a crest, a shore
or the edge of another wood (0087, 0188, 0340).

**Position.** At the open ends of a coal floor, outside the coal (0201, 0266); on both sides of a track 1 to 3 tiles off
it, never on it (0272); round a pond (0247); up to rock (0245) or leaving 2 to 5 tiles of bare grass along it (0231).
Both are good, and a wood does one of them along the whole side.

**Today.** `buildGroves` plants each tile of a noise blot with a fixed chance and forbids neighbouring trunks
(`src/mapgen/src/ground.cpp:102-169`), which spaces trees evenly, and `pickSapling` draws every tree's species anew.

## Why coal stands apart today

The passes push it away from everything, and this breaks the owner's rule beside a mountain.

- A coal vertex is refused within 2 of any rock or water barrier (`src/mapgen/src/homes.cpp:380-387`) and about 1 to 5
  tiles from a massif (`:388`), and its growth is priced up within 9 tiles of one (`:411`).
- The dirt skirt obeys the same refusal (`:513`), so **grass is left between coal and mountain**.
- The soft ground along one outline of rock takes a single kind, usually grass (`src/mapgen/src/tiles.cpp:216-249`).

## Approaches

| | A: dress after | B: host first, coal fills it | C: many scenes drawn, best scored |
|---|---|---|---|
| Idea | lay deposits as today, then add rock, dirt and trees round each | pick or make a host, bend it, grow coal in the hollow, then earth, then trees | grow coal and rock as rivals many times, keep the best measure |
| Look | rock looks pasted on; no tie to the large forms | coal and relief are one; uses the ridges already there | unsure: a measure of beauty does not exist yet |
| Variety | medium | high: free parameters and whatever host the map offers | high in theory, drifts to what the measure likes |
| Fairness, town room | rock costs ground | rock costs ground; quota and walk distance kept and checked | same cost, harder to predict |
| Code | small | medium: one new pass file | large: trial copies of content, scoring |

**Recommended: B.** It is the only one where the mountain answers the coal and the coal the mountain, and it stays a
sequence of steps in which each reads the one before. Runner-up: A, whose rock-adding step B contains anyway. C is
rejected while no measure matches the owner's eye.

## The recommended model

**Parts.** A scene has a **host** (rock outline, water bank, or none), a **field** (the deposit), **earth**, **arms**
(rock added to the host), **frames** (groves, lines, small rocks) and **calm** (ground nothing later may fill). Every
part but the field and its earth may be empty. There are no scene types: a "C round coal" or a "meadow framed by
groves" is what values of the parameters look like.

**Order, and what each step reads.**

1. **Quota split.** The home's coal becomes 2 to 4 fields of drawn sizes, the largest nearest, within the walk tolerance.
2. **Host.** For each field, vertices about the wanted walk distance are scored by how much host lies round them: rock in
   the eight bearings, concavity, water. Draw among the best few, not the best. Massif flanks and backs count, mine
   fronts do not. No rock near means a meadow scene, not a failure.
3. **Arms.** From the bearings the host holds, draw how many more to close (0 to 4 of 8, never all), how thick (3 to 6),
   with what curve and unequal lengths, continuing the host's direction and preferring the NW-SE grain. Arms are barrier
   rock, so metal, heights and tiles treat them as the same mountain. Refused over ways, openings, home cores, stamps.
4. **Field.** Grown as now, stretched along the host instead of a random axis, rewarded for lying 1 to 3 tiles from it.
5. **Earth.** Field grown by a drawn skirt, plus everything between field and host up to 4 tiles. The whole rim of a rock
   outline that the earth touches is dirt: one outline must keep one kind, so the collar runs round the mountain, as in
   the hand-made pictures.
6. **Frames.** From the opening's bearings and the host's direction: clumps at open ends, a line echoing the ridge,
   satellites, or none. One species family per scene.
7. **Calm.** A disc or wedge away from the frames, holding off strays, woods and dirt noise.

**Free parameters,** drawn per scene and leaning on the sketch's `stone` and `rough`: field size and length against
breadth, closed bearings, arm length, thickness and curve, dirt band, skirt, frame amount and kind, calm size. Later
player preferences (fairness, climate) move these ranges and pick nothing.

**Fit to the passes.** Order: massif spots chosen, then **scenes** planned on the masks, then relief and barriers, massifs
and stone stamped, scene fields laid, ways, ground, groves.

- `homes.cpp` (887 lines): `massif()` splits into choosing its spot and stamping it, so that arms are in
  `masks.barrier` before the relief rises to them. Coal moves to a new `scenes.cpp` (host search, arms, field, earth).
  `free()` drops the barrier refusal for coal and keeps one vertex of dirt from rock; the clearance rule holds coal off
  mine fronts only.
- `Masks` gains an earth mask; the plan carries frame seeds and calm.
- `ground.cpp`: `buildGround` paints the earth mask and leaves calm quiet; `buildGroves` plants clumps from seeds (core
  and falloff, one family), gives its noise woods elsewhere the same clump form, and places timber as before.
- `tiles.cpp`: the rim vote takes dirt where the outline touches the earth mask; `separateSoft` already lowers coal that
  lacks a transition.
- `chains.cpp`: **no change for the first slices**, since scenes adapt to the ridges drawn. Later, one term in the route
  score prefers a ridge that bends and passes 12 to 25 tiles from homes, so more scenes find a real mountain.

**Invariant, tested.** No grass, sand, rock or water on any tile that holds coal; between coal and rock within 4 tiles
only dirt and coal; every home keeps at least 3/4 of its coal within reach (checked today).

**Risks.**

- **Town room.** Three scenes with arms may take several hundred tiles of a home. Arms stay outside the home's core, are
  dropped first when `buildable` fails, and the report counts arms asked and built.
- **Fairness.** One player's coal sits in a sheltered C, another's in the open. Quota and walk stay equal; shelter is not
  measured. A preference for fairness can narrow the closed bearings to a shared range.
- **Ways.** Arms can seal a way or a mouth: `accept.cpp` rejects it, and more rejects mean more attempts.
- **Sameness.** A C beside every home becomes a template. Closed bearings include 0, hosts differ by the map, and the
  contact sheet shows one crop per home over many seeds.
- **Screen.** Tall arms south of a field hide it; lower or push out those arms.
- Every seed's map changes.

## Slices

Lines read / written are estimates; each ends with crops round the coal on a contact sheet, beside the hand-made row.

| # | Slice | R / W | On the picture | Needs |
|---|---|---|---|---|
| S1 | Earth to the rock: coal may lie by rock, dirt skirt and rim reach it, invariant test | 700 / 200 | No grass between coal and mountain | none |
| S2 | `scenes.cpp`: 2 to 4 fields, host search, growth along the host | 900 / 450 | Coal lying in the bends and flanks of mountains | S1 |
| S3 | Arms; massif spots and scenes planned before terrain | 900 / 500 (may split) | Arcs, C shapes, two walls, open ones | S2 |
| S4 | Clumped groves and cypress lines, one family, map-wide | 400 / 250 | Woods with cores and clearings | none |
| S5 | Frames and calm; meadow and water scenes | 600 / 300 | Opening framed, quiet ground beside | S3, S4 |
| S6 | Satellite rocks and ridge echo; chain score toward homes | 600 / 200 | Large, middle and small in one view | S5 |

These replace slice 4 of the sketch and do not wait for its dominant element (slices 2 and 3 there), which later gives
scenes a larger host. S1 and S4 can run side by side if S4 leaves `buildGround` alone.

## Open

- Field count against coal per home: hand-made fields are small. Keep 370 tiles in 3 or 4 fields (recommended), or fewer
  tiles with richer stages, which changes the look of coal and the economy's reserve.
- May a player's coal be much better sheltered than another's? Recommended: yes by default, limited by the later fairness
  preference.
- Must a home always have a mountain to host coal? Recommended: no; meadow and water scenes are wanted.

## What the owner asks of a scene

These hold over anything above that says otherwise.

- **Layers, not blots.** Mountain, belt of earth, ribbon of coal, earth again: the coal follows the line of the mountain
  and unravels at its ends, so it reads as grown from it.
- **One sparing accent per scene.** A few bushes of one kind on the coal, patches of snow on both sides of it, or
  boulders under the rock. An accent underlines a shape and is never scattered evenly.
- **Coal keeps its belt of earth**, beside rock too, where it may be as narrow as one tile.
- **Mines may sit in a range that runs there anyway or in a small mountain made for the player**, settled together with
  the rivers and ranges so that nothing collides ([idea](generator-idea.md)).
- **One large coal field or several small ones**, following from the ground and the walk to the mines
  ([play](editor-generator.md#play)).
