# Inn and eating

Part of the [economy architecture](../README.md). Code: `inn.cpp`. Rules (serve threshold, meals per visit, meal
length, food restore, seats) come from `houses.json`, `wares.json` and `units.json` ([data-files.md](../data-files.md)).
Spec: [economy-g4-people.md](../../../design/economy-g4-people.md); ids (`I5`) in code comments.

## State

`EatTask{inn, phase, slot, mealsEaten}` in the unit's task, phases Walk, Enter, Eat, Leave. The inn's eater slots
record the unit, `mealStart` and the ware. `HungryWalkTask` (Stay1, Out, Stand, In, Stay2) for a unit with no inn.

## Mechanisms

- **Who and when.** A citizen worker, barracks resident, serf or builder (`eatsAtInn`), never a warrior, animal or
  grouped unit, eats only between tasks. Hooks: `updateEat` (idle or resting at home), the free-serf pass in logistics,
  `deliver.cpp` after a delivery, the idle builder in `build_assign.cpp`; all through `sendToEat` and `startEat`.
- **Choice.** `startEat` scans houses by slot and takes the own inn with the smallest squared straight distance that
  `innSeats` (food in an input slot, a free eater slot) and is walk-connected to the door (`walkConnectAt`, no path
  search); ties to the lower slot.
- **Visit.** Inside, the unit takes a free slot scanning cyclically from a random start (`RngDomain::InnSlot`); none free
  sends it out without eating (#37). `serveEater` checks the foods in the inn's `inputs` order: eaten when the unit is
  below the serve threshold and the ware is in stock (bread and sausage once), at most `mealsPerVisit` meals. The ware
  leaves the inn, condition rises by `foodRestore` up to the maximum, and the slot records `mealStart` and the ware.
  A meal ends when `m_tick - mealStart` reaches `mealTicks`, derived from the slot so a load cannot disagree; the end and
  the next check share a tick. After the last check the slot is freed, `markLogisticsDirty` runs (a free seat may let a
  hungry serf go), and Leave steps out.
- **No inn.** A citizen or recruit inside its home runs `HungryWalkTask` (Stay1, Out, Stand, In, Stay2, a random extra
  from `RngDomain::HungryWalk`), rechecks the inns, repeating until fed or dead. A serf or builder shows the Eat thought
  and repeats the search between tasks.
- **Teardown.** `destroyHouse` clears the inn's seats; a death calls `releaseInnSlot`; a home destroyed during the
  walk-out ends the loop where the unit stands.

## Inputs and outputs

In: condition ([condition.md](condition.md)), food stock delivered by logistics. Out: condition raised, food removed from
the inn, logistics dirty on a freed seat.

## Invariants

`eatTaskHolds` and `innSlotsHold` (`world_check.cpp`): a seat names a living unit whose task names the inn. A unit with a
seat does not decay. Only an inn type holds inn state.

## Deviations from Remake

#37: a full inn sends a unit out without food (Remake eats a fish without a seat).

## Gaps

- `startEat` scans every house per idle hungry unit per tick; there is no inn index.
- `kHungryStayTicks`, `kHungryStayExtraTicks` and `kHungryStandTicks` are code constants (Remake behaviour numbers).
- `innSeats` tests the role by `type.inn`; role tests are ladders across files.

## Tests

`inn_test`, `hungry_idle_serf_save_test` and `hungry_walk_save_test` (content); scenarios `inn_serf_eats`, `inn_no_food`,
`inn_full_seventh_eater`, `inn_eating_holds_condition`, `inn_wine_fish_restore`, `inn_homeless_worker_eats`,
`hungry_walk_no_inn`, `idle_serf_turns_hungry`.
