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

## Overlays (gizmo)

- A separate module without screens (named `gizmo`, because "overlay" already means roads and dig stages): layers read state only through views (`sim`, `ai`) and produce a
  neutral draw list drawn on the map and the minimap; a small toggle widget any screen can host.
- Hosts: the editor always; a match only behind a command-line flag (testing pathfinding and AI); replays and AI
  tournaments later; never in multiplayer. No separate developer tool window like Remake's.
- Layer order: passability and tile flags, grid, height and kind; then unit routes and occupancy; then AI layers; then
  generator layers (temperature, moisture, zones), also previewable on the minimap.

## Generator

- A separate module; its output is a map document that opens in the editor.
- Ideas for the [map file](map-format.md), not defined yet: `peacetime` with a `barrier` layer, which a build without
  them must not play; `generator` (seed and parameters); editor layer stacks and masks as layers named `editor.*`. The
  first writer of an optional part also makes the format skip unknown optional parts and keep them on save.
- Symmetry is an option of the generator, not of editing by hand. Iron and gold mines fit only south-facing mountain
  feet, so a mirrored or rotated layout still has to give every player mine sites of their own.
- Measuring resources and comparing players is the generator's job, not the editor's. Per player, within 40 tiles of the
  start: stone, coal, iron, gold and fish deposits, trees (objects in the document, not `World::trees()`), buildable
  ground, legal iron and gold mine sites, and ore that no legal site reaches. A legal site is one `checkHousePlan`
  accepts for the mine; its ore area is lopsided (`assets_src/houses/work_plans.json`: iron 7 left, 5 right, 11 up,
  2 down). Counts compare players; they do not show that a map is fair.
- Material for the design: [methods](../research/tech-stack/map-generation.md),
  [measured hand-made maps](../research/tech-stack/map-statistics.md).
- Composition first, noise only fills it in: a KaM map is an arena, so fairness and player layout come before terrain.
- Stage idea: parameters (size, players, teams, symmetry, climate, water, resource richness, openness, seed); layout
  (start zones, region graph, paths, chokepoints, crossings); macro fields bound to the layout (temperature, moisture,
  elevation); water along graph edges; mountains and deposits with per-player quotas; forests, soil, decoration; kind
  transitions legalised by the graph; detailed heights; validation (connectivity, fairness, buildable area per player).
- The generator paints with the editor's 24 terrain kinds and may also write single tiles the brushes cannot reach (walls,
  bridges, waterfalls), which the editor offers no page for (the owner's direction, 2026-12-23). It must know what such a
  tile is, so this needs a catalogue in the data files: the meaning of a tile, how it plays, and which tiles join into a
  pattern. Open: what the catalogue covers first, and whether patterns are described or copied from hand-made maps.
- Look comes from textures more than geometry: water is flat (the dark water texture gives the depth), waterfalls are
  decoration on flat ground at certain kind borders, rock is a cliff texture over moderate heights.
- Each tile is two triangles split along a fixed diagonal, so ridges along it look clean and across it jagged; heights
  are therefore a late stage that knows the mesh, smooths with the diagonal in mind and keeps the slope limits, which
  also gives correct passability.
- Learn from hand-made maps: a small tool reads the installed maps and measures kind adjacency (the empirical
  transition graph), slopes, heights around water and waterfalls, forest density, start-to-deposit distances; the
  same numbers check generated maps. The owner may add screenshots of hand-made maps.
- In the editor every stage is a layer that can be previewed, locked and regenerated with other parameters. Editing a
  layer's mask is part of the generator and affects the layers after it. Work with the ordinary brushes is the last
  layer, on top of all: it does not come from the generator and is never regenerated (non-destructive stack).
  It holds everything the editor of phase 10 can do. Heights are kept as a difference from the layers below, so a hill
  made by hand follows ground that is generated again, except the constant-height brush, which keeps its value. Kinds,
  objects, deposits and houses replace what is below; what no longer fits stays and the map check reports it. Erasing
  brush work shows the generated ground again. A map made wholly by hand has no layers below.
- A generated layer is a stored result, not a recipe: it holds only values per vertex and tile, and generating again
  replaces them (the owner's direction, 2026-12-22). Layers can be added and hidden.
- Recommended to the owner, not yet accepted: a layer's vertex holds a kind or nothing, the topmost kind wins, and tile
  transitions come only from the flat composite, never from a layer, so hiding or changing a layer leaves no stale
  edges. Mountains keep a layer of their own: the composite without it gives the map's `ground` and `target`, with it
  the visible surface. Seed and parameters are kept beside the result, only to fill in the window for the next run. A hidden layer
  does not reach the match.
- Working in the editor (the owner's direction of 2026-12-22, live on the map, about 8 layers, each with a mask that can
  be edited by hand; to be settled in phase 11). Open is how to go through the layers:
  - the owner's idea A: step by step, a layer is applied when the next one starts, and editing an earlier layer clears
    the later ones;
  - the owner's idea B: set the parameters and run all layers at once;
  - recommended to the owner, not yet accepted: B first, then any layer can be opened and changed, and the later ones
    are recomputed instead of cleared; brush work that no longer fits the new ground stays and the map check reports it.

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
