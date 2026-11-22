# Fisherman trip: in-house steps, failed catch, catch tick sequence (G3 #11)

Remake r16397 behaviour (ref copy `c24539f`). No Changelog entry after r16397 (`Changelog.txt:17-22`) touches fish or
mining; the fisher work-plan change at `Changelog.txt:417` is older than r16397. Files: `TM` =
`src/units/tasks/KM_UnitTaskMining.pas`, `WP` = `src/units/KM_UnitWorkPlan.pas`, `TE` = `src/terrain/KM_Terrain.pas`,
`U` = `src/units/KM_Units.pas`, `ST` = `src/units/actions/KM_UnitActionStay.pas`, `RH` = `src/res/KM_ResHouses.pas`.
Tick model as in `docs/archive/recon/handoff-timing-recon/field-work.md`: a phase runs in the tick the previous action ends,
`Stay(N)` lasts max(N,1) executions (`ST:117-121`), a still frame shows from the phase's own tick (`U:1840`).
All fisher data is plain `TaskMining` (shared phases); there is no fisher-specific class.

## Plan data (Observable)

`WP:491-495`: plan found when a fish water spot exists. `ResourcePlan(..., wtFish)`, `Product1 = wtFish`, count =
`ResProductionX` = 1 (`RH:801`). `WalkStyle(spot, Walk, Work2, cycles 10, afterWorkDelay 0, WalkTool, gsFisherCatch)`.
No `SubActAdd` call, so `ActCount = 0`: **no in-house animation steps**. `AfterWorkIdle = WorkerRest*10`
(`WP:250`), fisher `WorkerRest = 5` set in code (`RH:802`) = **50 ticks** rest. Out walk Walk (empty hands), back walk
WalkTool when a fish was caught, Walk when not (`TM:240-243`).

## Q3. Tick sequence of a successful catch (Observable; A = arrival tick at the spot, n = Work2 frame count in facing dir)

| Tick | Phase | Event |
|---|---|---|
| A | 2 | check: position = spot, `ResourceExists` (a fish group with count > 0 in the catch tile's water body), `CanWorkAt` (`TM:268-273`, `TE:3129-3139` test mode); else retarget (Q2). `Stay(0)` Walk |
| A+1 | 3 | face `WorkDir`, `Stay(13)` Work1 animated (throw the line, `TM:276-279`) |
| A+14 | 4 | `Stay(10*max(n,1))` Work2 animated (`TM:296-297`) |
| A+14+10n | 5 | `Stay(15)` Work animated (pull the line in, `TM:302`); this is the last work animation |
| E = A+29+10n | 6 | **catch**: `CatchFish` takes the group with the highest count in the water body, `ReduceFish` count-1, at 0 the fish unit is killed (`TM:313`, `TE:3129-3139`, `KM_Units.pas:1204-1219`); `ActionWorkType := WalkTool` (`TM:314-315`); `Stay(afterWorkDelay 0 = 1)` WalkTool still frame 0, facing `WorkDir` (`TM:329`) |
| E+1 | 7 | walk back starts with WalkTool (`TM:333`) |

So: last pull frame at E-1; shoal count drops at E; fish in hands (WalkTool still frame) from E, same tick as the
count drop; walk back starts E+1; no extra stand tick beyond the 1-tick still frame. The fish is not in the house yet.
Water body = `WalkConnect[wcFish]` of the tile one step in `WorkDir` (`TE:3134-3135`).

## Q1. In-house steps after the trip (Observable)

| Tick | Phase | Event |
|---|---|---|
| B | 8 | walk to the tile below the entrance ends; `GoIn` with WalkTool (`TM:336`) |
| C = B+N | 9 | unit hidden, house `Work` state, smoke subaction added, no wares consumed (`Resource1 = none`), `ActCount = 0` so skip, `Stay(0)` (`TM:339-366`) |
| C+1 | 11+MAX | **fish added to output** (`WareAddToOut(wtFish, 1)`), stats, house `Idle`; `Stay(AfterWorkIdle-1 = 49)` (`TM:388-425`) |
| C+50 | end | task done, the unit then picks the next task (`U:664`) |

The fish enters the output 1 tick after the hide tick (C = the tick of the hide, per `field-work.md` Mismatch 1),
house `Work` for exactly one tick, no `houseSteps` and no walk-in-house animation. Same sequence as the woodcutter chop
and farmer corn cut (`field-work.md` table, no `houseSteps`). Difference: the 50-tick rest after the ware is
`WorkerRest*10` from house data; the fisher's value is set in code (`RH:802`); the other houses' values come from the
house data file and were not read here (unverified). A new search starts only after the rest; the output gate
(`>= MAX_WARES_IN_HOUSE` skips the task, `U:726-728`) is evaluated then.

## Q2. Failed catch (Observable unless marked)

Two failure moments exist.

**A. At the effect (phase 6), after the full swing.** The only thing known at phase 6 is `CatchFish` returning false:
no live fish group in the body (another fisher took the last fish after our phase-2 check, or the group was removed).
There is no re-check or retarget between phase 2 and 6 (`TM:240-329`). The fisher plays the full throw, the Work2
loop and the 15-tick pull as for a catch; the difference is only at E:

| Tick | Event |
|---|---|
| E | `fDistantResAcquired = false`, `ActionWorkType` stays Work2: `Stay(1)` Work2 still frame 0 (not WalkTool, no fish in hands). Nothing else changes |
| E+1 | walk back with `ActionWalkTo` = Walk (`TM:240-243`), empty hands |
| B, C | GoIn Walk; at C house `Work`, no step; C+1 no `WareAddToOut` (`ResAcquired = false`, `TM:404`, `413`), house `Idle` |
| C+50 | same 50-tick rest `AfterWorkIdle` as after a success |

The unit does enter the house, runs no house step, gets no ware, rests the full 50 ticks (the cycle counts as spent,
the next search only after the rest). No retarget at E, and no "depleted" message from this path (the depleted flag is
set only from the plan search, `U:733-741`, `WP:498`).

**B. On arrival (phase 2), before any work** (a fish gone, tile locked or other unit on the spot, or the unit is not on
the spot after an abandoned walk): `FindAnotherWorkPlan` (`TM:141-159`) searches from the tile below the entrance
with the old spot as the avoided one (`WP:134-182`, fish `WP:169`, `FindFishWater(..., aAvoidLoc, False)`). A new
spot (or same spot with a new direction, asserted) sets phase back to 0 and `Stay(0)`: the next tick runs phase 1
(`SetActionWalkToSpot` new spot), 1 tick stood at the old spot, the unit does not return to the house and does not
repeat GoOut (`TM:152-153`). None found: phase 99, `Stay(0)`, task ends the next update with the unit outside and
empty-handed; it then walks home (`U:654-657`). No house step and no ware; the rest in the house follows only after the
walk home when a new task is created. While walking out, `WalkShouldAbandon` (phase 2 walk, `TM:77-85`) cancels the
walk when the tile gets locked, no fish remains in the body or `CanWorkAt` fails; arrival then goes to this branch.

## Contradictions and gaps against `economy-g3-production.md`

- Open 4 (`:206`) answers: in-house steps none, after-work delay 0, rest 50 ticks (above). The table row at `:106`
  ("TODO") can take: Work1 13 ticks, Work2 10 cycles, Work 15 ticks, in-house steps none.
- W6 says "the trip still completes" for a failed effect: true, with the full 50-tick rest, return walk Walk (not
  WalkTool) and a Work2 still frame at E; the design row should say the failed back walk is `Walk`.
- W5 says on failure a new search runs "from the house with the old target excluded and the worker walks straight on":
  holds at the arrival check only (A), not after the swing (A. above): a failed catch at E walks home.
- S2: Remake takes the highest count only when it acts (E); the phase-2 check and the walk abandon use any group with
  count > 0 in the body (`TE:3125`, `GetFishInWaterBody(..., False)` returns the first one found).
- Not read: the Work/Work1/Work2 frame counts per direction (unit data) and the house's `WorkerRest` for other houses.
