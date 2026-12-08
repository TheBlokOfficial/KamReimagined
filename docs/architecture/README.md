# Architecture

Index of the architecture documents; they describe how the code is built now and are kept current on change.

**[overview.md](overview.md).** Architectural goals, layers, the module list with allowed dependencies, data and
command flow, cross-cutting rules and open questions. The authority on modules and edges.

**[sim.md](sim.md).** The inside of the simulation (`kr::sim`): tick order, state ownership, the system pattern.

**[economy/README.md](economy/README.md).** The economy inside `kr::sim` (houses and wares, production, logistics and
the market, construction, people, statistics), one file per mechanism, with the interface an AI uses.

**[saves.md](saves.md).** The save file: container layout, what each block holds, versions and the layout fingerprint
test.

**[game-map.md](game-map.md).** Proposal for where the missing parts of the game go; not binding, every new module or
edge needs an ADR.

Decisions behind these documents are in [../decisions/README.md](../decisions/README.md).
