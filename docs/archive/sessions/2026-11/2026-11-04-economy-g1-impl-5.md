# 2026-11-04: session 61, G1 carrier assignment, delivery phases, house panel

## Scope

- In scope: G1-8b (assignment), G1-9a (delivery phases) and G1-10a (house and store panel) from the
  [roadmap](../../../roadmap.md) queue.
- Out of scope: G1-9b (better target, abandonment, from-the-spot orders, new target on destroy), the carried-ware
  render, chimney smoke (G1-10c), G2 research, the review session.

## Done

Each slice had a mapping slice first. Feature branches were built warning-free and passed the quick suite, then were
merged into `main` and pushed. Quick suite 861/861 on `8ace8f9`.

- G1-8b part 1: `DeliverTask` in `UnitTask`, `assignCarrier`, two-way record↔carrier check in
  `deliveriesMatchHouses`, before-pickup cleanup (carrier `kill()`/`removeUnit` and `destroyHouse` close records),
  the rerun flag (not saved) with `setLogisticsEveryTick` for tests, and the serf type found by key `serf`. Save v29.
  `8d6fea5`.
- G1-8b part 2: `src/sim/src/logistics.cpp` `World::updateLogistics()` runs per player after the passability update,
  only when due. Fast cost ×100 everywhere, exact cost (`routeLength100`) for the 5 best, the L12 extras ×100, noise
  from `RngKey` (Logistics, offer slot << 16 | demand slot, tick, `LogisticsSalt::Pass`), both L15 branches.
  `dd7f20a`. Tests: the change-only vs every-tick gate, and save after an automatic assignment. `isStore` moved to
  `ware_slot.hpp`. `c2408fe`.
- G1-9a-A: `Unit::insideOf`. `enterHouse(unit, house)`, `leaveHouse` and `finishEntry` work for any house. Eviction
  on destroy goes by `insideOf`. Save v30. `c35120a`.
- G1-9a-B: `src/sim/src/deliver.cpp` `updateDeliver`, phases ToSource → InSource (pickup at the start of 5 ticks) →
  ToTarget → InTarget (hand-over after 5 ticks). `Delivery::pickedUp`: `closeDelivery` then skips the source, and a
  hand-over is "add the piece, then `closeDelivery`". A failed walk closes the record. A free serf inside steps out.
  On destroy, carriers walking to the house stop. `fa11b19`.
- G1-10a: the house page shows the worker icon (greyed without a worker, `141 + unit id`), "Needs/Delivers" captions,
  and ware rows of up to 5 icons. The store page is a 28-cell grid with `-` and `10k`. `GameInput::Options::wares`
  carries the ware table. `a2e75ec`. Layout research
  [economy-house-panel-layout.md](../../../research/kam-remake/economy-house-panel-layout.md), `f74e7a0`.

## Decisions

- Extras in L12 are in tiles in Remake, so in the ×100 cost they become `below(10)·100`, `+100000` and `+2000` per
  piece. E9 rule 1a stays out (not in L12). L7 is a constant `Norm`, with no saved field.
- L15 second branch: the pair cost has no carrier leg; the carrier is picked by its own leg. Logistics filters houses
  and carriers by owner. The possible-delivery count includes only pairs some free carrier reaches (stricter than
  Remake; brief).
- The carrier record is closed in `kill()` (not `startDying`), because the exchange branch overwrites the task
  without dying. `closeDelivery` itself returns the carrier to `NoTask`.
- `insideOf` was added next to `insideHouse` (rather than replacing it) so that the readers of `insideHouse` stay
  unchanged.
- On the way to the target the carrier uses `RoadLeadIn` when it is off the road network (after a side step).
  `DeliverTask::walking` (saved) separates "walk failed" from "walk not given yet".
- The store grid order equals our ware-id order, so there is no order table.

## Open

- Owner in game: door step, hands and tree fall (session 60); house and store panel (does the worker icon map right
  for every citizen?). The serf shows no carried ware yet.
- In the test world the first grain reaches the mill at tick 506. That looks long but is unchecked against Remake's
  pace. The G1-9c scenario will show it on real data.
- Missing L23 parts: `Stay(60)` after stepping out and the `?` thought (G1-9b).
- A failed walk loses a picked-up ware; G1-9b replaces this with L20 new targets. When the target is destroyed after
  pickup, the ware is lost (L22-like) until then.
- D5 (door times from `unit.dat`, pinned by a real-data test) has no test yet.
- `logistics.cpp` is 293 lines, one slice over budget; split it if G1-9b grows it.
- Panel leftovers (out of scope): construction page, demolish question, delivery-mode and repair buttons, logo,
  woodcutter radio and depletion message, store flags, hungry-worker icon, red "closed" triangle.
- `evictWorker` now evicts any unit; the name is stale.
- Older open items stay as in [session 60](2026-11-04-economy-g1-impl-4.md#open).

## Next sessions

1. **G1-9c scenario**: `tests/data/scenarios/serf_store_to_sawmill.json`. A store seeded with trunks, a sawmill
   linked by road, one serf. Expect sawmill `inputMin` trunk 1 `By` N and store stock falling, with N measured on
   real data. The README vocabulary already covers this. The ticks must be measured, so it is a slice of its own.
2. **G1-9d carried-ware render** (parallel worktree possible): snapshot `carry` derived from `DeliverTask` and
   `pickedUp`, drawn from `serfCarry[ware][dir]` (`unit_dat.hpp:19,29,93`, `docs/research/kam-remake/unit-render.md`
   :21-22,54) in place of the hand layer. Check the loop-index to ware-id mapping first.
3. **G1-9b**: logistics.md L17, L19, L20, L22, L23 and the loop determinism test. Mapping slice first.

## State

- Branch: `main` `8ace8f9` plus this session's documents; pushed.
- Tests: quick suite 861/861.
- Not reviewed: `c45fb84..main` +23881/−9311 lines, 322 files (this session +1393/−77, 27 files).
