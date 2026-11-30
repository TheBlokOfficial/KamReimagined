# Campaign house locks (TSK, TPR scripts)

Source: `D:\Gry\KaM Remake Beta r16397\Campaigns\<campaign>\<mission>\<mission>.script` (untrusted text, read only). Status: complete (Q2, Q3 answered below; `.dat` files are plain text, no decoding needed). Scope: 14 TSK + 8 TPR missions; all 22 scripts call `LockBuildings(0)` (grep, 22/22).

## 1. Rule sets per mission

**Common frame (Observable).** Every script that touches locks has the same skeleton, e.g. `TSK20.script:35-42,162-224`: `LockBuildings(0)` in `OnMissionStart` does `HouseAllow(0,i,false)` for ids 0-29 except 26, then Store (11) `true`/`HouseUnlock`. `TraditionalUnlock(0, house)` is called for every house hand 0 already owns at start (`TSK20.script:210-212`) and from `OnHouseBuilt` guarded by `if iOwner = 0` (`TSK20.script:218-224`). Only hand 0. No lock call in `OnTick`, goals, unit events or timers in any file (grep of all `HouseAllow|HouseUnlock` lines: only `LockBuildings`, `TraditionalUnlock` and TSK08 `OnMissionStart:178-181`). No count or location condition; the only condition is the house type (`case States.HouseType`). TSK03, TSK06 and other missions not listed have no such calls. Other campaigns (AED08, SUS*, TBK11, HFV*) also use these calls, not in scope.

**Mode (Observable).** `HouseAllow(false)` gives Blocked; `HouseAllow(true)` on Blocked gives Default (not Granted); `HouseUnlock` gives Granted (`docs/research/kam-remake/house-unlock.md:60-61`). So the 25 scripts using `HouseAllow(true)` only gate: Y opens when X completes AND its default parent (`houses.json releasedBy`) is built. They never open a type whose default parent is missing. Only TSK20 uses `HouseUnlock` (Granted).

**Common edges in all sets, mode Default** (script ids): Iron mine 4 to Iron smithy 1; Gold mine 5 to Metallurgist 15; Iron smithy 1 to Weapon smithy 2 and Armor smithy 10; Woodcutters 9 to Sawmill 0; Store 11 to School 13; School 13 to Inn 27; Swine farm 16 to Butcher 24 and Tannery 25; Mill 22 to Bakery 7; Tannery 25 to Armor workshop 20; Quarry 14 to Woodcutters 9. Store 11 is the only start-allowed type. Never allowed in TSK: Fisherman 6, Town hall 18, Siege workshop 23, Market 29, (Watch tower 17 in some).

**Varying edges** (Default unless noted):

| Set | Missions | Sawmill 0 gives | Farm 8 gives | Inn 27 gives | Quarry 14 gives | Extra |
|---|---|---|---|---|---|---|
| T-A | TSK01 (`:52-103`) | 28,8,19,21 | 22 | 9,14 | 9 | none |
| T-B | TSK02 (`:48-97`) | 28,8,19,21 | 16,22 | 14 | 9 | none |
| T-C | TSK04 (`:48-97`) | 5,3,28,8,19,21 | 16,22 | 14 | 9 | none |
| T-D | TSK05 (`:48-97`) | 4,5,3,28,8,19,21 | 16,22 | 14 | 9 | none |
| T-E | TSK07 (`:48-97`) | 4,5,3,28,8,19,21 | 12,16,22 | 14 | 9 | none |
| T-F | TSK09, 11, 12, 14, 15, 16, 18 (`:48-97`) | as T-E | 12,16,22 | 14 | 9,17 | none |
| T-G | TSK08 (`:51-100`, start `:178-181`) | as T-E | 12,16,22 | 14 | 9,17 | at start `HouseUnlock`+`HouseAllow(true)` for Watch tower 17 and Quarry 14 (Granted, no parent needed) |
| T-H | TSK20 (`:44-103,167,210-212`) | 17,4,5,3,28,8,19,21 (Granted) | 12,16,22 (Granted) | 9 (not 14) | 9 (Granted) | Granted mode throughout; Quarry 14, Fisherman, Market, Town hall, Siege workshop never opened; Iron smithy 1 also gives 2,10; Iron mine 4 gives 1, etc. all Granted |
| P-A | TPR03 (`:61-118`) | 28,8,19,21,6 | 16,22 | 9 | 9 | Inn gives Woodcutters (not Quarry) |
| P-B | TPR04 (`:48-97`) | 5,3,28,8,19,21,6 | 12,16,22 | 14 | 9 | none |
| P-C | TPR06, TPR07 (`:51-100`) | 4,5,3,28,8,19,21,6 | 12,16,22 | 14 | 9,17 | none |
| P-D | TPR09, 10, 12 (`TPR09:48-98`) | as P-C plus Town hall 18 | 12,16,22 | 14 | 9,17 | Town hall opened by Sawmill (but default parent is Metallurgist, so Default mode needs it built) |
| P-E | TPR14 (`:48-98`) | as P-D | 12,16,22 | 9 | 9,17 | Inn gives Woodcutters |

Inn column: T-A has both 9 and 14 (`TSK01.script:101-103`). TSK03 and TSK06 have no lock calls.

Per-set note: Set T-F equals T-E plus Quarry gives 17. The sets are 8 TSK (A-H) and 5 TPR (A-E): **13 distinct sets**, but on the effective-permission level the Default-mode sets differ from the default tree only by gating (a type stays Blocked until X is completed) and by never-allowed types.

## Not expressible by the planned model (Observable)

1. TSK20 needs Granted-mode rules (HouseUnlock), several parents for one child (Woodcutters from Quarry and Inn in T-H is actually Quarry only; T-A/T-H have two parents for 9 or 14 across Inn and Quarry): fine if rules are a list of (X, Y, mode) with several rules per Y.
2. Start application: rules must also fire for houses the mission places at start (`TSK20.script:210-212`), in the same tick order as `.dat` locks (script after `.dat`).
3. T-G start grant (`TSK08.script:178-181`): Granted for 17 and 14 at start; covered by start-of-mission lock settings.
4. Hand 0 only: model must be per hand (already planned).
5. Mission-count conditions: none found in TSK/TPR.

## 2. `.dat` BLOCK_HOUSE / RELEASE_HOUSE overrides

**Format (Observable for tooling).** The `.dat` files are readable text, one `!COMMAND args` per line; the lock commands are `!BLOCK_HOUSE <id>` and `!RELEASE_HOUSE <id>`, scoped by the last `!SET_CURR_PLAYER` (e.g. `TSK20.dat:5,62-68,105,190`). No `SET_HOUSE_ALLOWED` exists (`KM_MissionScript.pas:105-106`).

**Semantics (Internal, `KM_MissionScript_Standard.pas:581-591`).** `BLOCK_HOUSE` sets `hlBlocked`; `RELEASE_HOUSE` sets `hlGranted` (not Default); `RELEASE_ALL_HOUSES` (`:593-595`) sets all Granted. No `.dat` command sets Default.

**What each mission's `.dat` sets, hand 0** (ids; B = BLOCK, R = RELEASE):

| Missions | B | R |
|---|---|---|
| TSK01 (`:53-67`) | 10,20,24,3,6,5,4,1,29,15,12,16,25,17,2 | none |
| TSK02 (`:36-46`) | 10,3,6,5,4,1,29,15,12,17,2 | none |
| TSK04 (`:39-51`) | 10,6,4,1,29,23,12,18,17,2,9 | 27,14 |
| TSK05 (`:51-55`) | 6,29,12,17 | 21 |
| TSK07 (`:59-66`) | 6,27,29,23,18,17,9 | 14 |
| TSK08 (`:42-49`) | 6,27,29,23,18,9 | 14,17 |
| TSK09, 12, 14, 15 (`:43-50`) | 6,27,29,14,9 | none |
| TSK11 (`:46-47`) | 6,29 | none |
| TSK16 (`:44-46`) | 6,29,9 | none |
| TSK18 (`:37-41`) | 6,27,29,14,9 | none |
| TSK20 (`:62-68`) | 6,27,29,14 | 21,17,9 |
| TPR03 (`:41-54`) | 10,3,5,4,1,29,15,14,23,18,17,2 | 8,9 |
| TPR04 (`:52-59`) | 10,4,1,29,23,18,17,2 | none |
| TPR06, 07, 10 | 29 | none |
| TPR09 (`:45-50`) | 10,4,1,29,23,2 | none |
| TPR12 (`:45-46`) | 29 | 17 |
| TPR14 (`:48-51`) | 29,14 | 17,9 |

TSK20 `.dat:190` `BLOCK_HOUSE 27` belongs to hand 1 (`SET_CURR_PLAYER 1` at `:105`, next hand at `:202`); the human hand blocks 27 at `:64`. `docs/design/house-unlock.md:44-47` is right in effect, wrong in hand.

**Combination with scripts (Observable).** The `.dat` is fully overridden for hand 0 in all 22 missions. Order: mission loaded, then `ProcMissionStart` (`KM_Game.pas:797`). `LockBuildings(0)` calls `HouseAllow(false)` on ids 0-29 except 26 (unused) (`TSK20.script:35-42`); `HouseAllow(false)` turns Default and Granted into Blocked (`KM_ScriptingActions.pas:2548-2554`), so every `.dat` Release/Block on those ids is erased, then Store gets Granted (TSK20; other sets `HouseAllow(true)` = Default, verified in earlier section). The final state is a function of the script only. So `.dat` locks and script rules never conflict observably: the `.dat` part is dead data for hand 0 in these 22 missions; the design may ignore hand-0 `.dat` locks of scripted campaign missions and use only the script rules.
Not overridden: lock `.dat` lines of other hands (AI; TSK20 hand 1 blocks 27, and TSK01-03 etc. may carry more, not mapped) and missions of other campaigns with no `LockBuildings` (TSK03, TSK06, TSK10, 13, 17, 19, TCK, TBK, etc., not in this note's 13 sets; their `.dat` locks are the only rules there and use Blocked/Granted only).

## 3. When does `OnHouseBuilt` fire

**Sequence (Internal, `KM_Houses.pas:1234-1270`, verified).** In `IncBuildingProgress`, on the build step that completes the stone stage, synchronously and in one tick: `fBuildState := hbsDone`, stats `HouseEnded`, `Activate(True)` (`:669-717`: `Locks.HouseCreated` = default unlock, `Stats.HouseCreated`, fog reveal, house action, demands), then repair registration, then `gScriptEvents.ProcHouseBuilt(Self)` as the last statement ("since it could destroy this house", `:1269`). Event handler runs in the same call stack.

| Moment | Tick |
|---|---|
| Last builder work step (house complete, operational) | T |
| Default unlock of children (`HouseCreated`) | T, before the event |
| `OnHouseBuilt` handler runs, script `HouseAllow(true)`/`HouseUnlock` | T, after default unlock |
| Build menu shows the new permission | first UI refresh at or after T (Observable) |

So "completion of X" = the tick the house becomes operational (site-complete and operational coincide; no gap). A rule `X -> Y Default` is applied after the default parent check, in the same tick. **Not fired** for houses placed complete: `!SET_HOUSE` uses `AddHouse(..., False)` (`KM_MissionScript_Standard.pas:360-364`), which does not pass `IncBuildingProgress`, hence the start-time `TraditionalUnlock` loop (`TSK20.script:210-212`). Gaps: houses given complete by script actions and houses changing owner not checked (only for hand 0 rules, not used by these missions).

## 4. Not covered by "completion -> lock Granted/Default"

| Item | Evidence |
|---|---|
| Start-state rules: houses present at start must trigger rules (no event for them) | `TSK20.script:210-212`; `KM_MissionScript_Standard.pas:360-364` |
| Start grants independent of any completion (Store Granted; TSK08 Watch tower and Quarry) | `TSK20.script:41`, `TSK08.script:178-181` |
| Rule mode Default is gated by the default parent in `houses.json`; the script gate (X built) is additional, so effective unlock = script gate AND default parent | `docs/research/kam-remake/house-unlock.md:60-61`, section 1 |
| Block (`hlBlocked`) is a third state: type never opened (Fisherman, Town hall, Siege workshop, Market) | section 1 |
| `.dat` Blocked/Granted at start for hands without a script (AI, unscripted missions) | section 2 |
| Destroyed houses: no re-lock found (unlock is permanent, scripts have no `OnHouseDestroyed` lock calls) | grep in section 1 |
| `.dat` hand-0 locks of scripted missions are dead data, no model support needed | section 2 |

**Verdict.** The model "completion of X gives lock of Y Granted or Default, per hand, plus start-of-mission lock state" holds for all 22 scripted missions; the extra needed pieces are the start-application rule and a start-of-mission lock state (Blocked/Default/Granted per type), which `.dat` conversion can fill from the table above when no script exists.
