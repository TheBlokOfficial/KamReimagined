# 2026-11-05: session 64, G2 opened, construction research

## Scope

- In scope: opening stage G2 (construction: house plan, builders, building site, roads and fields, build menu),
  Remake research E12–E15 plus the build menu and construction render, a code map of the current code for G2.
- Out of scope: design notes, design review, ADR and slice list (main-context notice point reached after research;
  they move to session 65), crop growth (G3), any code.

## Done

Research reports in `docs/research/kam-remake/`, indexed in its README:

- [economy-construction-assign.md](../research/kam-remake/economy-construction-assign.md) (E12): job lists, builder
  matching, priorities, cadence.
- [economy-construction-road-field.md](../research/kam-remake/economy-construction-road-field.md) (E13): road, corn
  and wine tasks with ticks, wares and interruptions.
- [economy-construction-house.md](../research/kam-remake/economy-construction-house.md) (E14): site digging, wood and
  stone progress, completion, repair.
- [economy-construction-placement.md](../research/kam-remake/economy-construction-placement.md) (E15): plan validity,
  marker kinds, erase rules, house locks.
- [gui-build-menu.md](../research/kam-remake/gui-build-menu.md): Build tab layout, cursor modes, drag painting,
  commands.
- [construction-render.md](../research/kam-remake/construction-render.md): cursor markers, plan ropes and fences,
  wood/stone reveal, and §4 the build reveal mask.

Code map: [g2-code-map.md](../design/economy-recon/g2-code-map.md), pinned to `7805f3f`. Two reports
(house, placement) are about 13.5 KB, over the 10 KB guide; kept as they are.

## Decisions

- G2 design is split into two notes, like G1: sim (`docs/design/economy-g2-construction.md`: plans, builder
  assignment, dig/build/road/field tasks, site state, placement, repair, locks) and UI/render
  (`docs/design/economy-g2-build-ui.md`: Build tab, cursor modes and markers, plan ropes and fences, construction
  render).
- The build reveal mask needs no generation: Houses.rxx stores it per pixel for the wood and stone sprites, and our
  importer already reads that byte as `teamMask` (`rxx_file.cpp:170-179`). The reveal direction is still unverified
  (dump one house mask to PNG during implementation).
- Directions for the sim note (to be confirmed by its design review): a site is a `House` in a build state
  (digging, wood, stone, done), so delivery targets, damage, `destroyHouse` and `houseAt` keep working; `TileLock`
  gains Fenced and Digged with `housesMatchTerrain` extended; house and field plans are separate pools with a tile
  index; the builder cost is integer `100·max + 41·min` per tile plus 500 per assigned builder, ties by pool slot;
  `MAX_WORKERS` goes to `houses.json`; flattening uses integer round-half-even (`terrain-resources.md` Q7).
- Not in G2 because the systems do not exist yet: the "revealed tile" placement rule (no fog of war in the
  simulation; phase 4) and build sounds (no audio; phase 5). Both are noted as later hooks.
- Fields: the simulation has no field state today (mission fields are map objects plus a dig overlay). G2 needs a
  minimal one (tile 62 for a new corn field, 55 for wine, field age), growth stays G3.

## Open

Questions for the owner, each with a recommendation:

1. **Repair priority.** Remake r16397 sends idle builders to repairs first; the original KaM sent them last (known
   only from a source comment). Recommendation: Remake's order, since r16397 is the behaviour reference.
2. **Builder assignment cadence.** Remake assigns once every N ticks per hand (N = number of hands). Recommendation:
   every tick, the same choice as deviation #31 for carriers; the difference is at most N × 100 ms of latency.
3. **Half-dug road or field after a builder dies.** Remake leaves the dig overlay and nothing finishes it.
   Recommendation: keep it (faithful); the player can plan the tile again.
4. **Right click with the Build tab open.** Remake leaves the tab and also gives the normal right-click order.
   Recommendation: keep it.

Other open points go into the design notes: units standing on a planned tile, which map objects a house may cover,
the serf hand-over quirk at road phase 3 (recommend a clean "wait until phase 4"), measured ticks per hammer hit
(scenario), original `MAX_WORKERS` values.

## Next sessions

1. **G2 design notes and design review** (session 65): the two notes above from the six reports and the code map,
   with the owner's answers to Open; `reviewer` per note; then ADR-0018 (economy G2) and the slice list in the
   roadmap. Read: this note, [g2-code-map.md](../design/economy-recon/g2-code-map.md), the reports' "For the design"
   sections, ADR-0015 for the G1 model.
2. **G2 implementation** per the ADR, mechanics pipeline with a mapping slice before each `sim` slice.
3. **Owner check of G1 in game** and the review session `c45fb84..main`, when the owner picks them.

## State

- Branch: `main`, documents only in this session; pushed.
- Tests: no code change; last quick suite 872/872 (session 63).
- Not reviewed: `c45fb84..main` +25344/−9330 lines, 334 files (unchanged by this session).
