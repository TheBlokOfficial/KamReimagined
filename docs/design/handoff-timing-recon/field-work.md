# Field-work timing audit (A): worker trips, Remake vs ours

Pinned to `main` 892746e. Read-only audit, nothing run; every tick below is derived from code reading. Remake = r16397
behaviour (ref copy `c24539f`; `KM_UnitTaskMining.pas` = TM, `KM_UnitActionStay.pas` = ST, `KM_UnitActionGoInOut.pas` =
GIO, `KM_Units.pas` = U, `KM_UnitWorkplan.pas` = WP). Ours: `src/sim/src/house_work.cpp` = HW, `unit_walk.cpp` = UW,
`world.cpp` = W, `snapshot.cpp` = S. No changelog entry after r16397 touches this task (per
`docs/research/kam-remake/economy-delivery-task.md:3`, not rechecked).

## Remake tick model (Internal)

A task phase runs in the same tick as the end of the action before it (`U:2652-2678`). `Stay(N)` lasts max(N,1)
executions and its task phase runs on the last one (`ST:97-122`). `SetAction(.., aStep)` writes `AnimStep` at creation
(`U:1840`), so a still frame shows from the phase's own tick. Notation: tick of phase p = `Tp`; a phase that sets
`Stay(n)` runs its successor at `Tp + max(n,1)`.

## Verified: walk-out half and effect match (Observable)

| Event | Remake | Ours | Match |
|---|---|---|---|
| Arrival A: Check, Pause, work start | phase 2 at A, 3 at A+1, 4 at A+2 (`TM:268-298`) | ToSpot at A, Check A+1, Pause A+2 (HW:693-735) | yes |
| Work loop length | `WorkCyc * max(frames,1)` executions, anim frame 0 at creation (`TM:296`) | `workCycle*frames` ticks, `animStep=0` (HW:733) | yes |
| Wait before effect W to E | chop `Stay(10)` still frame 5 set at W (`TM:301`); others `Stay(0)` frame 0 (`TM:303`): E = W+10 / W+1 | `beforeEffect` 10 (chop) else default 1, `max(.,1)`, still frame 5 chop / 0 else at W (HW:736-742, `work_plans.json:44`, `work_plans.hpp:81`) | yes |
| Effect E (stubble, tree to stump, stone lowers, sapling, sow) | phase 6 (`TM:305-330`) | `BeforeEffect` calls `fieldEffect` (HW:743-747) | yes |
| Stand after effect, then walk back starts T7 | `Stay(AfterWorkDelay)` still frame; T7 = E + max(delay,1): chop 20, others 1 (`TM:329`) | `AfterEffect` `ticksLeft = max(afterWorkDelay,1)` (HW:746); walk set in that tick (HW:761-767) | yes |
| Ware in hands | `ActionWalkFrom` chosen at T7 by `fDistantResAcquired` set at E (`TM:240-243, 333`); visible from T7 | `lostCycle` set at E; snapshot shows `walkBack` when step >= Return and `carryingProduct()` (S:52-56, `unit.hpp:513`): same tick T7 | yes |
| Lost cycle / sow hands | `ActionWalkTo` on loss (`TM:243`) | `walkBackEmpty` defaults to `walkOut` (`work_plans.cpp:250`) | yes |

So for chop, corn cut and stone: stubble / stump / lowered stone at E, ware in hands at E + max(afterWorkDelay,1)
(chop E+20, corn E+1, stone E+1), no stand ticks in between that differ. Corn: stubble and booty both visible after
tick E+1's snapshot in both games. Plant and sow have no carried ware (walk back empty-handed in both).

## Mismatch 1: product enters house output 1 tick later than Remake (Observable, house panel / trunk count)

Applies to woodcutter chop, farmer corn cut (no `houseSteps`, `work_plans.json:44,51`). Quarry see mismatch 2.

| Tick | Remake | Ours |
|---|---|---|
| Walk to door ends, entry step starts (B) | phase 8 `GoIn` created at B; first execute B+1 (`TM:336`) | `enterHouse` in `Return` at B (HW:753-758) |
| Unit hidden / `insideHouse` true | B+N, N = door step ticks (~10); hide and `arActDone` in the same tick (GIO:444-448) | B+N-1: `startStep` in `updateWork` at B, then the same tick's `++step` (UW:341-342; W:1133, 1141-1156) |
| House `Work` state set | C = B+N, phase 9 (`TM:342`) | B+N: `Enter` runs the tick after `finishEntry` (UW:332 before 350; HW:769-777) |
| Ware added to output, house Idle | C+1: phase 9 `Stay(0)` then phase 35 (`TM:359-366, 413-423`) | B+N+2: `Store` `ticksLeft = 2` (HW:776, 778-798) |

Net: from the tick the unit vanishes, Remake gives +1 to the ware in the house, ours +3. Absolute: ware 1 tick later
(B+N+2 vs B+N+1), house Work state same tick, unit gone 1 tick earlier. Cause: HW:776 `task.ticksLeft = 2`
(the comment "2 ticks before the trunk goes out", citing `economy-work-task.md:48` "2 ticki po wejściu", reads phase 9
and 35 as two ticks, but phase 9 shares the tick of the hide) plus the entry step advancing in its start tick (UW:341
after `updateWork` at UW:332). The two ticks partly cancel in absolute terms, so the absolute error is 1 tick.
Uncertain: the exact value of N for our door step vs Remake's `Single` accumulation (`economy-house-go-in-out.md:78`
notes a possible 1-tick drift in Remake); the +1 / +3 offsets relative to the hide tick do not depend on it.

## Mismatch 2: quarry in-house animation and stone output start 2 ticks late (Observable)

Quarry (`houseSteps` work1, work2 x9, work5; `work_plans.json:47-49`; Remake `WP:505-509`). Remake starts the
house act in phase 9 at C with `Stay(T0-1)` (`TM:355-359`); ours reaches the same step machine only at `Store`
(HW:781-785), `Enter` tick + 2, with `workAnimStart = m_tick - 1` and `stepWait(0)`. Visible: the house is in
`Work` state from `Enter` (HW:774) but `houseAnimation().work` is empty until the `Store` tick (HW:812-814), so
the quarry shows state Work with no work animation for 2 ticks, and the whole house cycle (stone output, Idle)
ends 2 ticks later than Remake relative to C (3 relative to the hide tick). Cause: HW:775-777 and HW:781-785, same
`ticksLeft = 2`. Not touched: the in-house steps themselves (stepWait cuts, HW:123-127) equal Remake's
`T-1 / T-2` (`TM:359, 377-379`).

## Not mismatches (checked, do not chase)

- Sow and plant: no output step; ours `Store` still burns 2 ticks before Idle (HW:795), Remake Idle at C+1;
  Observable only through house `Work` to `Idle` timing (1 tick).
- `std::max(.., 1)` floors (HW:733, 741, 746): equal Remake's `Stay(0)` = 1 execution; no gap.
- Hand layer switch to `walkBack` at Return (S:52-56) coincides with T7: no 1-tick lag.
- Check and Pause stand in walk frame 0, tool in hand (HW:710-714): matches `TM:273, 281` (`SetActionLockedStay(0,
  ActionWalkTo)`, `aStayStill` frame set by `UNIT_STILL_FRAMES`, `U:1835-1840`).

## Open / unverified

- Whether the first-entry and entry doorway ticks are pinned by a measured scenario: `tests/data/scenarios/
  woodcutter_chop.json` pins only `inside by 25` and `trunk by 480` (deadlines), not the Store tick.
- Winemaker-style `Stay(T-2)` last-act rule not relevant to these three workers; not checked.
- Fixes not proposed (out of brief).
