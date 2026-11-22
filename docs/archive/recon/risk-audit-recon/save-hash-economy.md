Pinned to commit 93e2124

# Risk audit: save and hash coverage, economy (part 2 of 2)

**Scope.** `src/sim` economy state changed in `c45fb84..main` (85 files, +12955/-2111), judged on the current state.
Units' movement, groups, combat and projectiles were left out (part 1).

**How it works.** One template, `World::visitFields` (`src/sim/src/world.cpp:2251-2502`), serves the save, the load,
the state hash (`HashArchive`) and the schema fingerprint (`SchemaArchive`). So every field that is saved is also
hashed and fingerprinted, and `worldSchemaFingerprint` (`src/sim/src/world_save.cpp:64-80`) also covers every
`UnitAction` and `UnitTask` alternative and a pool with a free slot. Load builds a fresh `World` and commits only on
success. After that, `rebuildCaches` (`world.cpp:421-435`) and `rebuildPlanIndex` (`plan.cpp:64-87`) rebuild every
derived structure: passability, occupancy, snapshots, the tree and field growth wheels, and the plan index.

**Covered (no finding).** All of this state is saved, hashed and validated: houses (slots, stock, reservations,
orders, beasts, school queue, recruits, rally point, inn eaters, market, delivery mode, accept and take-out flags,
woodcutter mode), deliveries (`deliveriesMatchHouses` recounts every reservation and in-transit counter from the
records), food demands, house and field plans with their builder links, trees, falling trees, fields, unlocks,
locks, unit choices, distribution, and the WorkTask, DeliverTask, BuildTask, EatTask, HungryWalkTask and GoHomeTask
fields. The growth wheels match after a load. A wheel bucket is keyed by tile, entries are deduplicated, a growing
tree is never removed (`fellTree` needs full age), and a stale field entry behaves like the rebuilt one. An
off-map rally point is guarded where it is used (`group_order.cpp:171`), and so is an off-map ore target
(`ore_dig.cpp:55`).

| # | Severity | Where | Field | What goes wrong | Fix |
|---|---|---|---|---|---|
| 1 | missing validation, UB | `src/sim/include/kr/sim/house.hpp:209-210`, `src/sim/src/world.cpp:54-57` (`forEachPlanTile`) | `House::x`, `House::y` (raw `int32`, unchecked) | A hostile save with `x = INT32_MAX` makes `housesMatchTerrain` compute `x + column - kHousePlanPositionColumn` before `containsTile`. That is signed overflow, so the validation itself has UB. | In `House::visit` (or at the top of the `housesMatchTerrain` lambda), check `x` and `y` lie in `[0, terrain width or height)` before any plan arithmetic. |
| 2 | missing validation, UB | `src/sim/include/kr/sim/plan.hpp:29-30`, `src/sim/src/plan.cpp:94-97` | `HousePlan::x`, `HousePlan::y` | The same overflow in `data::forEachFootprintTile` inside `plansMatchWorld`, which runs before its `containsTile` check. | Check `containsTile(plan.x, plan.y)` before `forEachFootprintTile` in `plansMatchWorld`. |
| 3 | missing validation | `src/sim/src/world.cpp:174-179` | `House` position | `forEachPlanTile` silently skips plan tiles off the map. A loaded house that is partly or wholly off the map passes, but `plansMatchWorld` (`plan.cpp:96`) requires every footprint tile of a plan on the map. Later entrance and door code (the worker's exit tile, serf walks to the door, `updateFallingTrees` `entranceAt`) then works on a house no placement path can make. Its crash paths were not traced. | In `housesMatchTerrain`, set `valid = false` when any plan tile is off the map (mirror `plansMatchWorld`). |
| 4 | missing validation, counter vs records | `src/sim/include/kr/sim/hand_stats.hpp:34-45`, `world.cpp:2300-2302` | `HandStats` (`quantity`, `wip`, `open`, `training`) | The only check is `open <= quantity`. Nothing compares the counters with the houses, plans, units or school queues. A corrupt save shows wrong statistics forever, and a later `--stats.wip` (`plan.cpp:281`) or `--...training` (`school.cpp:173`) wraps to 65535. No sim decision reads them, so there is no determinism break. | After the plans load, recount the HandStats from the pools and require equality, or rebuild them from the records instead of saving them. |
| 5 | risk (uncertain) | `src/sim/include/kr/sim/world.hpp:1317`, `world.cpp:2013-2019` | `m_pending` (enqueued commands) | It is neither saved nor hashed, and it has no "not state" comment unlike its neighbours. A save taken after `enqueue` and before the next `tick()` drops those commands, so the continued run differs from the uninterrupted one. This matters only if a caller can save between the two calls. Not traced. | Either visit `m_pending` (through the command codec) or document and assert that `saveWorld` is called only with an empty queue. |

**Not audited (budget).** These were not traced: the `m_logisticsDirty` equivalence (a loaded world starts dirty;
this holds only if a pass without an assignment really changes no state and no state change skips the flag);
`Terrain::visit` validation of deposits, overlays and locks; `innSlotsHold` and `eatTaskHolds` (whether
`InnEater::ware` and `EatTask::slot` are range-checked); citizen hunger and thought fields in `Unit::visit`; and
whether a delivery's ware matches what its target accepts.

## Continuation

**Checked, no defect.** `m_pending` (point 2): `src/game` has no save or autosave (no `saveWorld` caller outside the
scenario code and tests); `ScenarioRun::advance` pairs `issueDueOrders` with `tick()` (`src/game/src/scenario.cpp:1094-1098`),
so the queue is empty wherever the harness saves (`tests/game/scenario_support.hpp:78-86`), and `firstDueOrder`
(`scenario.cpp:1082-1088`) re-issues the orders of the loaded tick exactly once. Row 5 stays a latent risk: the UI
enqueues straight into the World (`src/game/src/game_input.cpp`), and a frame without a tick (pause, short frame)
leaves commands pending, so a future save or autosave must drain or save them. Terrain bytes (point 3): kinds,
overlays, locks, bases, mine sites and deposits are range-checked (`src/sim/src/terrain.cpp:111-120`), footprint locks
are cross-checked by `housesMatchTerrain` (`world.cpp:173-188`); one gap, row 7. Inns (point 4): `eatTaskHolds`
(`inn.cpp:315-349`) checks the inn type, `slot < eaterSlots` (at most `kMaxInnEaterSlots`, the array size, by
`src/data/src/house_types.cpp:354-355`), `mealsEaten`, `mealStart <= tick` and the eater's ware among the inn's inputs,
an unknown phase fails, and `innSlotsHold` (`inn.cpp:351-367`) checks every held seat back. Citizen fields (point 5):
`thought <= Wood`, `conditionPhase < decayPeriod`, `deliveryHold` range and task, and `foodRequested` (through
`foodDemandsHold`) are checked; `condition` is not, but every use is a comparison or a meal add guarded by
`innServesBelow` (`inn.cpp:138-147`), so an odd value only gives a unit that dies at once or never hungers, no UB.
Delivery wares (point 6): a house input or site target requires the ware in an input slot (`world.cpp:520-528`), a
store and a market take any ware (a market puts a non-trade piece in Out, `deliver.cpp:339-346`); one gap, row 8.

| # | Severity | Where | Field | What goes wrong | Fix |
|---|---|---|---|---|---|
| 6 | major, determinism after load | `src/sim/include/kr/sim/world.hpp:1326`, `world.cpp:2510-2520`, `logistics.cpp:95`, `inn.cpp:203-211` | `m_logisticsDirty` | Every tick ends with the flag false (`world.cpp:2183-2186`), but a loaded World starts with it true, so the first loaded tick always runs the pass. The pass is not a no-op: it calls `sendToEat` for every free serf, which gives a hungry idle serf an EatTask and ends its 60-tick stay. Uninterrupted, a serf whose condition drops below `hungryBelow` mid-stay (`starve`, `unit_walk.cpp:392-394`, sets no flag) waits for the stay's end (`updateEat`, `inn.cpp:53-55`) or the next dirty pass. Scenario: an idle serf with a stocked inn in reach turns hungry at tick T and nothing else changes; save at T and load: the loaded run sends it at T+1, the original up to 60 ticks later, and the hashes diverge. The same case breaks the no-op premise of the every-tick check (`tests/sim/delivery_test.cpp:327`). | Visit `m_logisticsDirty` in `World::visitFields` so a load restores it; and set the flag in `starve` when a free carrier's condition drops below `hungryBelow` (or move the eat dispatch out of the pass) so dirty-only and every-tick runs agree. |
| 7 | minor, missing validation | `world.cpp:181-188`, `plan.cpp:141-146` | `RoadWork`, `FieldWork` tile locks | Only one direction is checked: a FieldWork task's tile holds its lock. A RoadWork or FieldWork lock that no task names loads, and nothing clears it. Corrupt saves only; whether placement then refuses the tile for good was not traced. | In `plansMatchWorld`, require every RoadWork/FieldWork lock to be named by exactly one FieldWork-phase task with `step < fieldWorkSteps(kind)` and matching `fieldWorkLock(kind)`. |
| 8 | minor, missing validation | `world.cpp:489-528`, `world.cpp:137-138` | `Delivery::ware` to a barracks, barracks `stock` | A delivery of a non-arms ware to a barracks loads, and so does non-arms stock in a barracks (only `accepts != None` is checked). On arrival the piece enters stock (`deliver.cpp:345-346`), the barracks offers it and logistics carries it to a store: a state no play reaches, no crash. | In `deliveriesMatchHouses`, set `valid = false` when the target `isBarracks` and `!isArmsWare(m_wares, delivery.ware)`; in `housesMatchTerrain`, require zero non-arms stock in a barracks. |
