# Builder hit ticks (S13 / G2-14c)

Reference: KaM Remake r16397, copy `D:\Projekty\kam_remake_ref`. Paths below are relative to `src/units/`.

## Changelog check
Observable. The only entries above r16397 (`Changelog.txt:17-21`) are terrain connectivity, replay without AI, animals blocking diagonal walks. Nothing touches builders, stay actions or the unit update order, so the trace below is r16397.

## Mechanics read
- Internal. `TKMUnit.UpdateState` (`KM_Units.pas:2652-2678`): per tick `fAction.Execute`; on `arActDone` the action is freed and `fTask.Execute` runs in the **same tick**. An action set by the task is first executed on the **next** tick.
- Internal. `TKMUnitActionStay.Execute` (`actions/KM_UnitActionStay.pas:97-122`): every call does `Dec(fTimeToStay)` and returns done when it is <= 0. `SetActionStay(N)` therefore lasts exactly N ticks (N=5: Executes 1..5, done on the 5th); N=0 also lasts **1 tick** (counter goes to -1, done on the first Execute).
- Internal. Build task phases (`tasks/KM_UnitTaskBuild.pas:857-900`): 0 pick spot + walk, 1 face + `LockedStay(0)`, 2 `LockedStay(5)` wind-up, 3 `IncBuildingProgress` + `LockedStay(6)` swing, 4 `SetActionStay(1)`. After the `case`, `Inc(fPhase)`, then `if fPhase = 4 and not IsComplete` resets to 2 (or 0 when `fPhase2 mod 5 = 0`) (`:892-900`). So phase 4 (the 1-tick stay) is **never run** while the house is unfinished: phase 3 increments to 4 and is reset at once. The nominal "+1 stay" of earlier research does not exist.
- Internal. `PickRandomSpot` (`KM_Units.pas:997-1017`) excludes the worker's own tile, so a spot change always walks at least one tile; never "already on spot".
- Internal. `TKMUnitActionWalkTo.Execute` returns done on the tick the unit stands on the last node (`KM_UnitActionWalkTo.pas:1221-1227`); the task's phase 1 runs on that same tick.

## Trace of one 5-hit cycle (single-spot hit gap and spot change)
Let walk length L = number of Execute calls of the walk action including the one returning done (L >= 1, per-tile ticks not read). Tick T = task runs phase 2 (wind-up set).

| tick | event | progress |
|---|---|---|
| T | task phase 2: LockedStay(5) set, Direction set | - |
| T+1..T+4 | stay executes, counter 4..1 | - |
| T+5 | stay done, task phase 3 same tick: IncBuildingProgress, LockedStay(6) set | **+1 hit** |
| T+6..T+10 | swing executes | - |
| T+11 | stay done, task phase 2 again (hits 1-4 of the spot): LockedStay(5) set | - |

Next hit at T+16: **11 ticks per hit** (5 wind-up + 6 swing). Progress increments on the 5th tick after the wind-up begins (tick T+5), at the instant the wind-up ends.

Spot change after the 5th hit (hit tick H, `fPhase2 mod 5 = 0` so phase 0):
- H: phase 3 runs, LockedStay(6) set, phase reset to 0.
- H+6: swing done, phase 0 runs: PickRandomSpot, walk set (KaMRandom call here).
- H+7..H+6+L: walk executes; at H+6+L it returns done and phase 1 runs same tick: Direction = spot dir, LockedStay(0).
- H+7+L: the 0-stay executes once, done, phase 2 runs: LockedStay(5).
- H+8+L..H+12+L: wind-up; at H+12+L phase 3: next hit.

Gap between hit 5 and hit 6 = **12 + L** ticks, i.e. L + 1 more than the normal 11 (L walk ticks + 1 turn/face tick; no other idle tick).

## 70-hit house, first hit to last hit
- One worker, one spot (hypothetical, spot never changes): 69 gaps x 11 = **759 ticks**.
- One worker, spot change every 5 hits: 69 gaps, 13 of them (after hits 5, 10, ..., 65) carry the change: 759 + 13 x (L+1) = **772 + 13 L ticks** (L=2: 798; L=4: 824).
- Time from task start to the first hit: initial walk L0 + 1 (face) + 5 (wind-up) ticks after the phase-0 tick, plus the phase 0 tick itself.
- Completion: when the last hit makes the house complete, phase 4 is entered; the task ends at the next task run, 6 ticks later (`WalkShouldAbandon`, `:831-834, 849-854`).

## Repair
Observable. Repair matches the build cycle exactly (`tasks/KM_UnitTaskBuild.pas:991-1017`): same phases, wind-up 5, swing 6, `AddRepair` on the swing's first tick (T+5), 11 ticks per hit, spot change after every 5 hits with the same L+1 extra, phase 4 equally unreachable. Differences: no `IsComplete` condition in the reset, and the task ends via `WalkShouldAbandon` (`:957-962`: house destroyed, not damaged, or repair flag off) checked on every task run, so it stops at the next phase boundary (up to 5 ticks into a wind-up, or at the end of a swing).

## Current sim comparison
Internal. `src/sim/src/build_hit.cpp:21` uses stages {5, 6, 1} with the hit at the start of stage 1 (`:153-168`), i.e. 12 ticks per hit and the hit 5 ticks after wind-up starts (matches Remake's T+5), but the extra 1-tick stage 2 does not exist in Remake: our cycle is 12, Remake's is 11 (the "nominal 5+6+1" came from reading dead phase 4). The spot change also differs: on arrival ours enters `Hit` stage 0 directly (`:144-147`) with no 1-tick turn stay, whereas Remake adds one tick (phase 1 stay(0)); ours instead spends the 1-tick stage 2 on every hit, including the 5th, before the Approach phase. Fix would be kHitStageTicks = {5, 6} (no third stage, spot change decision at swing end) plus a 1-tick turn stay after arrival. Not verified how our walk counts L against Remake's (not read deeply).
