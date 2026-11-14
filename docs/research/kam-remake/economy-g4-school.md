# G4 research: school (Remake r16397 behaviour)

Paths relative to `D:\Projekty\kam_remake_ref`. Changelog top section (`Changelog.txt:1-23`, after r16397 at line 24) has no school entry, so nothing below is touched by later changes. Tags: **O** = Observable, **I** = Internal.

## 1. Queue

| Rule | Value | Tag | Source |
|---|---|---|---|
| Slots | 6 = slot 0 (in training) + slots 1..5 (waiting) | O | `src/houses/KM_HouseSchool.pas:11,17` |
| Trainable types | 14: serf, builder, stonemason, woodcutter, carpenter, fisher, farmer, baker, animal breeder, butcher, miner, metallurgist, smith, recruit (UI order) | O | `src/gui/KM_InterfaceGame.pas:132-135` |
| Add | first free slot in 1..5; none free: ignored. Command carries a count (UI: 1 on click, 10 on RMB = fill queue); returns number added | O | `KM_HouseSchool.pas:116-133`; `src/gui/pages_game/KM_GUIGameHouse.pas:1391-1397` |
| Add into empty queue | slot 1 filled, then training attempted at once (needs gold, see 2) | I | `KM_HouseSchool.pas:129-130,249-262` |
| Remove waiting slot (1..5) | slots above shift down; nothing refunded (nothing was paid) | O | `KM_HouseSchool.pas:224-229` |
| Remove slot 0 (in training) | allowed at any time: trainee deleted, training state cleared, next queued unit starts immediately (if gold is in stock) | O | `KM_HouseSchool.pas:136-149,219-223` |
| Gold on cancel | not returned as such: gold was never consumed, it only was hidden; unhidden, available again (see 2) | O | `KM_HouseSchool.pas:136-149` |
| Reorder | move a slot to a lower index; moving to slot 0 cancels the current training and starts the moved unit (unless same type, or slot 0 empty: then goes to 1) | O (Remake feature) | `KM_HouseSchool.pas:180-209` |
| Lock/availability | per-player blocked flag per unit type, set only by mission script; affects only the train button (disabled + hint). `AddUnitToQueue` itself does not check it (UI gate only) | O / I | `src/hands/KM_HandLocks.pas:17,138-147`; `KM_GUIGameHouse.pas:908-911` |
| Queue type per slot | fixed type per slot, no duplicates rule: any mix allowed | O | `KM_HouseSchool.pas:116-133` |

## 2. Training

| Rule | Value | Tag | Source |
|---|---|---|---|
| Start condition | slot 0 empty AND slot 1 non-empty AND >= 1 gold in school stock (any gold delivery re-triggers the check) | O | `KM_HouseSchool.pas:104-110,249-262` |
| Start action | slots shift up, trainee unit is created at the entrance, invisible, flagged "not in house" yet; 1 gold becomes "hidden/locked" (cannot be taken out, not counted as free) | I | `KM_HouseSchool.pas:233-246,152-158` |
| Gold taken | at training END (graduate tick, see 3), not at start. So gold is physically in the building throughout training; a script that removed it meanwhile is tolerated (training still completes, no gold consumed twice) | O | `KM_HouseSchool.pas:266-279` |
| No gold | queue just waits, no training state; training starts when gold arrives | O | `KM_HouseSchool.pas:255` |
| Worker | none: school needs no worker inside; the trainee itself drives the school animation | O | `src/units/tasks/KM_UnitTaskSelfTrain.pas:80-105` |
| Duration | pre-start pause 10 ticks (new unit initial stay, `KM_Units.pas:1277`) + 5 x 29 + 9 + exit. Phase table below. Total from slot-0 start to the graduate tick about 10+145+9 = 164 ticks (+-1 depending on same-tick update order: unverified) | O | `KM_UnitTaskSelfTrain.pas:82-106`; `src/units/actions/KM_UnitActionStay.pas:97-120` |
| Progress (UI) | (30 x finished work stages haWork2..5 + WorkAnimStep) / 150; 0 when idle. UI only | I | `KM_HouseSchool.pas:293-305` |
| Closed for deliveries | no school-specific handling found in the school or its task; the generic delivery mode (closed / delivery / take-out) applies as for any house. Take-out mode: the hidden gold is removed from the offer while training and re-offered on cancel | I | `KM_HouseSchool.pas:144-145,237-238` |
| Hunger of trainee | trainee is a real unit: starting condition 0.6 +- 0.1 of 45 min, drops 1 per 10 ticks while waiting/training (hunger is a full-state unit update, not paused) | I | `KM_Units.pas:1263,2600-2604`; `src/common/KM_Defaults.pas:369-375` |

Task phases (executed on the tick the previous action ends):

| Phase | Action | School animation | Ticks |
|---|---|---|---|
| (initial) | stay | idle/state set to work at phase 0 | 10 |
| 0 | locked stay | work state, haWork1 | 29 |
| 1..4 | locked stay | haWork2, 3, 4, 5 | 29 each |
| 5 | locked stay | school idle | 9 |
| 6 | go-out action created (same tick as graduation) | | see 3 |
| 7 | task done | | |

## 3. Graduate

| Step | Tick (E = tick of phase 6) | Tag | Source |
|---|---|---|---|
| Phase 5 stay ends | E: same tick as task call; no extra stand tick (task runs in the same unit update right after the action finishes) | I | `KM_Units.pas:2652-2678` |
| At E | unit marked inside school; go-out action created; school clears slot 0, takes the 1 gold, `fHideOneGold` off, progress 0; next queued unit starts at once (E, if gold left); "unit trained" event fires: builder joins construction pool, serf joins delivery pool, stats counted, script event | O/I | `KM_UnitTaskSelfTrain.pas:107-114`; `KM_HouseSchool.pas:266-283`; `src/hands/KM_Hand.pas:553-565` |
| E+1 | go-out action first executes: picks street tile left/center/right of the door; if all blocked it waits invisible and retries each tick; if an idle unit is pushed it waits until the tile is free. Otherwise unit becomes visible (step > 0) and walks out | O | `src/units/actions/KM_UnitActionGoInOut.pas:350-400,444` |
| Out | when step reaches 1 the unit stands on the street tile below the door, no longer in house; task ends (phase 7) the following tick; unit then runs its normal idle logic (finds a home, see `economy-citizen-home.md`). Walk-out duration = 1 / walk speed (not read, see Open) | O | `KM_UnitActionGoInOut.pas:446-491`; `KM_UnitTaskSelfTrain.pas:115` |
| Position | at the school door, visible only once the out-walk starts | O | `KM_UnitActionGoInOut.pas:444` |
| School destroyed mid-training | all waiting slots cleared, slot 0 cancelled: trainee deleted silently, gold stays in the destroyed building (lost). Past phase 6 (already walking out) the school no longer knows the unit: it survives and walks out/is placed nearby | O | `KM_HouseSchool.pas:89-100,136-149`; `KM_UnitTaskSelfTrain.pas:74-78,108` |
| Task abandoned | school animation reset to idle if abandoned during phases <= 5 | I | `KM_UnitTaskSelfTrain.pas:56-67` |

## Dismiss, school side only (Remake-only; absent in KaM, added r5xxx-era per `Changelog.txt:8,1785`)

| Rule | Value | Tag | Source |
|---|---|---|---|
| Who | civil units only (not warriors); unit flag `Dismissable` | O | `src/units/tasks/KM_UnitTaskDismiss.pas:42`; `KM_Units.pas:1454` |
| School chosen | nearest own school (by `FindHouse` from unit position) that the unit can walk to; none: task cancels at once | O | `KM_UnitTaskDismiss.pas:100-110` |
| Sequence | walk to tile below entrance (phase 0), go inside (phase 1), then removed silently inside the school (phase 2); no gold refund, no queue effect, not counted as lost (own "retired" stat) | O | `KM_UnitTaskDismiss.pas:119-148` |
| Cancel | only while phase <= 1 (before entering) | O | `KM_UnitTaskDismiss.pas:76-79` |
| School destroyed | dismissal aborted, unit keeps living | O | `KM_UnitTaskDismiss.pas:123-127`; `KM_Units.pas:2591-2595` |

## Open

- Exact same-tick order between a new unit's creation and its first update (10-tick initial stay may be 9 or 10 ticks before phase 0).
- Walk-out duration: serf/citizen walk speed table (`GetEffectiveWalkSpeed`, `gRes.Units`) not read.
- Whether a closed-delivery school still receives gold from serfs: generic delivery code not read.
- Whether Remake's 164-tick training matches original KaM (code comment at `KM_HouseSchool.pas:16` says "Was it 150 steps in KaM?").
- Door-exit rule when the street is blocked is Remake's FindBestExit (not read in detail).
