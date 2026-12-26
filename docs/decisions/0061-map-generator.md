# ADR-0061: The map generator, first version

- **Status:** Superseded by [ADR-0064](0064-generator-elements.md)
- **Date:** 2026-12-23
- **Decided by:** user (direction) and orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context

One action in the editor has to give a different, natural looking, playable map each time, for any number of players and
teams and for every map size. Later components (more kinds of barrier, lakes, hand-painted masks, rebuilt passes) stand
on how the map is composed, so the composition has to be right from the start while the components stay few. The result
is finished by hand in the [layer stack](0060-editor-layers.md). Detail: [map-generator.md](../design/map-generator.md).

## Decision

**The plan comes first.** It divides the map into regions; barriers may stand on the borders between them, with openings
left in them, and ground is open unless a border closes it. Components then turn areas of the plan into terrain, and the
finished map is checked on the game's passability rules. The generator thus knows what each barrier is for, players are
separated by construction, and a leak is a bug rather than bad luck.

**No decision table.** A table of cases per number of players and teams does not hold up as the cases multiply. Only the
conditions of play are hard rules: room to build, a full set of deposits within reach, legal mine sites, everybody
reachable, nothing leaking through what the plan closes. Everything else is a quality measured on the plan with broad
tolerances that reject clearly bad ones. The seed draws among the acceptable; no score picks a best one. Numbers of
entrances, crossings and ways are not prescribed.

**Character is a set of continuous values drawn from the seed**, such as openness or wetness. They divide one budget of
ground rather than set sizes independently.

**Every size has a class**: fixed by play, large elements whose number follows the plan and whose extent follows the map,
or widths that grow slowly and are capped. Extra area goes into fewer, larger shapes and calm ground, so large maps do
not turn into scatter.

**Components take an area mask, a seed and the terrain below, never the plan**, so a river or a wood painted by hand
works the same way.

**A player gets a start location only**, on ground fit for a town, and no houses, wares or units. The map's author places
them; the generator needs nothing but the place.

**The module `mapgen`** (`src/mapgen`, DEPS `core data sim content mapdoc`) is used by `game` and `tools/mapgen`, with no
GL, UI or platform. It is a pure function of settings, rules and seeds, in integers and `Fixed` only, so that the same
seed gives the same map across builds. A headless tool writes maps, pictures and a report per seed; quality is judged on
those pictures.

**In the editor the generator is a subtab of the Terrain tab**, a page rather than a brush.

## Alternatives considered

- A coarse annotated grid as the plan → blocky shapes.
- A raster of roles only → loses which areas a barrier separates and where its openings are.
- Ways stamped into rock as the whole movement space → little is left open, and larger maps get ever more rock.
- Noisy Voronoi cells → maps read as cells.
- Noise filling the barriers → rivers come from nowhere. Blobs grown from seeds → gaps between them leak.
- A weighted score picking the best plan → pulls every map to one shape and needs weights that mean nothing.
- Hard counts per mode → a case table.
- Repairing until a map passes → may never converge; only rejecting → wastes work on small faults. A bounded
  combination of both is used.

## Consequences

- One set of rules covers any players and teams, and a mask and a seed are enough for later hand work.
- Quality is not proved by tests: it is read from picture sheets, and tolerances and ranges are tuned on them.
- A run may find no acceptable map and then has to say why.
- A generated map is not ready to play until its author places houses and people.
- [overview.md](../architecture/overview.md) gains the module `mapgen`; the value noise moves from `sim` to `core`.
- The Generator subtab takes the place of the tab foreseen in [editor.md](../design/editor.md) and
  [editor-panel.md](../design/editor-panel.md).
