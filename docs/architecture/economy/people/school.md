# School

Part of the [economy architecture](../README.md). Code: `school.cpp`, `house_work.cpp` (`trainingPhase`). Spec:
[economy-g4-people.md](../../../design/economy-g4-people.md), [ADR-0020](../../../decisions/0020-economy-g4.md); ids
(`S2`, `S4`, `S5`) in code comments. Training times, queue size and costs are data ([data-files.md](../data-files.md)).

## State

`House::schoolQueue` holds six slots of unit type (`kNoTrainee` is empty) and `trainingStart` the tick the current
training began. The trainee is not a unit: slot 0 is in training, slots 1..5 wait. Its gold stays in `wareIn[0]` until
graduation, so the panel and the scenario `inputMin/Max` see the physical stock. A school is any complete house whose
type has a non-empty `trains` (`World::schoolOf`).

## Mechanisms

- **Commands** (phase 11, through `schoolOf`: own hand, complete, type in `trains`, slot in range).
  - `SchoolEnqueue` fills the first free waiting slots and ignores the rest; `moveTo` only for a count of one and after
    the start check (S2).
  - `SchoolRemove` shifts waiting slots down (or empties the tail with `andFollowing`); slot 0 cancels the training and
    keeps the gold.
  - `SchoolMove` goes to a lower index only; to slot 0 it displaces the trainee back to slot 1 unless that unit has the
    same type or slot 0 is empty.
  - `SetUnitChoice` sets the type the school or barracks page shows (`UnitChooser`), checked against the type's list.
- **Start.** `startTraining` starts a unit when slot 0 is empty, slot 1 is filled and at least one gold is present. It
  runs after each queue change, on graduation, and in the tick a gold piece lands: the hand-over in `updateDeliver`
  (phase 7) calls it right after adding to the input slot, and `addInputWares` calls it for mission setup.
- **Graduation** (`updateSchools`, phase 9) when the sum of `trainPhases` has passed: creates the unit at the entrance
  (`spawnInHouse`; the house exit starts next tick), spends the gold, emits `UnitTrained`, starts the next unit in the
  same tick. A full unit pool keeps trainee and gold until a slot frees.
- **Graduate's condition**: `startCondition` minus the decay it would have suffered during training, with
  `conditionPhase` the start tick modulo the decay period ([condition.md](condition.md)).
- `trainingPhase` derives the house animation and the panel bar from `trainingStart`; both read it.
- A removal marks logistics dirty (a cancel in TakeOut offers the unlocked gold). A destroyed school drops its queue and
  training count (`countTraining`, [statistics.md](../statistics.md)).

## Inputs and outputs

In: gold from logistics, school commands. Out: a unit at the entrance, `UnitTrained`, `training` counters, logistics
dirty on removal.

## Invariants

`schoolMatchesType` (in `world_check.cpp`): waiting slots fill from slot 1, a slot-0 trainee holds a gold, an empty slot
0 has no start tick. Only a type with `trains` holds school state. `House::visit` bounds enums and counts.

## Deviations from Remake

#40: the progress bar counts the training from the enqueue (see Gaps).

## Gaps

- Deviation #40 reads "counts from the enqueue", while the code derives the bar from `trainingStart`, set when a training
  starts; not reconciled. Either the row or the code needs the owner's decision.
- The displaced-trainee corner of S5 is specified only as far as scenarios pin it.
- `schoolOf` tests the role by `trains`; role tests are ladders across files (ADR-0023 role structs are not built).

## Tests

`school_test`; scenarios `school_queue_vocabulary`, `school_queue_full`, `school_queue_gold_wait`, `school_cancel_slot0`,
`school_graduate`, `takeout_school_gold`, `stats_school_queue`.
