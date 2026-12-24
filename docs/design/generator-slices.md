# Generator slices: scope of the queue

What the generator's queued slices cover; the order and state are in [status.md](../status.md). A section leaves with its
slice. All follow the [guiding idea](generator-idea.md). Screenshots named here lie in `screenshots/generator/`, kept out
of git; they show faults or craft, never templates.

## New core

A new design of how a map comes to be, saying plainly what is thrown away.

- First one intent for the whole map; from it places and ways: where one walks, where it is narrow and where it opens,
  what draws the eye. Only then the mountains, rivers and deposits that form those places.
- Two or three variants, and a quick picture of the layout alone, without terrain, for the owner to judge.
- Width and height apart from the start, crossings that each have a task
  ([bridges](../recon/generator-recon/bridges.md)), and maps for 8 and more players that do not look like a mosaic.
- Ground and relief share one lie of the land: long ridges and hollows with a direction that carries through a whole
  region, and grass, earth and roads that follow it. Folds are not separate bumps, and ground is not separate patches.
- A hint from hand-made maps, not a rule: land round a start is gentler, though never flat, and land where nobody builds
  is rougher, which also shows where the starts are.
- The skeleton is a few long unbroken lines: a river, a range, a road. A line that crosses the map and divides it gives a
  whole even by accident, as the present generator's rivers do (`owner-river-composition-minimap.png`), while separate
  spots never add up to one. The plan starts with two or three such lines that meet, cross or run side by side on
  purpose, and hangs the rest on them. They need not include a river.
- A pencil plan before any terrain: towns, roads, crossings, the river's course, ranges, woods and starting deposits as
  named things, each with its task and its relations (what it bounds, carries, hides, leads to, which town it serves).
  Things come in a fixed order of rank: the earlier one runs freely, the later one sees it and fits itself to it (ends,
  runs along it, or meets it on purpose), with no margins to tune. What play needs, such as room for mines, ranks high, so
  that it never gets only what is left. Three stages: the plan decides; outlines are drawn
  on the grid in order of rank, each seeing the earlier ones; tiles, transitions and heights come last, for the whole map
  at once, because they need both neighbours, and decide nothing about where things are. Nothing is ever erased to make room: a pass is in the plan before its range, which is then drawn as two ends with a gap, and a
  bridge lies over a river that was led to it. A thing that finds no place sends the plan back, which costs nothing while
  there is no terrain, instead of cutting into another. Each cell of the terrain has one owner, so a test can catch any
  step that overwrites another's; a crossing over water and the transition tiles between neighbours are the only shared
  ones.
  The plan holds no tiles and can be read, drawn with labels and rejected as a plan. Order: towns and roads, crossings, water
  through them, ranges round the roads and towns, deposits in the ranges, woods, then the use of land left over. Each
  thing is afterwards drawn as terrain to fulfil its task, and the finished map is checked against the plan.
- A middle worth fighting over, of high priority: the land between the settlements is a net of a few open places joined by
  narrows, with loops, not a field and not a corridor. Holding a narrow there counts, because it shuts one way, covers
  others and forces the enemy round; no single narrow shuts everything. Sitting at home must not be the
  best defence: a settlement has more entrances than there are narrows further out, one of them reached from behind by a
  longer way, so that a defender gains by going forward. More entrances, not an open side: open ground beside a village
  only gives its people away to raids ([strategy](strategy.md)). The barrier of [#90](deviations.md#d90) runs through the
  middle, so both sides can take up forward places before it opens; its rules for crossings hold here too. Nor is there one convenient border: the net is
  irregular, and every line across it costs something, being longer, leaving a way open or lying nearer to the enemy.
  There is depth between the last narrow and the first houses, and ranges and woods hide where a way leads. Measured on
  the plan: for every narrow, how much longer the enemy's march gets when it is held, and whether a way round is left; for
  every settlement, the number and width of narrows that close it at home, further out and in the middle, with no line
  best in everything and none at home the cheapest. Small maps may let the players' lands meet directly.
- Crossings before rivers: the spot, direction and width of a crossing are fixed with the way it serves, and the river or
  ridge is then drawn through those spots, straight and narrow for a few tiles there. The prototype still picks crossings
  on a finished river.
- Roads of earth or sand ([figures](../recon/generator-recon/earth-and-land.md)). A road leads through places, not from
  town to town: past a range, through a wood, over a pass. It bends with the land, forks, may begin at the map's edge and
  end away from any settlement, and a settlement may lie beside it.
- Dead ground is cured by the plan, which gives land a use or makes the map smaller. Plugging what is left with rock, as
  the prototype does, only improves the figure: every map gets huge mountains (14-29 % rock, hand-made about 14).
- Deposits belong to the shape of their mountain from the start. In the prototype ore, mine sites and their level ground
  bite notches into it.
- Sources: [strongest compositions](../recon/generator-recon/map-character.md),
  [rivers and ridges](../recon/generator-recon/rivers-ridges.md), `composition-reference.webp`.

## Character

[map-character.md](../recon/generator-recon/map-character.md) holds the measurement, the slices and the owner's choices:
one dominant ground of meadow and earth, then steppe, then snow. A new blind test follows.

## Mountains and barriers

To be cut anew once the core stands, because it changes what these rest on.

- The rest of the [scenes](generator-scenes.md#slices): S2, S3 and S5 to S7.
- By [rock-edges.md](../recon/generator-recon/rock-edges.md): grass at part of an ore mountain's rim, three level mine
  sites, a smaller main massif.
- [Scarps](../recon/generator-recon/scarps.md) as a border between regions.
- An abyss as a barrier on the few maps built round it, with one kind of bridge per map; abyss deep inside big mountains;
  lava streams as a rare ornament.

## Fairness and options

- A similar amount of ore and number of mine sites for every player, by the balance setting; no ore nearer to a neighbour
  than to its owner (3 players on 36 maps).
- The [player's settings](editor-generator.md#players-settings): start, balance, climate, size and shape.