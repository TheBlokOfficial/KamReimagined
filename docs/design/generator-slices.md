# Generator slices: scope of the queue

What the generator's queued slices cover; the order and state are in [status.md](../status.md). A section leaves with its
slice. All follow the [guiding idea](generator-idea.md). Screenshots named here lie in `screenshots/generator/`, kept out
of git; they show faults or craft, never templates.

A slice that draws something first reads that element's rules and best pictures in the pattern book,
`screenshots/inspiration/README.md` (157 graded views of hand-made maps by tag; `sources.csv` names the map and the place
of each, so exact tiles and heights can be read from the file).

## Pencil plan

The design and a first picture of the new core: a plan of the map as named things with tasks and relations, before any
terrain. It replaces the order of [generator-core.md](generator-core.md), which starts from one large form; its measures,
kept parts and slices are the material to rework. First the design and its review, then labelled sketches for the owner
to judge as ideas (`pencil-plan-example.png` shows the kind), at several sizes and player counts. No terrain yet.

**Things.** Settlements, roads, crossings, rivers and lakes, ranges, starting deposits, woods, open places. Each knows
its task and relations: what it bounds, carries, hides, leads to, which settlement it serves.

**Skeleton.** One to three long lines (rivers, ranges), each with a task of its own; the rest hangs on them. A line may
cut the whole map or end inside it, and not every map is cut. Such a line gives a whole even by accident, as the present generator's rivers do
(`owner-river-composition-minimap.png`), while separate spots never add up to one. A river is not required.

**Order of rank**, to be tried on sketches: settlements, roads, crossings, rivers and lakes, ranges with their mines, coal
and stone, woods, ornament. The earlier thing runs freely; the later one sees it and ends, runs along it or meets it on
purpose, with no margins to tune. What play needs ranks high, so that it never gets only what is left.

**Nothing is erased to make room.** A pass is planned before its range, which is then two ends with a gap; a river is led
straight and narrow through the spot of its bridge. A thing that finds no place sends the plan back instead of cutting
into another.

**Middle worth fighting over**, of high priority. Between the settlements lies a net of a few open places joined by
narrows, with loops: neither a field nor a corridor.

- Holding a narrow shuts one way, covers others and forces the enemy round; none shuts everything.
- Sitting at home is not the best defence: a settlement has more entrances than there are narrows further out, one of them
  reached from behind by a longer way. More entrances, not an open side, which only gives a village's people away to
  raids ([strategy](strategy.md)).
- No convenient border: every line across the net is longer, leaves a way open or lies nearer to the enemy.
- Depth between the last narrow and the first houses; ranges and woods hide where a way leads. No start sits at a crossing.
- A team stands together on its own side, never with an enemy between its players, also when no line parts the map, and at
  least one open place that is nobody's lies between enemies.
- The barrier of [#90](deviations.md#d90) runs through the middle, so both sides can take up forward places before it
  opens; its rules for crossings hold here too. Small maps may let the players' lands meet directly.
- Measured on the plan: for every narrow, how much longer the enemy's march gets when it is held and whether a way round
  is left; for every settlement, the number and width of narrows that close it at home, further out and in the middle,
  with none at home the cheapest.

**Roads lead through places**, not from town to town: past a range, through a wood, over a pass. They bend and fork, may
begin at the map's edge and end away from any settlement ([figures](../recon/generator-recon/earth-and-land.md)).

**Dead ground** gets a use in the plan, or the map is smaller. Plugging it with rock only improves the figure and gives
every map huge mountains.

Width and height are apart from the start, and maps for 8 and more players must not look like a mosaic. Further sources:
[strongest compositions](../recon/generator-recon/map-character.md),
[bridges](../recon/generator-recon/bridges.md), [rivers and ridges](../recon/generator-recon/rivers-ridges.md).

## Sea

A new thing of the plan, on the few maps whose idea has one. It is an edge of the map, one side or one corner, and is
settled before the settlements.

- At most 15 % of the map and about a quarter of its width deep. Bays and headlands within that give the coast its shape.
  There is no larger sea, not even as a rarity: without ships it is dead ground, like a huge massif.
- Room for the players is counted on the land alone; a map that gets tight without the sea's share has no sea.
- `owner-sea-too-deep-present-generator.png` shows the fault: a sea in the corner that reaches almost to the middle.

## Plan into terrain

The first version plays in the game: the plan becomes masks (`town_layout.cpp`), and the drawing stages of the earlier
generator build the terrain from them. What that version leaves open, beside the look described below:

- The earlier drawing makes every start alike: the same pair of round ore mounds and one solid coal field, although the
  plan varies them. Rivers look ruled. Both belong to [the elements](#elements-as-modules).
- A marsh is a plain dry gap in the river.
- Fords are laid three tiles wide with banks, where the plan says two. The plan caps a bridged river at 11 across, so the
  code for long bridges practically never runs: remove it or let the plan ask for one.
- Only square maps. The comparison of enemy walks with the plan and the search for leaks through a barrier are not
  there; that everybody can walk to everybody is checked.

The prototype on `feat/mapgen-core-prototype` has
usable parts: massifs with ore in their slopes, composed coasts, masks fed to the kept stages, comparison sheets
([its state](../recon/generator-recon/core-prototype.md)).

- Three stages: the plan decides; outlines are drawn on the grid in order of rank; tiles, transitions and heights come
  last for the whole map at once and decide nothing about where things are.
- Each cell has one owner, so a test catches a step that overwrites another's. Shared are only crossings over water and
  transitions between neighbours. The finished map is checked against the plan.
- A mountain is drawn with the slope its mines need; in the prototype mines bite notches into it.
- Ground and relief share one lie of the land: long ridges and hollows with a direction through a whole region, and grass,
  earth and roads that follow it. A hint, not a rule: gentler round a start, though never flat, rougher where nobody
  builds.
- Roads in the kinds the guiding idea names. The pattern book has no tag for roads: before they are drawn, collect good
  ones from hand-made maps into it, with width, edges and tiles of each kind.
- Water changes along its course. Where a river widens it holds islets, of sand or of grass and reeds, off its middle and
  unlike each other. It may run out into a shallow marsh of several winding arms that troops walk through: a wide natural
  crossing without a bridge, planned as such next to bridges and fords.
- A beach has pointed spits and stands close under a cliff, with the rock running down to the sand and a stray rock on a
  spit; the shore across the water is of another kind.
- A river that begins or ends at a range stops at its foot and never cuts into it. It comes out of a dark cave mouth in a
  face looking down the screen (pattern book 0199), down a waterfall beside the rock, or it simply meets the foot of
  the rock with no strip of ground between, level to the last row of water, with reeds and boulders over the contact. The
  last is the plain case and fits a face in any direction; the cave is rare.
- A river may dry out before it reaches the water it was heading for: it splits into thin tongues in the sand, and its dry
  bed goes on as hollows along the same course down to the lake.
- Bridges look used and grown over: the deck is dented unevenly and never one smooth slab, cobbles are broken by earth and
  worn grass, with a few pebbles and mushrooms, and bushes, dead trees or boulders stand at its corners. A wide river gets
  a long bridge with four piers whose whole deck forms an arch. The first row of water behind such a bridge follows the
  same arch, so that the water does not seem to climb to the deck.
- Bridges, still open: worn grass beside cobbles shows a straight edge, as the two have no transition, so it belongs only
  where no neighbouring vertex is cobbled; dents are fainter than on hand-made bridges.
- The ground of a bridge breaks off in a straight seam at both its ends (`owner-bridge-end-seam.webp`),
  and on small bridges also along the far parapet, whose painted cobbles meet grass (`owner-bridge-parapet-seam.webp`). Cure it where the deck
  is laid: a deck tile and its neighbour on the bank take their picture from the same ground at their shared corners. No pass
  that repairs seams afterwards; a test over many seeds looks for tiles whose shared edge differs, bridges included.
- Small things left: fords wide and cut off square, a hard shadow beside north-south bridges, one-tile tails and square
  patches in stone, a coal field ending straight at the map's edge.
## Generation time

Median and longest time in release over seeds 1-10: 8 players 1.6 and 4.2 s, 10 players 2.8 and 11.6 s, 12 players 7.5
and 42 s. The longest is four attempts, each a whole plan and a map that the acceptance then rejects. Most planner time goes
into `layQuarters`. Find why the finished maps are rejected, since a fault the plan could see costs least there, and cut
the planner's time. A match with 12 players should be ready in about 5 s.

## Elements as modules

Follows the first version that plays in the game and comes before work on looks. The plan already knows nothing of how a
thing is drawn, but the drawing is split by layer (heights, ground, trees) over the whole map, so one mountain is spread
over several files. It starts with a design note and its review.

- One module per element: mountain, river, bridge, wood, coal field, scarp, waterfall and so on. Changing one changes no
  other element and not the plan.
- An element has variants, chosen by the plan from the thing's role: a mountain with a start's ore, a worked-out one that
  only parts the land, bare rock.
- A workshop in the generator's tool draws one element alone on empty ground, many seeds side by side, so that it is
  designed without a whole map.
- Each element can be switched off.
- Every stage can stop, have its result changed from outside and run on from there, with a seed of its own, so that the
  [editor's steps](#generation-step-by-step-in-the-editor) need no rework of the core.
- Shared by all is only what must see the whole map at once: tile transitions and the smoothing of heights where
  elements meet.

## Character

[map-character.md](../recon/generator-recon/map-character.md) holds the measurement, the slices and the owner's choices:
one dominant ground of meadow and earth, then steppe, then snow. A new blind test follows.

## Mountains and barriers

To be cut anew once the core stands, because it changes what these rest on.

- The rest of the [scenes](generator-scenes.md#slices): S2, S3 and S5 to S7.
- By [rock-edges.md](../recon/generator-recon/rock-edges.md): grass at part of an ore mountain's rim, three level mine
  sites, a smaller main massif.
- [Scarps](../recon/generator-recon/scarps.md) as a border between regions.
- Coal that seems to lie on a shelf. A one-sided rock closes the field: its crest is level with the coal and its face drops
  away from it, so the eye reads the coal's side as higher although the ground is hardly raised. Measures of height
  therefore miss such places. The rock may stand on one or two sides, mostly the lower ones on the screen. Coal lying
  flat, open or at the foot of an ore mountain, is as valid; a map may hold both. Read the heights across a few hand-made
  examples first.
- An abyss as a barrier on the few maps built round it, with one kind of bridge per map; abyss deep inside big mountains;
  lava streams as a rare ornament.

## Animals

The generator's first units: it writes nature's units into the map document, whose format and editor already hold them.
Placed last, on the finished terrain, each kind only on ground it can move on, and by the place: wolves in woods and wild
land away from the starts, crabs on sand by the water, water animals in lakes and rivers.

Fish differ from the rest because they are food. They are an extra that some maps have and most do without; no start
depends on them. Where they lie within reach of a start, the balance setting decides how alike the players' shares are,
as with ore.

## Fairness and options

- A similar amount of ore and number of mine sites for every player, by the balance setting; no ore nearer to a neighbour
  than to its owner (3 players on 36 maps).
- The [player's settings](editor-generator.md#players-settings): start, balance, climate and size; the shape comes earlier, with T4 of the new core.

## Generation step by step in the editor

Last in the phase, when the generator already makes good maps. One click still makes a whole map; a map's author can then
open any step, change its result by hand and have only the later steps run again. Masks, layers and brush work follow
[the editor's design](editor-generator.md#in-the-editor); what is new is that the first step is the plan, whose things
are moved as things and not painted.

1. Plan: move a settlement, a line, a mountain, a crossing.
2. Settlements: quarters and deposits.
3. Masks: more, less or leave it to the generator.
4. Terrain: heights, ground, ornaments.
5. Brush: work by hand on top, never generated again.
