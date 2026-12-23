# Plan-first generation and layer stacks (2026-12-23)

Marks: **V** verified in the cited source (mostly through a page summary or search excerpt, noted where thin), **I**
inference, **U** not verified. Not repeated here: `docs/research/tech-stack/map-generation.md`,
`docs/design/editor-generator.md` (Generator).

## Summary (I)

Most useful ideas:
1. The plan is its own object (places, links, barriers, about six relations), not a terrain layer.
2. Template (hand-written) -> plan (template + seed) -> stored layers; new map types are new templates.
3. A loop of two different routes between each pair of enemies.
4. Set pieces and starts first, then barriers, crossings, paths, fill; then check that each relation holds.
5. Crossings are decided first; river and paths are routed to them.
6. Authored feel: one theme, one dominant feature, stamps with attachment points, asymmetry with a reason.
7. Biomes assigned per plan region, noise only bends the borders.

Layer tools agree: ordered list, later wins; off = no effect; lock is separate; procedural apart from hand paint.
Pitfalls: hand work lost or stale after regeneration; no way to remove generated things without an "empty" value;
bridge and wall tiles break when a corner changes; set pieces probably cannot be rotated freely.
Disagreements: see section 5.

## 1. Plan-first generation beyond zone graphs

### What others store as the plan

| Source | Stored plan | How it becomes terrain | Mark |
|---|---|---|---|
| Dormans, mission/space | a mission graph (goals, order) and separately a space; grammars rewrite one into the other | space built to host the mission | V abstract only: https://pcgworkshop.com/archive/dormans2010adventures.pdf (body unreadable) |
| Unexplored (cyclic) | graph on a fixed 5x5 grid; rewrite rules annotate nodes, never move them; lock and key joined by an edge; relations kept in the output for debugging | grid expanded in steps to tiles, then per-room-type set pieces by pattern matching; about 5,000 hand rules | V https://www.boristhebrave.com/2021/04/10/dungeon-generation-in-unexplored/ |
| Unexplored, cycle types | two routes between start and goal (short and dangerous, long and easy; key on the other arm; one-way) | as above | V https://gamedeveloper.com/design/unexplored-s-secret-cyclic-dungeon-generation- |
| Diablo 1 | set piece pasted verbatim; its room is chosen before the rest grows and is protected | random growth around it; "lockout" walkability check, regenerate on failure | V https://www.boristhebrave.com/2019/07/14/dungeon-generation-in-diablo-1/ |
| Spelunky | 4x4 room grid; a guaranteed path drawn first, rooms typed by it | 8-16 hand templates per type, partly randomised; other cells are filler | V https://tinysubversions.com/spelunkyGen2/ |
| The Riftbreaker | hand-made tiles with edge data, prefabs with placement masks, designer spawn points, resource rule files | Wang-tile fitting, random prefabs and yields; multi-tile rivers and canyons kept intact | V https://www.gamedeveloper.com/design/systematic-chaos---procedural-map-generation-in-the-riftbreaker |
| RimWorld | ordered generation steps; river, cave, coast as "tile mutators" acting at several steps | steps run in order, can be stepped in debug | V thin, https://rimworldwiki.com/wiki/World_generation |
| Dwarf Fortress | no plan: fields (elevation, rain, temperature, ...), then rejection against parameters | terrain first | V thin, https://dwarffortresswiki.org/index.php/DF2014:Advanced_world_generation |
| Against the Storm, They Are Billions | not found | | U |
| Constraint solvers (ASP) | declarative constraints, an off-the-shelf solver generates | correct by construction | V abstract https://course.ccs.neu.edu/cs5150f14/readings/smith_asp4pcg.pdf |

### Plan representation for us (all I)

| Option | Stored | Good | Bad |
|---|---|---|---|
| **A typed places, links, barriers, relations, with geometry** | objects with id, type, position/polyline, size, own seed, lock flag | editable on the map; relations checkable after generation | we write each relation's construction ourselves |
| B annotated coarse grid (Unexplored) | cell roles | simple rewriting, always 2D | blocky; poor for long curved rivers |
| C constraint solver | facts and rules | any relation declarable | dependency, determinism and run time to prove; hard to debug |

**Recommendation: A. Runner-up: B** for the template authoring step. Deciding reason: the owner wants relations between
named places and possibly to edit them; only A keeps those as things on the map.

- Example of a plan: `river R separates {Team 1, Team 2}; bridge B1, B2 cross R; castle C guards B1; ford F crosses R
  far from C; path P: start 3 -> B1; gold field G beyond R, equidistant`.
- Vocabulary of about six relations covers the owner's examples: separates, crosses, guards, connects, behind, equal-for.
- Three artefacts, not one (I): **template** (hand-written rules: "River divide", "Ring", "Central arena"), **plan**
  (one instance from template + seed), **layers** (stored terrain). The owner's "every case" is then new templates, not
  a more general algorithm.
- Order (I): reserve set pieces and start cores; barriers; crossings; paths; fill; validate each relation (river really
  separates, i.e. removing the crossings disconnects the sides; castle within N tiles of the bridge mouth).
- Cycles for RTS (I): between each pair of enemies build a loop, two routes of different character (short and guarded /
  long and open / detour with gold). This gives "at least 2 approaches" a meaning beyond a count.
- What makes it feel authored (I, partly supported by the V rows): one theme per map that every stage obeys; a
  hierarchy (one dominant feature, few secondary, noise for the rest); loops, not dead ends; hand-made stamps at key
  spots; asymmetry with a reason (the weaker crossing has the richer field); consistent details (path leads to the
  bridge, forest thins at the castle).
- Stamps need "ports" (where paths attach), terrain demands (flat area, water width) and allowed orientations (I).
  Our art and mine rules are directional, so free rotation is unlikely; whether bridge tiles exist in both directions
  is U and should be checked before bridges enter a template.

## 2. Terrain that follows a plan

- River network first, terrain after, from a sketch: Genevaux et al. 2013, https://hal.archives-ouvertes.fr/hal-01339224
  (V that it generates terrain from a sketch via hydrology; details U).
- Roads: weighted shortest path with slope and obstacle costs, crossings instantiated as bridges or tunnels where the
  path says so: https://perso.liris.cnrs.fr/egalin/Articles/2010-roads.pdf (V abstract).
- World Machine lets the user draw rivers, extend them, add tributaries from the middle, and forbids uphill flow:
  https://help.world-machine.com/?p=101 (V). Hand-drawn main rivers can feed automatic drainage (V excerpt, same site).
- mapgen4: user paints elevation, rivers and biomes follow from simulated rain: https://www.redblobgames.com/maps/mapgen4/ (V).
- Noise: feature size is set by frequency (wavelength = map size / frequency); biomes as a lookup of two noise fields;
  redistribution by a power curve: https://www.redblobgames.com/maps/terrain-from-noise/ (V).

Proposals (I):
- River = polyline in the plan: source (mountain band or map edge) to sink (edge or lake), along region borders,
  wandering by noise inside a corridor. Tributaries join downstream and widen it. A tree built from the sink avoids
  impossible networks.
- On a land-only, flat-water map (`editor-generator.md:70`) "downhill" is only a look: keep bank height monotone along
  the course; a waterfall is a special-tile stamp placed at a plan point where bank height steps.
- Crossings are decided in the plan first and river and paths are routed to them. Deriving bridges from "path meets
  river" (Galin) is backwards for a competitive map, where the number of crossings is the gameplay. Also the river must
  be made uncrossable elsewhere (width of at least 2-3 vertices, no diagonal leak), checked by connectivity.
- Path = integer Dijkstra: slope and forest cost, water forbidden except at crossings, small noise for a natural line,
  discount for reusing an existing path (paths then merge into trunks).
- Biomes on 128-256 tiles: the plan assigns a climate per region; temperature/moisture noise only bends the borders
  (wavelength about half the map); one dominant biome and one or two accents; patches under a minimum area are
  absorbed; transition graph runs last. Free Whittaker classification gives confetti or a single biome at this size.

## 3. Layer stacks in terrain tools

| Tool | Hide / disable | Lock | Recipe or result; hand edits | Mark |
|---|---|---|---|---|
| Unreal Landscape edit layers | eye hides **and** excludes from blending; alpha 0 also removes height or paint | locked layer cannot be edited or collapsed | stored data per layer, composited; spline and patch layers are procedural and cannot be hand painted; Erase reverts a layer locally; "Layer Contribution" view; Collapse merges down; default cap 8 | V https://dev.epicgames.com/documentation/en-us/unreal-engine/landscape-edit-layers-in-unreal-engine (cap: search excerpt) |
| Unreal Water | per-object "Affects Landscape" turns the effect off, water stays | | spline carves through a landscape brush; stale results fixed by "Force Update" | V forum only https://forums.unrealengine.com/t/ue-4-26-water-system-and-landscape/155297 |
| MicroVerse (Unity) | disabling a stamp triggers a full rebuild | | live recipe of stamps and splines in hierarchy order; direct Unity painting is overwritten unless captured as a Copy/Paste stamp | V https://docs.google.com/document/d/1R4Ru7GKdVLLNVmfVwcX7RPRPrvkN0l36LNqm9LIMtno/mobilebasic |
| Houdini | bypass = remove effect; display flag = what you view | lock = freeze and cache the output | live node recipe | V https://www.sidefx.com/docs/houdini/network/flags.html ; paint strokes going stale after upstream change: V forum only https://www.sidefx.com/forum/topic/53344 |
| Gaea | | "bake" stores a node's result; unbake to change | recipe with stored caches | V https://docs.quadspinner.com/Guide/Using-Gaea/Cache.html (docs partly dated 1.x) |
| World Machine | | preview can be frozen on a device (not a layer lock) | graph recipe plus editable shapes | V excerpt https://help.world-machine.com/ |
| World Creator | path layer has enable, visibility and lock | yes | live shape layers, list order as in Photoshop | V very thin https://www.bitethebytes.com/docs/world-creator/reference/terrain/shape-layers/path |
| Tiled | eye = visibility, group state passes to children | lock | stored layers only; automapping writes tiles by rules | V https://doc.mapeditor.org/en/stable/manual/layers/ |
| Gaia | not found | | | U |
| Photoshop adjustment layers | eye removes the effect | several locks | recipe applied to layers below, with mask | U (general knowledge) |

Masks: where found, they restrict where a stamp or filter acts (MicroVerse spline areas V; Gaea Mask node is freehand
drawing over the terrain, V excerpt https://docs.quadspinner.com/Learning/Techniques/Draw-Modify.html, Gaea 1.x).

What they agree on (I from the table): later wins in a visible ordered list; "off" means "no effect on the result" (only
Houdini separates viewing from effect, because it is a graph); lock is a separate thing that protects from change;
procedural content lives apart from hand paint; flattening is explicit and destructive.

Pains: hand work lost on recompute (MicroVerse V); stale strokes and stale carving (Houdini, Water, V forum); slow full
rebuilds or the need to bake (MicroVerse, Gaea V); too many layers confusing users (U, no source; UE's cap of 8 is for
cost as far as known, U).

Proposals for our panel (I):
- Eye = enabled: what you see is what is played. No "hidden but still acting" state, it makes the map lie.
- A separate view-only aid: highlight what one layer contributes (fits the gizmo panel).
- Lock = protected from regeneration and brushes. A lock **area** mask ("keep this part") is likely more useful than
  whole-layer locks.
- Each layer value is three-state: nothing / value / explicit empty. Without "empty", hand work cannot remove a
  generated tree, deposit or bridge while erasing still restores the generated ground
  (`editor-generator.md:81-84` does not mention removal).
- Special tiles (bridge, wall, waterfall) are per tile, kinds per corner: state what happens when a higher layer changes
  one of the four corners (drop the special tile and report it).

## 4. Is the plan itself editable on the map?

| Tool | Editable objects | Mark |
|---|---|---|
| Unreal | landscape splines and water splines drive their own layer or brush | V (section 3) |
| MicroVerse | splines and areas; moving a road is moving the object | V (same doc) |
| World Machine | rivers and shapes with draggable vertices (shapes also welded) | V https://help.world-machine.com/?p=101 (welding: excerpt from https://help.world-machine.com/) |
| World Creator | path layers with anchor points | V thin |
| Azgaar fantasy map generator | rivers, markers, towns editable; towns and states lockable against regeneration; some heightmap edit modes discard or damage rivers and towns | V secondary https://github-wiki-see.page/m/Azgaar/Fantasy-Map-Generator/wiki/Changelog , https://github-wiki-see.page/m/Azgaar/Fantasy-Map-Generator/wiki/Heightmap-customization |
| Tiled | object layers (points, polylines, properties), no generation behind them | V |

No tool found keeps **relations** ("guards", "separates") as editable data (U: absence in a limited search).
The working pattern (I): the object is the source, the terrain under it is derived onto a layer nobody paints, hand
paint sits above. For us: the plan is a separate overlay drawn on the map, not a terrain layer. Moving a bridge marks
the dependent layers "out of date" and a button regenerates them; no live recompute needed, and the result stays stored
(consistent with "stored result, not a recipe"). First version: plan visible and read-only; then move points; creating
plan objects by hand last.

## 5. Where this disagrees

With the owner's idea (I):
- Layers alone give no relations; the relational part is the plan. Keep them as two concepts.
- "Arbitrarily many layers": allow it in the format, but ship about six generator layers plus hand work.
- "The generator may not care about teams": relations like "river separates" and "allies adjacent" need ally/enemy as
  input; free-for-all is one template case. Unequal starts are fine as a chosen setting with the difference reported,
  not as an accident.
- Visibility and effect as two toggles: one toggle plus a contribution view.

With the existing notes (I):
- `map-generation.md` stage 1 (ring plus spokes, barrier types by openness) will give similar maps every time; replace
  it with a library of plan templates feeding the same later stages.
- Its "stage = layer" couples the panel to the algorithm, and one feature (a river with banks, fords, path) spans
  several stages. Layers by what the user recognises (ground and biomes, water, mountains and deposits, structures and
  paths, forests and objects) read better; stages stay internal.
- "Topmost kind wins" needs the explicit-empty value and the special-tile rule above.
