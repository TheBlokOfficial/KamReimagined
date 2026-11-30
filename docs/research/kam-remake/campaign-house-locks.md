# Campaign house locks (TSK, TPR scripts)

Source: `D:\Gry\KaM Remake Beta r16397\Campaigns\<campaign>\<mission>\<mission>.script` (untrusted text, read only). Status: partial, Q2 (`.dat` locks) not read.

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

Not read in this slice. Note from `docs/design/house-unlock.md:44-47`: TSK20 `.dat` has `BLOCK_HOUSE 27` for the Inn. Script `HouseAllow(false)` for all and later `HouseUnlock` run after `.dat` and win (Internal).

## 3. When does `OnHouseBuilt` fire

Not verified against Remake source. From usage: scripts call `States.HouseOwner(aHouseID)` and `States.HouseType(aHouseID)` and treat the call as a built house (`TSK20.script:218-224`, comment on `TraditionalUnlock` "Use Traditional Unlock Order"). `docs/research/kam-remake/house-unlock.md:12` says the default unlock runs on `TKMHouse.Activate` (completion). Inference: `OnHouseBuilt` is on completion; unverified.
