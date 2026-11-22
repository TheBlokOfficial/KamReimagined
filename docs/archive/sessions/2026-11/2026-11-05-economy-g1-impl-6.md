# 2026-11-05: session 62, G1 carriers finished (G1-9b, G1-9c, G1-9d)

## Scope

- In scope: G1-9c (store → sawmill scenario), G1-9d (carried-ware render) and G1-9b (logistics.md L17, L19, L20,
  L22, L23 and the loop determinism check) from the [roadmap](../../../roadmap.md) queue.
- Out of scope: chimney smoke (G1-10c), G2 research, the review session, thought render.

## Done

Every slice was built warning-free, passed the quick suite, and was merged into `main` and pushed. The quick suite
was 868/868 on `3d17130`. G1-9b had a mapping slice first,
[g1-9b-code-map.md](../../recon/economy-recon/g1-9b-code-map.md) (`9910eba`).

- G1-9c: the scenario vocabulary gained `roads` (a list of `[x, y]` road tiles). Scenario
  `serf_store_to_sawmill.json` measures one serf: assigned at tick 2, trunk out of the store at 43, first trunk in
  the sawmill at 134, the second at 307. That is about 10 ticks a tile, so the 506 ticks seen in session 61 came from
  that test world. The shared terrain check now accepts a unit stepping into or out of any house, not only its home.
  `461a0d5`.
- G1-9d: the snapshot carries `carry` (a ware id from `DeliverTask` and `pickedUp`, with no new state). The game
  draws `serfCarry[ware][dir]` in place of the hand layer. The `serfCarry` index equals our ware id. `35ca57a`.
- G1-9b slice 0+1: the pass's cost helpers moved to `src/sim/src/logistics_cost.hpp`. A free serf now loops
  `Stay(60)` and rolls a 50% `?` (`UnitThought::Quest`) at the start of each stay. An order interrupts the stay.
  `059591d`.
- G1-9b slice 2 (L20, L22): with a ware in hand, a lost target or a failed walk makes the carrier look for a new
  target from where it stands. It tries demands first, then any store of the owner, and pauses 5 ticks with `?` in
  the new `DeliverPhase::Rethink`. With no target the ware is lost. `findNewTarget` lives in
  `src/sim/src/delivery_target.cpp`; the counters move through `retargetDelivery`. `2def58f`.
- G1-9b slice 3 (L19): at pickup, `findBetterTarget` re-rates the target with the pass's pair cost and
  `BetterTarget` noise, and the old target wins ties. `exactLength` exists once, in `logistics_cost.hpp`. `5df0446`.
- G1-9b slice 4 (L17): after a hand-over, `takeOrderFrom` gives the carrier the best order leaving that house,
  picked up in the same tick. Without one, the carrier takes over a delivery from that house whose carrier is still
  walking there. `3d17130`.
- G1-9b slice 5: scenario `serf_sawmill_loop.json` (3 serfs, carpenter, store ↔ sawmill). First trunk at 134, first
  timber in the store at 594. The scenario runner's replay and mid-run save checks are the loop's determinism test.
  `3199dc6`.

## Decisions

- The `?` is rolled again at every `Stay(60)` (E11 `U:933-942`). Remake skips the roll on the first stay after a
  task; we do not model that.
- On-the-spot orders (L17) run before the global pass, because they happen in the unit update.
- A target destroyed while the carrier is inside it loses the ware, because the house is gone.
- A source destroyed after pickup keeps the ware: the record's `source` is emptied and the carrier walks on, as in
  Remake. Before pickup the record closes, as before.
- `destroyHouse` frees the target's counters at once and empties the record's `target`, so no save names a freed
  house. `deliveriesMatchHouses` skips the source checks for picked-up records.
- No save bump for `Rethink`: a new enum value does not change the layout fingerprint, and the version test rejects
  two versions with the same fingerprint. The save stays v30.
- L19 treats stores as candidates under the pass's store rules; pairs need a road connection. The takeover in L17
  uses the fast cost only, as the spec says (Remake also runs an exact phase there).

## Open

- Owner in game: the carried ware, carriers re-planning after a destroyed target, and the older items from session
  61 (door step, hands, tree fall, house and store panel).
- After repeated walk failures a carrier can switch between two targets forever, with a 5-tick pause each time.
- Thoughts (`?`) are state only; nothing draws them yet.
- Road connectivity counts 8 neighbours, Remake counts 4 (roadmap, still open).
- D5 (door times from `unit.dat` pinned by a real-data test) has no test yet. The name `evictWorker` is stale.
- Behaviour tests from §10/§11 of the logistics note wait for the review session.
- An old worktree `.claude/worktrees/agent-ace40d6ba2829864b` (detached, `5b51269`) predates this session.

## Next sessions

1. **G1-10c chimney smoke** from a working house (`game`, `render`, ~80 lines, no research). It closes the G1 queue.
2. **Owner check of the G1 loop in game**: woodcutter → store → sawmill → store, with the carried ware. The phase
   state is the owner's to change.
3. **G2 research** (E12–E15: construction, workers, building site, roads and fields, build menu) once the owner
   opens G2.

## State

- Branch: `main` `3199dc6` plus this session's documents; pushed.
- Tests: quick suite 868/868.
- Not reviewed: `c45fb84..main` +24845/−9311 lines, 328 files (this session +1025/−143, 22 files).
