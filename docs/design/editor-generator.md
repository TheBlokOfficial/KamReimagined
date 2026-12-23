# Map editor and generator: owner's decisions

Decisions and ideas from the owner's discussion on 2026-12-21, recorded so the design work of phases 10 (editor) and 11
(generator) starts from them. **Not designed yet:** each topic still goes through research, a design note with
variants, a review and an ADR. Facts: [terrain tiles in Remake](../research/kam-remake/terrain-tiles.md),
our terrain (`docs/recon/phase9-recon/terrain-and-closure.md` at commit `3e5e0036`), [debug tools](../research/kam-remake/debug-tools.md).

## Tile identity

- Function is already separate from look: the sim keeps only the terrain kind per vertex; the tile variant (grass with
  flowers or pebbles) is presentation.
- Vertex heights have no function of their own except through tile flags (impassable over 25, unbuildable over 18 in
  Remake units) and the arrow flight time.
- The AI gets a derived capability map through `PlayerView` (house, field, vineyard, iron or gold mine, road,
  walkable), recomputed for the changed rectangle when terrain changes.
- The generator needs semantics above kinds: material families or biomes and a transition graph (which kinds may
  touch, which need intermediates).

## Layered terrain and the map format

- Sim state (saved and hashed) gets the ground kind under a deposit and the target vertex heights once the mountain is
  gone; the editor and the generator set them, mining only reveals them.
- The full layer stack lives only in the map file and the editor.
- A mountain of any type, barren rock included, has a height of its own over the ground, and the map keeps the ground
  under it (2026-12-22, [ADR-0058](../decisions/0058-ground-under-every-mountain.md)).
- Remake maps: the importer derives both once with today's rule (neighbours, grass as fallback), so the sim has one
  path. Open: whether the derived target heights reproduce today's per-stone flattening or a simpler rule.

## Editor

- Built from what the game has, adding only what is really needed; Remake's editor is not copied (too many technical
  tricks).
- The game's panels are reused: the build panel places a finished house instead of a plan, units and groups are
  placed at once.
- Scope, decided on 2026-12-22: the planned, deferred and rejected functions in [editor.md](editor.md#user-and-scope).

- **Building templates.** The author of a map places a player's start; the game adds nothing by itself. A template is a
  ready arrangement of houses with wares and units (a lone storehouse, a small village), placed at a start location or
  at all of them at once. Comes after the basic generator; the first template is the common start of multiplayer maps
  ([measured](../recon/generator-recon/start-wares.md)). A map generated live for a multiplayer match takes its
  templates from the lobby: how quick the start is (storehouse alone or with a school) and how rich its wares are. Small
  variants of one template, such as the paving around the storehouse, differ between players for looks.

## Overlays (gizmo)

- A separate module without screens (named `gizmo`, because "overlay" already means roads and dig stages): layers read state only through views (`sim`, `ai`) and produce a
  neutral draw list drawn on the map and the minimap; a small toggle widget any screen can host.
- Hosts: the editor always; a match only behind a command-line flag (testing pathfinding and AI); replays and AI
  tournaments later; never in multiplayer. No separate developer tool window like Remake's.
- Layer order: passability and tile flags, grid, height and kind; then unit routes and occupancy; then AI layers; then
  generator layers (temperature, moisture, zones), also previewable on the minimap.

## Generator

A separate module; its output is a map document that opens in the editor. The direction below was settled with the
owner on 2026-12-23 and is the input of the design note; "proposed" marks what the owner has not decided. Material:
[methods](../research/tech-stack/map-generation.md), [plans and layer
stacks](../research/tech-stack/map-plan-and-layers.md), [options in other
games](../research/tech-stack/map-generation-options.md), [measured hand-made
maps](../research/tech-stack/map-statistics.md), [their composition](../research/kam-remake/map-composition.md),
[bridges and waterfalls](../research/kam-remake/bridges-waterfalls.md).

**Guiding idea**: [generator-idea.md](generator-idea.md).

Counts in the play section below (crossings per mode, entrances per home) are observations, not settings. Where the
research notes recommend otherwise (plan templates, richer deposits in contested zones, one layer per algorithm stage),
this section wins. The generator marks start locations; what stands there at the start of a match is not its concern.

**Scope.** Mainly multiplayer maps for teams, 4v4 included, and free for all; arenas and maps with a tactical or an
economic character come from the same generator, not from separate ones. Rejected: maps on which a computer player
already has a built town. The generator does not touch buildings; it only knows where the players start.

### Play

- **Home.** A village is compact and never expands far, because serfs carry everything and distant mines cannot be
  defended. Every player therefore has the full set of deposits at home; start from the measured distances (stone
  about 10 tiles, coal and gold 15, iron 20). Deposits elsewhere are scenery that nobody needs.
- **Entrances.** Open ground must not lead straight into a home: with the dynamic fog a player neither sees a raid on
  the civilians nor gets the army back in time. The nearer a home, the narrower the ground; wide ground lies where it
  threatens no village. Proposed: some distance between an entrance and the first houses as warning time, and a way
  between the entrances that is shorter inside than outside.
- **Crossings.** Whoever walks over a bridge under archers loses, so a single crossing between enemies is a stalemate.
  There are always slightly more narrow crossings than the defenders can comfortably watch, not many more. The measure
  is attention, one army and one thing to watch per crossing, not troop numbers. Start: 3-4 for 2v2; proposed: 3-4
  directions of different length for 4v4, 2 for 1v1. Crossings lie far enough apart that one group does not cover two,
  and an army can move from one to another unseen and soon enough to profit from it.
- **Every bridge has a reason.** A bridge is a tactical object, so few of them and each with a job the plan can name:
  the main way between two enemies, a flank that threatens the main one, or the link by which allies help each other. The
  count follows from these jobs, never from the length of a river or a quota per border. A crossing that repeats the job
  of another one nearby is left out, and a river without a job for a bridge stays whole.
- **Ways to separate.** A crossing need not be a bridge. Seen on good maps: a river or ridge with crossings, broken
  rivers with gaps between their ends, and walkable ground with holes in it (ice, swamp or meadow cut by water). Land
  and climate suggest which one.
- **Depth.** Between a home and the crossing there is usually empty ground for manoeuvre, so that passing the crossing
  does not mean standing in the village. It varies per map and may be small. Proposed: the way forks behind a
  crossing, and groves, hills and rocks give cover.
- **Roles.** A position gives a role: front, flank, reserve. Allies need neither the same role nor to be neighbours,
  but nobody stands alone among enemies, and help can reach the player in front.
- **Teams.** Two to four teams or free for all; two teams need not face each other as two halves. Proposed for three
  or more teams: a shared middle, so each team watches one side.
- **Equal means, not equal looks.** By default every player starts with about the same amount of each ore and about the
  same number of places where a mine really fits, iron above all, because not every shape of mountain takes one. The
  arrangement differs freely. Coal follows from what the gold and iron at a start need to be used up.
- **Coal belongs near the mines**, because smelters and smithies rise beside them and serfs carry coal, gold and iron
  there: what counts is its distance from the gold and iron, not only from the start. One large field and several small
  ones both make sense. Small ones are the usual, more intimate choice and easier to compose; a large one suits a map
  with wide town ground, where it becomes an industrial district. The total at a start is the same either way.
- **A map without iron** is valid when no player has any: everybody then fights with leather and wood, without the
  highest tier. Iron missing for only some of the players is a fault, on an uneven map too.
- **Balance** is judged between teams, not between players, and is one [setting](#players-settings) with three steps.
  Symmetric: the plan is mirrored or rotated between teams and the terrain made separately, because mine sites and
  slopes do not survive a mirror. Fair: equal means in a different arrangement. Varied: the more interesting map wins
  and the teams' means may differ. It belongs to the generator, not to editing by hand. The conditions of play hold at
  every step: every player keeps the full set of deposits the map offers, room for a town and a connection.

### Look

- **Everything follows from its neighbour:** mountains give a river, the river a narrow place, that place a bridge,
  the bridge a road. Relief decides the ground (sand in hollows and along water, worn earth at crossings), the ground
  decides the plants. A road bends because a river or a rock makes it, a wall closes a gap between two obstacles.
- **Rivers** have a source, a direction and an end, and are irregular on the way: they widen, narrow where they are
  crossed, and split. A river comes from high ground (falling from the mountains as a waterfall) or from the map edge,
  and ends in a sea, in a swamp, or by spreading into smaller streams. The animated water tiles flow along its course.
  Rivers run mostly down the screen, because the camera shows a drop only from the front, so a waterfall cannot flow
  upwards.
- **A crossing does not end the river.** It is a causeway of land laid across the flow, like a bridge, always along a row
  or a column of tiles, never on a diagonal. Only the strip is regular: its two sides are filled in evenly, and its
  ground is raised a little along one side. The river on both sides keeps its own irregular banks, width and direction, so
  the eye joins it under the strip; it is never straightened into a rectangle to fit the crossing. A second form, a
  marshy shallow, is open: open swamp and grassy water cannot be walked, only the swamp's grass shores can, and the
  first tries read as a gap.
- **Trees stand on dry ground.** None at a point touched by a tile that shows water or a shore, even where it is legal.
- **Frame of the map.** A map can be composed as one slope of land: mountains with waterfalls along the top, rivers
  running down from them, and a sea or a large lake at the bottom or in a corner that they flow into. Both ends also
  serve as the visual border of the map. It is one possible composition, not a template every map follows.
- **Proportions.** A map may be a rectangle, wide or tall; its shape is drawn by the seed or set in the editor. The
  limit of 256 vertices comes from the cost of finding routes, not from the design, and goes once routes on large maps
  are fast enough.
- **Barriers of rock** are barren iron or gold mountains, as if mined out. Stone can be dug away, so it is a weak barrier
  and appears only as deposits, in modest amounts.
- **Enclosed ground.** Difference in height is felt locally, not across the map: a valley ringed by rock, a way that
  climbs slowly between mountains on both sides.
- **At most two kinds on a tile.** No tile has transitions between three kinds, because the tile set has no picture for
  it; water, sand and soil never meet in one tile, so every bank is wide enough to separate its neighbours.
- **A wood is one wood.** Its species belong together over its whole area: broadleaf on meadow, pine on dirt. Ground that
  changes under a wood does not cut it into two kinds of trees; either the wood stops there or the ground follows it.
- **One dominant feature** that the rest gives way to is usual, though with many players it may be small or missing;
  quiet ground where towns stand, and one or two places with no task except beauty.
- **Grain.** Folds run from the top left to the bottom right, along the diagonal every tile is split on; ridges across
  it look jagged.
- **Edges.** Each pair of materials has its own kind of border, never one smooth noise curve for all: ice breaks off over
  water in jagged, fractal teeth, snow is soft, rock furrowed, a beach follows the bank, dirt frays into the grass.
- **Every patch has a reason.** Dirt is worn meadow: at crossings and ways, behind a rock, under a scarp, round coal. No
  ground kind or deposit lies somewhere only because noise put it there.
- **Deposits are scenes.** A deposit is composed with what surrounds it, not dropped where there was
  room. Coal may lie at the foot of an iron mountain in a ring of dirt, sheltered by rock and open at an end, or in the
  middle of a meadow framed by groves with hills behind them. Wherever it lies, coal is on earth with earth all round
  it, in a belt of uneven width: no coal tile touches grass, a grass-earth transition or rock with its rubble, and next
  to a mountain the earth runs up to the rock.
- **Foot of a mountain.** The tile where soft ground meets rock is a transition and stays at the level of the ground; the
  climb begins on the first tile that is rock at all corners. Only a scarp lets the ground itself rise to the edge.
- **Calm base, local relief.** A map has no large areas at different levels. Mountains, scarps and waterfalls are
  local deviations that fade back to the base within a few tiles.
- **Mountain and scarp.** A mountain is steep all round, carries deposits and keeps the ground under it. A scarp is
  steep on one side only: the ground rises unnoticed, drops, and returns. It blocks only along its face, so it closes
  a line only together with something else.
- **Drop.** Scarps and waterfalls share one shape: tiles squeezed before the drop, stretched on it, squeezed after it.
  Limits: the drop per tile (the texture smears) and the squeeze (tiles overlap). Drops face down the screen, where
  they are visible.
- **Forests.** Grown trees near every start, as the first timber. Elsewhere mostly groves and single trees; larger
  woods fit around rocks and mountains. A tree blocks the diagonal step past it. Woodcutters open a forest and miners
  a deposit, so only water, barren rock and steep faces close a line for good.

### Components

The core composes; what it can build with is added component by component. The plan asks for a role (barrier,
crossing, ornament), components offer to fill it, and a map must work with any optional component switched off.

| Stage | Components |
|---|---|
| 1 | Composition, relief, rivers with gaps and fords, small streams one can walk through, lakes and ponds, beaches, ridges and scarps, deposits, forests, swamps |
| 2 | Stone bridges (the usual river crossing, next after coal and rivers), dirt roads |
| 3 | Waterfalls, walls, castles, ruins (few and good) |
| 4 | Rare showpieces (a lava gorge, a harbour) |

- A component builds a scene, not an object: a waterfall is the slope, the drop, the pool, the stream, boulders and
  plants. It is a recipe with a small fixed core of tiles and rules for what varies, never a copied piece of a map.
  Rock beside a waterfall is optional, a steep slope is not. A bridge stays short and narrow with piers to match its
  length, so the river narrows for it. The two bridge directions need two recipes.
- Quality comes from the best hand-made examples, not from the average of all maps. One agent takes screenshots in the
  game without naming the maps, another picks the best with reasons, the owner sees the finalists. This covers every
  kind of scenery (ponds, beaches, seas, mountains, scarps, groves, swamps, streams, volcanoes, bridges, waterfalls)
  and above all how things meet, such as a river with a beach that a mountain closes off. A component enters the
  generator when a sheet of about 20 random results holds up.
- The generator paints with the editor's 24 terrain kinds and also writes single tiles the brushes cannot reach, which
  the editor offers no page for. This needs a catalogue in the data files: the meaning of a tile, how it plays, and
  which tiles join.

### Passes

| # | Pass | Edited as |
|---|---|---|
| 1 | Layout: players, teams, roles | points |
| 2 | Movement space: corridors, clearings, narrows, ways round | mask "walkable here" |
| 3 | Mountains and water, which fill what is not movement space | mask, lines for rivers |
| 4 | Homes and deposits | points, mask |
| 5 | Climate and ground | mask |
| 6 | Roads, forests, ornaments | lines, mask |

- Movement space comes before any terrain and is every way one can walk; a dirt road is only a painted hint without
  function on the main ways, so a way round may stay unmarked and a map may have no roads. Corridors vary in width. A
  place can be pinned to a component (a river here).
- Climate comes from temperature and moisture. A map covers a limited span of them: one character, or a passage between
  neighbours (tundra into snow, dry savanna into meadow, forest down to a beach and the sea). A passage
  needs room to look natural, and no map is large enough to run from cold through temperate to hot, so snow and hot
  sand never share one. How wide a span a map may cover follows from its size.
- Proposed: a rough sketch of the land (high, wet, cold) informs passes 1-2; several plans are scored and the best one
  is built, once, before any editing. The score measures the play rules above; what else makes a map interesting is
  open.
- After pass 6 only automatic work follows: kind transitions, slope limits, checks. The result must be walkable where
  the movement space says so and nowhere leak through a barrier.

### In the editor

- **Layers.** Any number of them. A layer's vertex holds a kind or nothing and the topmost kind wins; tile transitions
  come only from the flat composite, so hiding a layer leaves no stale edges. A layer is a stored result, not a
  recipe; seed and parameters are kept beside it for the next run. Mountains keep a layer of their own, because the
  composite without it gives the map's `ground` and `target`. Proposed: an explicit "empty" value, so hand work can
  remove a generated thing.
- **Brush work** is the last layer, on top of all, and is never regenerated. It holds the landscape; houses, units,
  fields and roads are for now one set for the whole map, outside layers ([ADR-0060](../decisions/0060-editor-layers.md)).
  Heights are kept as a difference from the layers below, so a hill made by hand follows ground that is generated again,
  except the constant-height brush, which keeps its value. Kinds, objects and deposits replace what is below; what no
  longer fits stays and the map check reports it. Erasing brush work shows the generated ground again. A map made wholly
  by hand has no layers below.
- **Layers panel** beside the overlays panel. Proposed: about five layers named for what the user recognises (ground,
  water, mountains and deposits, roads and buildings, forests), a lock, and a highlight of what a layer contributes.
  Hiding a layer and switching off its effect were raised as two switches; proposed: one, so the editor always shows
  what is played.
- **Masks.** The first run does all passes at once; then any pass can be opened. Changing a pass rebuilds all later
  passes. The brush paints intent (more, less, leave it to the generator), not noise, so a mask survives a new seed.
  It feels like a paint program, soft and free of the grid. Proposed: stored as 0-255 per vertex, drawn as an overlay,
  terrain rebuilt when the mouse is released, and a seed of its own per pass so the rest of the map does not jump.

- **Mask layers by hand.** Besides painting trees directly, a manual layer can hold a painted mask and a seed: the
  content (a wood, a river) is generated from them and can be generated again with another seed. Strokes blend like
  metaballs, a soft field whose threshold gives one smooth shape. It uses the same components as the generator's
  passes. Order proposed: after plain layers and the basic generator; the layer model and the components allow for it
  from the start.

### Player's settings

**Gate.** A setting exists only when all three answers are yes; otherwise the generator decides.

1. Would a player ask for it in their own words before a match, and choose differently for different evenings?
2. Does each step change how the match plays or feels so clearly that the player can tell which one was chosen?
3. Would leaving it to chance sometimes spoil the match the player wanted?

A wish about how a map is built (number of rivers, height of mountains, amount of forest) fails the first question.

Three preferences, each with a few named steps and "random", as in the map setup of Civilization VI: **start** (modest,
normal, rich: how much iron, gold and stone there is, with coal following from the metals), **balance** (symmetric,
fair, varied, see [Play](#play)) and **climate** (a slider from cold to warm, or left to chance). Two more set its measures: **size**
(small, medium, large, about 128, 192 and 256 a side when square, or automatic from the number of players; a size too
small for the players is not offered) and **shape** (square, wide, tall, or
left to chance, when the map's intent decides). Shape changes the proportions, up to about 2:1, and keeps the area. The
resulting width and height are shown and can be typed in instead. Defaults: automatic, left to chance. Proposed beside them: hiding the map before the match. What the map is like is never
a setting but the generator's invention, and any of these is as good as another: mountains running down to the sea,
clearings among woods with hills that form a shape, a map set wholly in mountains, earth and tundra, or a wooded one
where dirt tracks run between forests that hold mountains of their own. Each is composed, never one kind of ground
spread everywhere. The editor additionally switches components on and off.

### Open for the design

- Ideas for the [map file](map-format.md): `peacetime` with a `barrier` layer, which a build without them must not
  play. The first writer of an optional part also makes the format skip unknown optional parts and keep them on save.
  Editor layer stacks, masks and the generator's seed and parameters are not part of the map files but of
  `<name>.kredit` beside them ([ADR-0060](../decisions/0060-editor-layers.md)).
- Measuring resources and comparing players is the generator's job, not the editor's. Per player, within 40 tiles of
  the start: stone, coal, iron, gold and fish deposits, trees (objects in the document, not `World::trees()`),
  buildable ground, legal iron and gold mine sites, and ore that no legal site reaches. A legal site is one
  `checkHousePlan` accepts for the mine; its ore area is lopsided (`assets_src/houses/work_plans.json`: iron 7 left, 5
  right, 11 up, 2 down). Iron and gold mines fit only south-facing mountain feet.
- To measure on hand-made maps: the height profile around scarps and waterfalls (how many tiles the rise takes, how
  strong the squeeze is, where the ground is back at the base level).
- How the score of a plan is computed, and the time one rebuild takes (not measured).
- Ideas not taken up yet: an "age" of the world, richness per kind of deposit, starting wares that differ between
  players, and more overlays in the editor, which the owner has announced but not described.

### What the editor's code gives and lacks

Facts as of `2672b98a`, and what the generator's design has to settle.

1. **Writing layers into `sim::Terrain`.** Its setters have three traps: kinds must be written before the tile base and
   the mine sites; the setters do not maintain the ground and target layers; the write journals must be cleared at the
   end. Open: one composite "layers to terrain" function that hides all three. The generator knows both layers, so it
   writes ground, target and height itself instead of the importer's `deriveGround`, which is a guess and leaves iron and
   gold on rock.
2. **Replacing the map in the open editor.** Only `EditorDocument::resize` swaps the whole map as one undoable step
   (`Edit::mapBefore` and `mapAfter`). Missing: a `replaceMap` on the same mechanism, which also recomputes the teams
   and restores them on undo.
3. **Measuring.** The measures (walking distance, buildable area, slopes, kind adjacency, forest patches) are
   `kr::map_stats::measureMap` in `tools/map_stats`, and a `src` module must not link a tool: they move to `src/` with
   the generator's module. The tool lists only Remake's `.map` files of an installation, so it cannot measure a `.krmap`
   yet, although `loadMapFile` reads one; "the same numbers check generated maps" needs that.
4. **Resources per player.** `mapdoc::depositVeins` gives whole veins, drops veins of one tile and knows no distance,
   and the wares a dig yields are private to it. Nothing tells which ore no legal site reaches: from the tile the miner
   stands on, the first ore stage reaches the mine's area shrunk by 2, the second the area shrunk by 1, the others the
   full area. Open: the point "start" is measured from. The map preview and the editor minimap take the camera start,
   else a stand-in (storehouse, house, unit); `map_stats` takes the storehouse first, then the camera, a house, a unit,
   and its calibration numbers rest on that, so the recommendation is the storehouse, else the camera. A camera may lie
   on the last vertex column or row, which is no tile, so the generator checks `containsTile` itself.
5. **Acceptance rules.** `checkMap` is lenient on purpose, because good Remake maps break stricter rules (houses, roads
   and trees on slopes pass), and it reports a player as cut off only when they reach nobody, so a 2v2 split by a river
   without a bridge passes. `content::validateMap` checks only the format and overlaps. The generator needs its own
   acceptance: houses placed by `mapdoc::canPlaceHouse`, all starts in one walk area, quotas per player, `checkMap` as
   the last lenient check. Forests must close no path: the tree brush lacks two rules of the woodcutter, which plants
   neither in the first column and row nor on a tile walkable only across the NW-SE diagonal. Open: the stricter rule,
   or a connectivity check after the forest stage.
6. **Kind transition graph.** A matter of looks, not of legality: every set of corner kinds is drawable through masks,
   up to 4 kinds a tile. `TerrainTransitions::findCombo` says which pairs have ready tiles, and
   `map_stats::kindAdjacency` which kinds touch on hand-made maps.
7. **`sim::generateTerrain`.** It is the fallback of a match without a map, makes barren rock with rock as its ground
   and no deposits, and is no base for this generator. Open: whether it goes or is renamed; it holds the only use of the
   value noise and of `RngDomain::MapGen`.
