# Work cycle of a house worker

Part of the [economy architecture](../README.md). Spec: [economy-g3-production.md](../../../design/economy-g3-production.md),
[ADR-0019](../../../decisions/0019-economy-g3.md); woodcutter: [ADR-0015](../../../decisions/0015-economy-g1.md). Code:
`house_work.cpp`.

A house worker owns a `WorkTask` with phase `Rest`, `Work` or `Field`; `updateWork` runs after `updateGoHome`, so a task
released in a tick is followed by the next in the same tick (#38). `houseAnimation` derives the drawn animation from the
task step; nothing is stored for it.

- **Rest, then start.** A hungry unit first eats or walks ([inn.md](../people/inn.md)). A house with `fieldWork` plans a
  field trip (`planFieldWork`). Otherwise an indoor cycle starts only if `canStart` holds (every consumed ware present,
  every produced ware's output below `kMaxWareOut`). An order house first checks the workshop gate (`outputSumLimit`) and
  `pickOrder` takes a slot sequentially after `lastOrderProduced`, skipping slots lacking inputs; the order is spent and
  `WareOrderCompleted` emitted then, so an interrupted cycle still costs it. Inputs leave `wareIn` at the start and never
  come back; a house destroyed mid-cycle loses them.
- **Steps.** `houseSteps` (unrolled by the loader, at most `kMaxHouseSteps`) play in order; length is one rule over step
  index and plan length (`stepTicks`, `stepWait`: frames times the exact-fraction `repeat`, rounded half to even in
  integers, then the C2 reduction). After the last step one tick passes, the product goes into the output slot
  (`resProduction`), the house returns to `Idle`, the worker rests, `markLogisticsDirty` runs, `countProduced` feeds
  [statistics](../statistics.md). Product by data flag: plain recipe (`consumes`, `produces`) all `produces`; order house
  (`recipes`) the picked slot; beast house (`beasts`) only when a beast is released; mine (`oreArea`) only if the dig
  succeeds ([deposits.md](deposits.md)).
- **Beasts.** Swine farm and stables take corn at the start; at the end `ageBeasts` draws one of `beastAge[5]` (stateless
  `RngKey`, domain Work, salt `Beast`, subject the house slot), adds 1, releases the highest slot above
  `kBeastReleaseAge` and resets it; none released, no product. Ages are saved.
- **Field cycle.** A `Field` plan carries `field` (`FieldAction`), `target`, `stand` and a `FieldStep` (`Leave`, `GoOut`,
  `ToSpot`, `Check`, `Pause`, `Work`, `BeforeEffect`, `AfterEffect`, `Return`, `Enter`, `Store`); `updateFieldWork` is the
  state machine; work phases come from `FieldWork::phases` in `work_plans.json`. `fieldEffect` happens once at the end of
  the swing (fish: the tick the pull ends). A lost cycle (`lostCycle`) walks home empty and spends the cycle. A house with
  `houseSteps` too (quarry, vineyard) runs them after a successful trip; otherwise `Store` adds the product after one
  tick. A home that disappears mid-trip makes the worker give up and seek a new home.
- **Retarget.** `canWorkAt` is checked each tick of the walk; a target gone or taken abandons it. On arrival the target is
  re-checked; on failure `replan` searches again with the old target excluded; none found, home without a ware. A corn cut
  found cut becomes a sow. A failed fish effect does not retarget.

## Worker kinds

Every search is a stateless draw (`core::RngKey`, domain `Work`, subject the unit slot, nonce the tick, a `WorkSalt`) over
candidates in a fixed order, so the result depends on neither fill order nor other units' draws.

| House | Target | Search |
|---|---|---|
| woodcutter | chop, plant | tiles in the `fieldRange` metric, row scan (`planWoodcutterWork`) |
| quarry | stone | walk area of the door, row-major; a stand tile with a stone stage above; `Stone` exhaustion only when no stand exists even ignoring busy ones |
| farm | corn cut, sow | `drawField` on registry corn, age 0 (sow) or 255 (cut), near list before far; a full corn output offers sow only |
| vineyard | wine | `drawField` on wine at age 255; a fresh search waits while the output is full |
| fisherman | fish | walk area, one candidate per stand and direction towards water with fish |
| mines | none | `oreCandidates` ([deposits.md](deposits.md)) |

**Woodcutter.** `House::woodcutterMode` (`PlantAndFell`, `FellOnly`, `PlantOnly`) limits the plan. With both allowed a
full trunk output forces planting, many trees force felling, else a draw weighs trees against spots (`ChopOrPlant`). The
spot is a distance-weighted draw (`pickSpot`). `cuttingPoint` picks the stand among the four tiles around a tree's
vertex by slope and refuses the tree while a reachable one is held by a working unit. A planted spot passes `canPlantAt`;
stumps first. `NoTrees` exhaustion is set when no tree is in range (in `PlantOnly`, no spot).

## Inputs and outputs

Reads: `HouseEconomy`, `TreeRules`, `FieldStages`, animation frame counts, terrain, passability, walk-connect areas.
Commands: `SetWoodcutterMode`, `SetWareOrder`. Events: `TreeFelled`, `HouseExhausted`, `WareOrderCompleted`. Writes: house
slots, `workState`, `exhausted`, `beastAge`, order counters, terrain objects and deposits.

## Invariants

`WorkTask::visit` bounds; a cycle starts only while every product slot is below `kMaxWareOut`; draws are stateless, so
draw order across units does not matter.

## Deviations from Remake

#38 (next step in the same tick), #45 (woodcutter modes as in Remake). Internal: stateless draws, candidates by tile index.

## Gaps

- Tuning constants in code, not data: `kMaxWareOut`, `kChopAlwaysAbove`, `kBeastReleaseAge`, the near-field radius in
  `drawField`, the chop-or-plant share.
- `planFieldWork`, `canWorkAt`, `fieldEffect` are per-kind switches; ADR-0019 section 6 wants one search and one effect
  function per kind with per-kind data (range, phases, product are data today).
- `house_work.cpp` also holds `houseAnimation` and `trainingPhase` (render and school concerns).

## Tests

`house_work_test` (step waits, sawmill cycle, animation restart, save mid-cycle), `woodcutter_plan_test`,
`work_plans_test`, `work_plans_kam_remake_test`; scenarios `woodcutter_*`. Not covered: other indoor houses' tick totals,
order rotation, beasts, farm and vineyard trips and retarget, the fisher.
