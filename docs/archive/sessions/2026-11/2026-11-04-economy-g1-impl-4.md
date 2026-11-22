# 2026-11-04: session 60, G1 door step, woodcutter render, logistics counters

## Scope

- In scope: G1-4c (door step), G1-10b (hand layer, chop pose, tree fall), G1-8a (offers, demand, delivery records)
  from the [roadmap](../../../roadmap.md) queue.
- Out of scope: assignment and cost (G1-8b), the delivery task (G1-9), the house panel (G1-10a), chimney smoke
  (G1-10c), G2 research, the review session.

## Done

Every slice had a mapping slice first (contract, session 59). All code went through feature branches, a warning-free
build and a green quick suite, then was merged into `main` and pushed.

- G1-4c door step: going in, the unit steps from the street tile onto the entrance tile, holding it, visible on 9 of
  the 10 ticks and inside from the last; going out, it steps from the entrance tile to the street tile, else to a
  free side tile (Work RNG, `WorkSalt::DoorSide`), else waits inside. `World::finishEntry` is called after the step
  advance in `unit_walk.cpp`. Scenario `woodcutter_door_blocked` (a militia group on the street tile); the chop and
  plant scenarios pin "not inside while stepping". No save bump (layout unchanged, v27 saves load). `2304b5e`,
  `4e24d7b`.
- G1-10b1 hands: `handLayerOf(unit, kind)` in `snapshot.hpp` and `UnitSnapshot::hand`; `addUnit` pushes a second
  sprite at body key + 1. Woodcutter: `WalkBooty` out to chop, `WalkTool2` back with the trunk, `WalkTool` out to
  plant, `WalkArm` otherwise; civilians only (a soldier's `WalkArm` is its flag). Chop pinned on Work frame 5 for the
  10 + 20 ticks around the fall, plant end on frame 0, arrive ticks on walk frame 0. `08087af`.
- G1-10b2 tree fall: `GameSession::m_fallingTrees` from `TreeFelled` events, drawn over the stump through the
  map-object path, frame `tick − start`, gone after `count − 1` ticks; not saved. `bd05289`.
- G1-8a: `House::reservedOut`, store `reserved`, `Pool<Delivery>` (`delivery.hpp`), `offeredWares`, `openDemand`,
  `openDelivery`, `closeDelivery`, `updateInputDemand` (L5), `deliveriesMatchHouses` as a debug assert and a load
  check; shared `ware_slot.hpp`; save version 28. Tests in `tests/sim/delivery_test.cpp`. `35f9e9a`, `a955998`,
  `2972ad3`.
- Research [economy-woodcutter-render.md](../../../research/kam-remake/economy-woodcutter-render.md). `571d107`.
- Quick suite 853/853 on `a0bf2ca`.

## Decisions

- L5: a negative demand change occurs in G1 (mission `ADD_WARE` into a house with open demand 5); it cancels only open
  demand. The design note row is updated.
- The door step uses `startStep` with a Stay/AbandonWalk action instead of a new action type; the inside unit's
  `tile` is now the entrance tile, and the scenario "cannot pass" check exempts a unit on its own home's entrance.
- The swing keeps its frame reset at the start (Remake's "no reset" is an unverified inference).
- The falling-tree list lives in the game layer, filled from events, so the sim and the save format stay unchanged.
- Importance of demand (L7) waits for G1-8b, where the first field needs it.

## Open

- Owner in game: the door step, the hands and the tree fall (woodcutter scenarios,
  `kam_reimagined --scenario tests/data/scenarios/woodcutter_chop.json`).
- Destroying a house does not close its deliveries yet (G1-9b); until then the debug assert would fire if a house
  with an open delivery were destroyed, but nothing opens deliveries in the game yet.
- G1-9 pickup will need the record to know whether the source reservation is already released (e.g. a picked-up
  flag): a save bump then.
- `World::enterHouse` on a worker with no task lets GoHome give it a walk while it steps in; tasks are the only real
  callers. A guard or a comment may follow.
- `delivery_test.cpp` uses `const_cast` on pool entries to set `wareOut` and corrupt counters.
- `addInputWares` still finds the slot with its own code instead of `ware_slot.hpp`.
- Door-step and woodcutter pose leftovers are in the [backlog](../../../backlog.md) (Economy).
- From session 59: the comment at `house_work.cpp` ("no spot to plant is no exhaustion") contradicts the code; road
  connectivity 8 vs 4 neighbours.

## Next sessions

1. **G1-8b assignment**: cost of a pair (L10-L13), the run (L14-L16) and the logistics phase in the tick, from
   [economy-g1-logistics.md](../../../design/economy-g1-logistics.md) §4-5 and ADR-0015 points 6 and 10. Mapping slice
   first, then the implementer with the map in the brief.
2. G1-10a house panel can run in parallel in its own worktree.

## Next briefs

### G1-8b mapping

```
Agent: heliotrop:researcher, model sonnet; no note, map in the reply (<= 8 KB)
Return: spec extract of L10-L17 and ADR-0015 points 6 and 10; the World API from G1-8a (offeredWares, openDemand,
  openDelivery, closeDelivery, deliveries()); free carrier detection today (serf units, tasks); road-mode routing
  (RouteMode, roadConnected, components for R7) and the A* length call for the exact distance; the RngKey pattern
  and a free RngDomain value for logistics; the tick slot between m_passability.update and the snapshot
  (world.cpp ~680-697); how a "rerun needed" flag can be raised from house, unit and terrain changes.
```

## State

- Branch: `main` `a0bf2ca` plus this session's documents; pushed.
- Tests: quick suite 853/853.
- Not reviewed: `c45fb84..main` +22460/−9305 lines, 318 files (this session +926/−94, 34 files).
