# Drzewo odblokowań domów (EN)

Research for Phase 4 (game loop). Reference: KaM Remake r16397, copy `D:\Projekty\kam_remake_ref` (`c24539f`). Paths are relative to that repo unless they start with `assets_src`/`docs`. Tags: **Observable** = visible to the player, **Internal** = implementation. **Changelog check:** the `r_____` section after r16397 (`Changelog.txt:17-21`) has no entry touching locks, unlocks, mission block/release commands or the build menu, so nothing below is flagged as post-r16397.

## 1. Default unlock chain

**Mechanism** (`src/hands/KM_HandLocks.pas`). Per hand, `fHouseUnlocked[house]` booleans (default False) plus a per-house tri-state `hlDefault/hlBlocked/hlGranted` (default `hlDefault`; `:64-65`). **Internal.**

| Fact | Source | Tag |
|---|---|---|
| Only the Store is unlocked at start: `fHouseUnlocked[htStore] := True` in the constructor | `KM_HandLocks.pas:62` | Observable |
| Unlock = a house of type X is **activated** (`TKMHouse.Activate`, comment "Only activated houses count") calls `Locks.HouseCreated(type)`; this sets `fHouseUnlocked[H] := True` for every H whose `ReleasedBy = type` | `KM_Houses.pas:684`, `KM_HandLocks.pas:69-83` | Observable |
| "Activated" covers a house finished by builders and a house created by a mission script (`aWasBuilt` is False for the latter); a plan or a house under construction does not count (not re-verified where builders call `Activate`, inferred from the comment and the `aWasBuilt` parameter) | `KM_Houses.pas:669,684-685`, `KM_HandLocks.pas:79` | Observable |
| No "first of its kind" test: every completion re-runs the loop, and re-setting True is idempotent. The unlock happens in the same call as completion (no delay, no tick offset) | `KM_HandLocks.pas:73-75` | Observable |
| **Destroying the unlocking house never re-locks.** `fHouseUnlocked` is only ever set to True (`:62,75`); no code clears it. Persisted in saves | `KM_HandLocks.pas:156,166` | Observable |
| Effective permission `HouseCanBuild`: `hlDefault` -> `fHouseUnlocked`; `hlBlocked` -> False; `hlGranted` -> True | `KM_HandLocks.pas:87-95` | Observable |
| The unlock parent is **data, but compiled into code**: `UnlockedByHouse` per house in the const array `HOUSE_DAT_X` ("looks like House.Dat, but hardcoded"). Not read from a game file | `src/res/KM_ResHouses.pas:233,227,705-708` | Internal |
| Our repo already has the same table as data: `releasedBy` in `assets_src/houses/houses.json` (29 entries, matches the Remake array line by line) | `assets_src/houses/houses.json:3-31` | Internal |

**Full table** (parent -> children; Remake `UnlockedByHouse` lines 242-550, order of the array is alphabetical by English name, verified against `houses.json`).

| Unlocked by (built) | Houses it unlocks |
|---|---|
| (start) | Store |
| Store | School, Inn |
| School | Woodcutters, Quarry |
| Woodcutters | Sawmill |
| Sawmill | Coal mine, Iron mine, Gold mine, Fisherman, Farm, Vineyard, Weapon workshop, Barracks, Marketplace |
| Quarry | Watch tower |
| Iron mine | Iron smithy |
| Iron smithy | Weapon smithy, Armor smithy, Siege workshop |
| Gold mine | Metallurgist |
| Metallurgist | Town hall |
| Farm | Stables, Swine farm, Mill |
| Mill | Bakery |
| Swine farm | Butchers, Tannery |
| Tannery | Armor workshop |

Every house has exactly one parent; there are no AND/OR requirements, no resource or population conditions. The Marketplace and Town hall are not special cases. Changelog history (old entry `Changelog.txt:1994`): "School+Inn and Quarry+Woodcutters are unlocked in pairs to speedup early game" (Observable, consistent with the table).

## 2. Mission script control

**`.dat` commands** (parsed in `src/mission/KM_MissionScript_Standard.pas:567-595`, names at `KM_MissionScript.pas:104-107`; all apply to the "current hand" set by `SET_CURR_PLAYER`, ignored when no hand is current). **Observable.**

| Command | Parameters | Effect |
|---|---|---|
| `!BLOCK_HOUSE` | P0 = house script id (0-based, `HOUSE_ID_TO_TYPE`, range-checked) | lock := `hlBlocked`; house can never be built |
| `!RELEASE_HOUSE` | P0 = house script id | lock := `hlGranted`; buildable without its parent |
| `!RELEASE_ALL_HOUSES` | none | lock := `hlGranted` for every house |
| `!BLOCK_UNIT` | P0 = unit id (humans only), P1 = 0 default / 1 = militia in Town hall only | unit blocked in School/Barracks/Town hall; unrelated to house chain |
| `!BLOCK_TRADE` | P0 = ware id | ware cannot be traded in the Market |

**Precedence** (**Observable**). One enum per house, so the last command applied for that house wins; `hlBlocked` and `hlGranted` both beat the chain (`KM_HandLocks.pas:90-94`). A granted house is buildable at start even if its parent is missing; a blocked house stays blocked even after its parent is built. The chain flag keeps updating underneath, so only a later command can change it. No other source of locks exists.

**House script ids** (`KM_ResHouses.pas:193-199`, 0-based, equal to `scriptId` in `houses.json`): 0 Sawmill, 1 Iron smithy, 2 Weapon smithy, 3 Coal mine, 4 Iron mine, 5 Gold mine, 6 Fisherman, 7 Bakery, 8 Farm, 9 Woodcutters, 10 Armor smithy, 11 Store, 12 Stables, 13 School, 14 Quarry, 15 Metallurgist, 16 Swine farm, 17 Watch tower, 18 Town hall, 19 Weapon workshop, 20 Armor workshop, 21 Barracks, 22 Mill, 23 Siege workshop, 24 Butchers, 25 Tannery, 26 (none), 27 Inn, 28 Vineyard, 29 Marketplace. Out-of-range ids are skipped silently; id 26 maps to no house (the `htNone` slot).

**Inn / Tavern.** No special case in the lock code. The Inn (script id 27) is released by the **Store** like the School, so by default it is buildable once any Store is completed (or script-placed). A map that must keep it locked uses `!BLOCK_HOUSE 27`; one that wants it early uses `!RELEASE_HOUSE 27`. The Inn sits in the GUI grid at row 1, slot 2 (`docs/research/kam-remake/gui-build-menu.md:27`). **Observable.**

**Other script surfaces** (not `.dat`; r16397 includes them, added in version 5057, `src/scripting/KM_ScriptingActions.pas:2518-2556`). Observable for script maps only.
- `Actions.HouseUnlock(hand, type)` sets `hlGranted`. The comment says it does not override blocked houses, but the code sets `hlGranted` unconditionally, so it does override (code and comment disagree; the code is the behaviour).
- `Actions.HouseAllow(hand, type, allowed)`: `False` on default or granted -> `hlBlocked`; `True` on blocked -> back to `hlDefault` (not granted).
- `States.HouseUnlocked` / `HouseCanBuild` read the effective permission (`KM_ScriptingStates.pas:3467-3472`).
- The map editor saves back as BLOCK_HOUSE for blocked, RELEASE_HOUSE for granted, and RELEASE_ALL_HOUSES only when all are granted (`KM_MissionScript_Standard.pas:1055-1071`). Internal.

**Block unit effect.** `GetUnitBlocked` disables the train button and greys the scroll image in the School, Barracks and Town hall panels (`src/gui/pages_game/KM_GUIGameHouse.pas:1293,1352,1427,1439`) and refuses the order in the houses (`KM_HouseBarracks.pas:336`, `KM_HouseTownHall.pas:117`). Observable.

## 3. Observable UI

| Item | Behaviour | Source | Tag |
|---|---|---|---|
| Locked house in build grid | **Not hidden.** The button stays in its slot; icon replaced with sprite id **41** (the "question mark / blocked" tile, same id as the ratio screen "Question mark" comment); click handler removed, so clicking does nothing | `src/gui/pages_game/KM_GUIGameBuild.pas:214-219`; `KM_GUIGameRatios.pas:139` | Observable |
| Hint of a locked house | `TX_HOUSE_NOT_AVAILABLE` = text id **156** "Building not available at this time" (same text for blocked and not-yet-unlocked; the player cannot tell why) | `KM_GUIGameBuild.pas:218`; `gui-build-menu.md:42` | Observable |
| Available house | real `GUIIcon`, hint = house name + `TX_BUILD_HOUSE_POSTFIX` | `KM_GUIGameBuild.pas:207-213` | Observable |
| Refresh | `UpdateState` is polled while the tab is visible; the button switches to the real icon the moment the permission becomes true | `KM_GUIGameBuild.pas:201-220` | Observable |
| Message on unlock | **None found.** `HouseCreated` only flips booleans; no `gGame.ShowMessage`, sound or log call in the hands unit, and its only caller is `Activate` (`KM_Houses.pas:684`). Player only notices that the icon changed | `KM_HandLocks.pas:80-83`; grep of `src/hands` for "unlock/released" returns only the flag code | Observable |
| Stats page (F3 style) | A house row is shown when `HouseCanBuild` is true **or** the player owns at least one | `KM_GUIGameStats.pas:190` | Observable |
| Ratios page | A house that is **blocked** (not merely locked by chain) and has none built shows icon 41 instead of its picture; chain-locked houses show normally | `KM_GUIGameRatios.pas:127-139`; `Changelog.txt:2363` | Observable |
| Wood/stone availability | not checked in the menu (see `gui-build-menu.md:42`) | | Observable |

## Open points

- Where builders call `TKMHouse.Activate` (on completion versus first built stage) was not traced; the comment and the `aWasBuilt` flag point to completion.
- Sprite 41 is `rxGui` per the existing build-menu note; its look was not inspected here.
- AI code also uses `ReleasedBy` to build the parent first (`src/ai/KM_AIMayorBalance.pas:207-210`); not relevant to the player-facing tree.
