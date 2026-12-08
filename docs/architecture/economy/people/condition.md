# Condition and starvation

Part of the [economy architecture](../README.md). Code: `starve` in `unit_walk.cpp` (first step of
`updateUnit`), `school.cpp` (`startCondition`), `unit.hpp` (`shownThought`). Rules (decay period, thresholds,
start fraction) come from `units.json` ([data-files.md](../data-files.md)). Spec:
[economy-g4-people.md](../../../design/economy-g4-people.md).

## State

`Unit::condition`, `Unit::conditionPhase` (below the decay period), `Unit::thought`. A house's inn seat held by a unit
suspends decay ([inn.md](inn.md)).

## Mechanisms

- **Decay.** `starve`, first in `updateUnit` for every living non-animal unit, takes one point on ticks where
  `tick % decayPeriod == Unit::conditionPhase`, never below 0 and not while the unit holds an inn slot. The phase is the
  creation tick modulo the period (`createUnit`; graduates get the school's, [school.md](school.md)).
- **Death.** A unit at 0 inside a house walks out, releases its inn slot and dies in the first update that finds it
  outside (`kill(id, kNoHand)`, which also drops its delivery, builder link, food demand and inn slot). A unit placed
  at 0 dies at once.
- **Start condition.** `startCondition(seed, subject, nonce, rules)` draws from `RngDomain::StartCondition` around a data
  fraction of the maximum. School, `placeRecruit` and the mission importer call it; barracks warriors take the fixed
  trained value ([barracks.md](barracks.md)).
- **Thoughts.** `shownThought(unit, rules)` is a pure read: none for animals and the dying; Death at or below the death
  threshold; Eat below the hungry threshold when the task thought is none or Quest; else the stored `Unit::thought`. Eat
  and Death are never stored, so nothing leaves them stale.

## Inputs and outputs

In: tick, unit creation, meals ([inn.md](inn.md)), food hand-over ([warrior-feeding.md](warrior-feeding.md)). Out: unit
death (`kill`), the shown thought for the UI, `killed`-style counters in [statistics.md](../statistics.md).

## Invariants

`conditionPhase` is below the decay period on load. Decay is deterministic: phase and tick only, no RNG. `shownThought`
writes nothing.

## Deviations from Remake

None numbered.

## Gaps

None found beyond the hungry-stay constants listed in [inn.md](inn.md).

## Tests

Scenarios `starvation_serf_dies`, `starvation_dies_outside`, `starvation_diagonal_exit`, `starvation_group_decays`,
`condition_count_vocabulary`, `stats_unit_starves`; `tests/support/unit_condition.hpp` is the test helper.
