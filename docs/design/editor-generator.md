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
