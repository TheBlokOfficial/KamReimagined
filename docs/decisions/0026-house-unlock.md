# ADR-0026: House unlock tree as mission data

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
Only the Store is buildable at the start and a completed house opens its children. The scripted TSK and TPR missions change that tree for their human hand, and today TSK20 shows the defect: Barracks, Watch tower and Woodcutters are buildable at once and the Inn never. Behaviour is pinned by the Remake research ([house-unlock.md](../research/kam-remake/house-unlock.md), [campaign-house-locks.md](../research/kam-remake/campaign-house-locks.md)) and the design note [house-unlock.md](../design/house-unlock.md); its two reviews are in [reviews/house-unlock-review.md](../design/reviews/house-unlock-review.md). The runtime game does not read Remake files ([ADR-0003](0003-asset-pipeline.md) point 8) and the roadmap wants campaign scripts as a small declarative format made at import.

## Decision
**Rule model.** Per hand, a lock mode per type (Default, Blocked, Granted) and a rule table "completing a house of type X sets the lock of type Y to Granted or Default", stored as a Granted and a Default mask per X. `unlockReleasedHouses` applies the rules of the completed type after the `releasedBy` chain, in the call that creates the house, so a mission-placed house fires them too and no event queue is added. Effective permission is unchanged: Blocked never, Granted always, Default only with the default parent built. Nothing re-locks. Details are in the note.

**Rule data.** A declarative per-mission unlock file: per hand the start lock mode per type and rules `{when: house type completed, type, mode: Granted|Default}`. The asset import produces it at build time from the mission `.dat` and `.script` of the TSK and TPR campaigns; the script-frame reader lives in the import tool and never in the game, and a script off the frame fails the import. Runtime `content` reads only the generated file into `OriginalMap`. The key is the mission's path in the installation (campaign folder and mission name), as missions are found today (`original_map.cpp:210-221`); there is no campaign key. A mission without a generated file uses its `.dat` locks only.

**Fit with ADR-0003.** The importer is a build step reading the Remake installation (point 1), and the generated file is an asset next to the copied mission (point 8), so the game still reads no Remake file at runtime. The format is the one phase 5 extends with mission events.

**Start state.** The generated file holds the final state: the script's `LockBuildings(0)` erases the hand-0 `.dat` locks, so its start locks replace those entries and no override order exists in the game. The Store's start mode is Granted in TSK20 and Default in the other 12 lock sets.

**Save.** The masks are saved and hashed with the lock modes. Load checks `(granted | default) & ~houseTypeMask == 0` per entry with `ar.check` and indexes only types below `kMaxLockableHouseTypes`. The world save version is bumped; a save of another version is refused, as before (ADR-0002: no migration before the first release).

**Scenarios.** Setup `houseLock` and `unlockRule` go through the in-memory `.dat` and `OriginalMap` ([scenario.hpp:20-22](../../src/content/include/kr/content/scenario.hpp)), so `populateWorld` keeps its order: locks and rules, then houses.

**UI.** The build menu keeps `World::houseUnlocked`. The ratios page reads a new `World::houseLock` to show sprite 41 for a Blocked, unbuilt house; the stats page uses Remake's row rule with no locked sprite.

## Alternatives considered
- **Script-frame reader in runtime `content`** → the game would parse PascalScript at mission load, against ADR-0003 point 8 and the declarative direction.
- **Goal conditions of [ADR-0025](0025-mission-goals.md)** → evaluated every 27 ticks while an unlock must fire in the completion call; no mapped script needs a compound condition.
- **Edge list in unlock bits (`handTree[hand]`)** → cannot express Blocked-until-granted or Default versus Granted.
- **Fold rules into the start state at import** → the importer would repeat the `sim` rule logic over placed houses, in a second place.
- **Campaign id and mission id as key** → no such key exists in `assembleMatch`; the path already identifies the mission.

## Consequences
We gain the campaign trees with one rule path in `sim`, a build-time check that no script lock is lost, and a format phase 5 extends. We take a `sim` save bump (old saves refused), a new generated file per scripted mission, and a rule that fires on every `insertBuiltHouse`, so a phase-5 event giving a house triggers it too. The import slice comes first and needs no `sim` change; a mapping slice precedes the scenario vocabulary and the `sim` slice.

## Slices
Order: import, mapping, vocabulary, `sim`, other sets, pages.

| # | Goal | Modules and files | Lines | `sim` |
|---|---|---|---|---|
| H1 | Import reader and unlock file for TSK20; start locks applied in `populateWorld`; Barracks, Watch tower, Woodcutters locked in the menu | `tools/asset_import`, `content` | ~250 | no |
| H2 | Mapping of lock fields, save block, scenario tables | read only | none | no |
| H3 | Scenario vocabulary `houseLock`, `unlockRule`, expect `houseUnlocked` | `content` scenario | ~130 | no |
| H4 | Rule masks, `setUnlockRule`, `houseLock`, application, `ar.check`, save bump, scenarios | `sim`, `content` | ~140 | yes |
| H5 | The other 12 lock sets, all TSK and TPR missions, fail on a script off the frame | `tools/asset_import` | ~90 | no |
| H6 | Ratios page lock look, stats row rule | `ui`, `game` | ~70 | no |
