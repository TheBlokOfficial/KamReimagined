# Generator slices: scope of the queue

What the generator's queued slices cover; the order and state are in [status.md](../status.md). A section leaves with its
slice. All follow the [guiding idea](generator-idea.md). Screenshots named here lie in `screenshots/generator/`, kept out
of git; they show faults or craft, never templates.

## Small objects

Seen close up, the maps are empty: hand-made maps hold 65-95 small objects per 1000 tiles, ours none
([measurement](../recon/generator-recon/map-character.md)).

- Bushes, stones, stumps, dead trees, mushrooms and reeds where they have a reason: at a wood, under rock, by water. The
  middle of a meadow stays calmer.
- Single trees thin out at the edge of a wood.
- Nothing takes building ground from a town.

## Visible seams

Marks of the machine that do not depend on the core. Causes of the first three:
[rock-edges.md](../recon/generator-recon/rock-edges.md), points 2, 1 and 5.

- A thin line of grass between a mountain's earth and the meadow's earth, and earth with straight edges
  (`owner-green-line.webp`).
- A band of ore specks along the foot of a barren mountain.
- A deposit that grows its rim round a neighbouring one (`owner-gold-stone-clash.webp`); different deposits keep a gap.
- Coal that looks cut out by the mountain, at an even distance round it (`owner-coal-cut-by-mountain.webp`): it should
  lie to one side, meet the rock unevenly and fray at its ends. It is also too pale: 2.2 units a tile, hand-made 2.6.
- Hard dark banks on some rivers.
- Folds of the ground too faint; their strength should differ between maps. `owner-remake-random-map.webp` is a model for
  grain and detail only, not for composition.

## New core

A new design of how a map comes to be, saying plainly what is thrown away.

- First one intent for the whole map; from it places and ways: where one walks, where it is narrow and where it opens,
  what draws the eye. Only then the mountains, rivers and deposits that form those places.
- Two or three variants, and a quick picture of the layout alone, without terrain, for the owner to judge.
- Width and height apart from the start, crossings that each have a task
  ([bridges](../recon/generator-recon/bridges.md)), and maps for 8 and more players that do not look like a mosaic.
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