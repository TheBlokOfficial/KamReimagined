# 2026-11-03: session 58, G1 implementation continued

## Scope

- In scope: G1 slices G1-5a, G1-5b, G1-2a, G1-2b, G1-2c, G1-4a, G1-4b and G1-6 from the roadmap queue.
- Out of scope: woodcutter, logistics, delivery, UI and render slices (G1-7 onwards), G2 research, military, the
  review session.

## Done

All slices were implemented on feature branches, built warning-free with a green quick suite, then merged into `main`
and pushed.

- G1-5a, tree age and growth: `sim/tree_growth.hpp` (`TreeRules`, `TreeAge`, 200-bucket wheel), ages from map objects,
  thresholds as `treeAges` in `map_objects.json`, sorted tree list saved and hashed. `7bc4889`.
- G1-5b, felling and planting: `World::fellTree`, `World::plantTree`, `TreeFelled` event, a stump under a house
  entrance or on its SE diagonal clears `Count − 1` ticks after the fall (`FallingTree` saved), tick-wide
  `m_tickDirty`, parser cases for `treeAges`. `6df8c82`.
- G1-2a, house economy state: `House` slots, demand counters, worker, `HouseWorkState`, unstaffed counter, exhausted
  flag, store stock (`kWareCount = 28`); the economy table is held by `World` (`houseEconomy()`), load checks.
  `9b78e71`.
- G1-2b, home and inside: `Unit::home`, `Unit::insideHouse`; `assignWorker`, `releaseWorker`, `enterHouse`,
  `leaveHouse` as the only writers of the link; inside units hold no tile, are invisible to combat and are not drawn
  (`placementOf` in `game`); `RngDomain::Work`, `Logistics`. `b672d7e`.
- G1-2c, mission wares: `ADD_WARE`, `ADD_WARE_TO_SECOND` into the player's first or second store; any negative amount
  becomes 65535 (`EnsureRange`), saturation at 65535, unknown ware or missing store ignored;
  `World::addStoreWares`. `6d7fc0a`.
- G1-4a, going home: `GoHomeTask` and `UnitThought` in `sim/citizen_home.cpp`, W1–W8; the route uses
  `RouteMode::RoadLeadIn`; barracks get no worker post (`workerPost: false` in `houses.json`). `6eeeae3`.
- G1-4b, cleanup: H5 counter and `HouseUnstaffed` event in `updateHouses()`; a worker inside a destroyed house comes
  out on the nearest free tile spiralling from the entrance, or dies without animation. `c91d144`.
- G1-6, indoor work cycle: `WorkTask` in `sim/house_work.cpp` with the C1 gate, C2 steps and rest, C6;
  `World::addInputWares` feeds inputs until logistics exists. Sawmill pinned: 2 planks exactly 306 ticks after the
  trunk is taken, the next cycle 49 ticks later. `973429c`.
- Backlog: an Economy section with recruits in the barracks and the relabel cost of tree growth.
- Quick suite 843/843 on `973429c`.

## Decisions

- Tree stages: the 200-tick period is a code constant (`kTreeGrowthPeriod`); only the stage ages are data. A stage
  marks the tile dirty only when `allBlocked` or `diagonalBlocked` changes.
- A felled tile leaves the tree list at once (a stump does not grow); every fall stays pending until `Count − 1` and
  the stump is removed only if the tile still holds it.
- Store stock is a fixed `u16[28]` in every house (56 bytes), not a variable-size state; `wares.json` must have 28
  entries or loading fails.
- The worker link has one writer pair in `World`; the load check requires both directions and that an inside unit
  has a home.
- Barracks: a `workerPost` flag in `houses.json` (default true), not `overrides`, so the `houses.dat` comparison still
  checks `worker: recruit`.
- Mission stores are found by script id 11 (`htStore`); the World setter accepts any house whose table row has
  `accepts == Any`.
- The evicted worker is placed inside `destroyHouse`, not in its next update as Remake does, so no save holds a unit
  inside a house that is gone.
- Work cycle: a new `UnitTask` alternative (`WorkTask`), asked for in the same tick the 5-tick entry stay ends (E4 §2).
  A house with field work counts as "no plan" until G1-7a.

## User decisions

- Session logs are written in English from now on.

## Open

- Road network connectivity: 8 neighbours here, 4 in Remake (`wcRoad`, `pathfinding.md:126`, unchecked in game); to
  decide once the loop runs in game.
- The market has no `accepts`: research gives no rule (G5).
- Sapling species: Remake chooses by tile id, `sim` knows only corner kinds — a mapping in data in G1-7a.
- A kill reaching a unit inside a house (hunger, scripts) clears its home but leaves it inside, which the load check
  rejects; to handle when such a kill exists (G4).
- Saving between `destroyHouse` and the end-of-tick sweep fails to load; only tests that call `destroyHouse` between
  ticks hit it, since commands run inside the tick.
- `map_objects.json` is read twice (`loadSimData` and `loadImportData`).

## Next sessions

1. **G1 implementation, continued** from G1-7a in the [roadmap](../../../roadmap.md) queue. Read this note,
   [ADR-0015](../../../decisions/0015-economy-g1.md) and the code maps.
2. G2 research, military, the review session: on the user's request.

## Next briefs

### G1-7a: woodcutter planning

```
Agent: heliotrop:implementer, model opus; branch feat/economy-g1-woodcutter
Goal: the woodcutter's plan — range, chop or plant, tree and spot choice, sapling species — rows T1-T5 and C7 of
  economy-g1-production.md, research economy-trees.md §1 and §2.4. No walking or field work yet (G1-7b).
Facts: WorkTask (sim/house_work.cpp, 973429c) treats a house with field work as "no plan" and retries every
  max(WorkerRest,1)×10 ticks — the plan hooks in there; the C1 gate applies to the plan's products (a planting plan
  has none, so 5 trunks in the output make it plant). Trees: m_trees (sorted TreeAge), TreeRules (startAge,
  felling, isSapling, plantAge), fellTree/plantTree. Sapling species by terrain: Remake uses the tile id table in
  economy-trees.md §2.4, sim knows corner kinds only — add the mapping to data (map_objects.json or terrain data).
  RNG through RngKey with RngDomain::Work, subject = unit id, nonce = tick, salt = purpose; candidates in row-scan
  order; T4 weights fixed-point with isqrt.
Tests: data mapping parser cases; plan choice deterministic for a fixed seed.
Size: ≤ ~150 production lines; read only the edited places.
```

## State

- Branch: `main` `973429c` plus this session's documents; pushed.
- Tests: quick suite 843/843.
- Not reviewed: `c45fb84..main` +19779/−9291 lines, 296 files (this session +1734/−64, 42 files).
