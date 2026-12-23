# Composition of hand-made KaM Remake multiplayer maps

Layout only; the numbers are in [map-statistics.md](../tech-stack/map-statistics.md).

## Method and limits

- 18 `MapsMP` maps with economy, 2-12 players, rendered top-down by a throwaway script (vertex kinds from `tiles.json`
  and map layers, height shading, trees, roads, starts and houses from `.dat`). The script and
  the pictures were not kept.
- **[S]** seen in the render, **[D]** from the map's description, **[I]** inferred. Teams are [I] unless marked [D].
- Decorative objects are barely visible and custom tiles are coloured only by walkability, so small ruins may be missed.
  Bridges and ruins are identified by shape. Walk distances and choke widths were not measured. The selection
  leans to maps with a visible idea.

## Maps

Each: starts; separators and crossings; contested places and landmarks [S]; symmetry; idea [I].

- **Horseshoe** (2): top left and right; a rock spur from the top splits them, the only way is round its foot; sea and
  sand in the south; contested open meadow. Mirrored. Idea: a U-shaped duel.
- **Border Rivers** (4): one per corner; broken river arms and snow massifs cut the map in quarters; dirt tracks join
  in a central crossroads ringed with coal, iron and gold. Roughly rotational, hand-varied. Idea: the riches are on the
  roads between you.
- **Blood and Ice** (3 [D]): T of three islands; sea between, narrow ice causeways; all deposits form a ring on each
  island's inner shore. Near-symmetric. Idea: three castaways with thin necks of ice.
- **Golden Cliffs** (6): three per side; many short gold ridges and river pieces, two bridges, a ruin-like bridge in the
  centre; coal frames the map edge. Near-mirrored in topology. Idea: a maze of small cliffs, no single front.
- **Blood River** (6): three per side [I]; a wide central river with land links top, middle and bottom; two cross rivers
  with four bridges separate team mates; 51 pre-placed towers [S, `.dat`]. Mirrored. Idea: a ladder of bridgeheads.
- **Across the Desert** (6, original KaM): ring round a sandy centre holding gold and iron; rivers separate some
  neighbours, one bridge. Loosely balanced, not mirrored. Idea: prize in the open middle.
- **Defending the Homeland** (6 [D old roads, bridges, coast]): ring; winding rivers, 5+ bridges, paved road network
  from bridge to bridge; sea in the south-east. Asymmetric. Idea: an old country whose roads show the war routes.
- **Valley of Dangers 2** (8, 4v4 or 2v2v2v2 [D]): eight identical walled pockets, one exit each (two towers) onto a
  central corridor full of coal, with gold and iron at its pinches. Exact mirror and repeat. Idea: a private town and
  one shared battlefield.
- **Cursed Ravine** (8): four per side; two long gold ridges wall off a central "ravine" with few gaps; inside only
  ruins [D, S], ponds and rock arcs, no large mines. Mirrored frame, hand-scattered middle. Idea: a no-man's-land to
  cross.
- **Paradise Island** (8, 3v3/4v4 [D]): island; snow in the north, beaches in the south [D, S]; central lakes, rock
  walls and waterfalls force detours. Asymmetric. Idea: an island tour of climates.
- **Tale of Two Lands** (8): two clusters of four starts in opposite corners (snow land, green land); diagonal river with
  two bridges; band of coal and iron between; locations 1 and 7 have no iron [D]. Idea: two shared towns that must
  divide resources.
- **Twin Peaks** (8): four north, four south; huge central snow massif and a green peninsula, two river channels with
  bridges; winding tracks on the hill. Asymmetric. Idea: two mountain realms and a landmark between.
- **Crystalline Falls** (8): looping river net with about nine bridges; two starts sit inside central river islands;
  outposts at the sides reveal the map [D, scripted]. Asymmetric. Idea: many islands, many crossings.
- **Nibenay Basin** (8, east-west or north-south [D]): ring of starts round a barren dirt basin with old rubble and road
  [D battlefield, S]; lake-river chain with one bridge. Asymmetric. Idea: an ancient battlefield with two team splits.
- **The Last Port** (8, 4v4 [D]): peninsulas round an island continent; a moat with walls and two bridges shields the
  western pair; harbour piers; ruined castle in the centre; iron mines 2-5 by location [D]. Asymmetric. Idea: a port
  fortress and a keep to fight over.
- **Wild Grasslands 12P** (12): ring of twelve round a wide open meadow; small rivers, coal and ridges separate
  neighbours; one winding old road; a lone building. Asymmetric. Idea: space, with character from scattered details.
- **Cube** (12): grid of identical walled cells round the edge, central lake in sand, four coal-and-iron rosettes; only
  biome tint differs [D "identical", S]. Modular. Idea: a stamped module.
- **Mountainous Region** (4, original KaM): four plains, a cross of coal and rock between them, pond in the centre,
  pre-built houses. Four-fold mirror. Idea: a cross-shaped wall.

## Recurring patterns (of 18)

| pattern | maps | note |
|---|---|---|
| Every start has its own kit: stone, coal, iron, gold close behind or beside it | 18 | counts differ on some [D] |
| Starts on the outer ring, middle free of starts | 16 | not Tale, Crystalline |
| A middle with its own character (the "stage") | 16 | prize, landmark or plain space |
| ...of which the middle holds a clear resource prize | 6 | Border, Across, Valley, Tale, Cube, Mountainous |
| Bridges as named crossings | 10 | |
| Water as the main separator with countable crossings | 7 (+3 partly) | |
| Rock or ridge walls as the main separator | 6 | Horseshoe, Valley, Cursed, Cube, Mountainous, Twin |
| Deposits themselves used as walls or choke sides | 6 | gold ridge, coal mass |
| Climate or biome zones as identity | 8 | snow against sand or green |
| Landmarks built of tiles: ruins, castle, harbour, old road | 7 | |
| Paths that lead the eye to crossings (dirt or paved) | 7 | |
| Exact mirror or repeated module | 5 | |
| Same topology per player, details varied by hand | 5 | |
| Frankly asymmetric | 8 | mostly the 8-12 player maps |

## What a flat generator would miss [I]

- A map has a **thesis**: one dominant structure (spur, cross, ravine, central river, keep) that everything serves.
- Separators come **with openings**: the designer decides how many ways through, how wide and how far apart.
- **Three scales of place**: home (buildable, safe kit), approach (second resources, forward ground), stage (middle).
- Resources have **two jobs**: supply and geometry. Gold and coal masses form the walls of a town.
- **Different relations for allies and enemies**: allies share open ground or a common corridor; enemies meet through
  crossings. Valley of Dangers separates even allies; Tale puts them in one spot.
- The edge is **dressed** (coal, rock, sea, ice), so the map does not end in an empty rectangle.
- Detail is **unequal on purpose**: quiet building ground at home, busy decoration where players only pass through.

## Expressible as relations between places [I]

- Places with roles: home(player), stage, prize, landmark, edge.
- `separate(A, B, by = river | ridge | sea | deposit wall, openings = N, width)`; openings typed bridge, ford, pass,
  ice causeway.
- `kit(home, stone/coal/iron/gold, distance band, side = back | flank | front)`; `prize(stage, resource, amount)`.
- `ring(homes, order)`, `cluster(team homes)`, `equidistant(prize, teams)`, `route(home, stage)` drawn as path tiles.
- `repeat(sector, mirror | rotate, jitter)` for symmetry at the topology level, then varied detail.
- `zone(climate, region or gradient)`; `gate(home, towers)`; `landmark(kind, at = centre | crossing | edge)`.

## Looks like pure hand craft

- Composed tile structures: The Last Port's harbour, walls and keep; Golden Cliffs' and Cursed Ravine's ruins. A
  generator could place **stamps** (hand-made prefabs) at relation points; inventing them is another task.
- Cliff sculpting with tile transitions and height (Twin Peaks' hill with its winding tracks, waterfalls).
- Decorative noise that tells a story (battlefield rubble in Nibenay), and picture jokes (A New Dawn's easter egg [D],
  not viewed).
- Script-driven ideas (outposts that reveal the map, random storehouse sites): game rules, not terrain.
