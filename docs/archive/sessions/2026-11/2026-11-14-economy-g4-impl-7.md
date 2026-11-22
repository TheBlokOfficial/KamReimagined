# 2026-11-14: session 98, economy G4 implementation 7

## Scope

The school progress bar that started about one second late, and G4 slice 20 (inn, citizens and recruits eat) of the
roadmap queue ([ADR-0020](../../../decisions/0020-economy-g4.md)). The session ended early on budget; slice 20 is half done.

## Done

- **School bar** (`467aa7f`, `01baba4`): the delay was our own design, not a bug. The 10-tick idle start
  (`trainPhases[0]` in `houses.json`) read as 0, copied from Remake's `GetTrainingProgress`, which by its code also
  holds 0 for those ticks (the new unit's `SetActionStay(10)` before the school enters work). The owner sees the bar
  move at once in r16397, which the code does not explain, so the panel now shows elapsed ticks over the whole
  training, enqueue tick counted as the first ([deviation #40](../../../design/deviations.md)). Sim and training time are
  unchanged. Side finding: Remake samples the house page on a 100 ms wall-clock timer (`KM_Main.pas:573`), so its bar
  jumps at high game speed while ours grows smoothly; not changed.

## Slice 20 state

Branch `feat/sim-inn-eat`, commit `d281c02` (worktree `.claude/worktrees/agent-ae7ee0371e8ddce2f`), not built.
Written: `kMaxInnEaterSlots = 6` with a loader check, `InnEater{unit, mealStart, ware}` and `House::eaters` visited
after `rallyPoint`, `EatPhase{Walk, Enter, Eat, Leave}` and `EatTask` appended to `UnitTask`, `RngDomain::InnSlot = 11`,
`World::updateEat`, `startEat`, `releaseInnSlot`, `eatTaskHolds`, `innSlotsHold`, `serveEater` in `src/sim/src/inn.cpp`.
The second implementer may also have touched `src/sim/CMakeLists.txt` and `world_save.hpp` (both in the commit);
check the diff before continuing.

Remaining: `updateEat` before both `updateGoHome` calls in `unit_walk.cpp` (main update and the `finishEntry` block);
`startEat` at the top of the worker Rest branch in `house_work.cpp` (~782); `releaseInnSlot` in `kill`
(`unit_death.cpp`); `destroyHouse` ends visits to the destroyed inn; load checks (`eatTaskHolds`, `innSlotsHold`, relax
`world.cpp:1961` for `EatTask`); save version 55 and its fingerprint in `world_save_test.cpp`; review `inn.cpp`
against rows I1–I11 once; format and build; a save/load test of a unit mid-meal and, if the vocabulary suffices,
scenario `inn_eat.json`. Known: with `mealsPerVisit` as a cap on every food the result equals the I5 rule; a full
inn leaves through the Leave phase (visible on the next tick); a hungry unit with no inn re-searches every tick until
slice 29.

## Next steps

1. Finish slice 20 from the list above in one implementer slice (opus), then merge.
2. Owner's in-game check: the school bar, plus the open checks in the roadmap.

## State

- Branch `main` at `01baba4`, pushed; build without warnings, quick suite 1035/1035.
- Not reviewed: `c45fb84..main`, about 23k added lines in `src`.
