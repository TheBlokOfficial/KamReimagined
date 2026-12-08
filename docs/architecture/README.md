# Architecture

Index of the architecture documents; they describe how the code is built now and are kept current on change.

**[overview.md](overview.md).** Architectural goals, layers, the module list with allowed dependencies, data and
command flow, cross-cutting rules and open questions. The authority on modules and edges.

**[sim.md](sim.md).** The inside of the simulation (`kr::sim`): tick order, state ownership, the system pattern.

**[economy/README.md](economy/README.md).** The economy inside `kr::sim` (houses and wares, production, logistics and
the market, construction, people, statistics), one file per mechanism, with the interface an AI uses.

**[movement/README.md](movement/README.md).** Movement inside `kr::sim` (grid and occupancy, pathfinding, walking,
unit interaction, animals, group orders and formations), one file per mechanism.

**[combat/README.md](combat/README.md).** Combat inside `kr::sim` (enemy detection, melee and ranged fights,
projectiles, hit points and death, group fighting, storm and house attack), one file per mechanism.

**[content/README.md](content/README.md).** How a map, a mission, a scenario and a save become a world (`kr::content`)
and the terrain model and generator in `kr::sim` (map and mission import, world and match assembly, catalogues,
scenario test format, runtime packs, data files), one file per mechanism.

**[saves.md](saves.md).** The save file: container layout, what each block holds, versions and the layout fingerprint
test.

Decisions behind these documents are in [../decisions/README.md](../decisions/README.md).
