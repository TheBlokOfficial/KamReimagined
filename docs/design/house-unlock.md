# House unlock tree

Design note for phase 4 and the base of ADR-0026 (house-unlock tree as map data): which houses a hand may build, how
that opens up, and how a map or mission changes it. Behaviour comes from
[house-unlock.md](../research/kam-remake/house-unlock.md) (R, its Observable rows are the spec) and
[campaign-house-locks.md](../research/kam-remake/campaign-house-locks.md) (C, the 13 lock sets of the TSK and TPR
campaigns, the `.dat` locks and the `OnHouseBuilt` tick). The first build of the tree is already in `main` from G2
([economy-g2-construction.md](economy-g2-construction.md) K1-K5, [economy-g2-build-ui.md](economy-g2-build-ui.md) B7).
The review [house-unlock-review.md](reviews/house-unlock-review.md) is answered in this version, the second review
included. The decision is [ADR-0026](../decisions/0026-house-unlock.md).

## What the player sees

**Start and unlock (kept).** Only the Store can be built at the start. Completing a house of type X, or a mission
placing one, makes every type with `releasedBy = X` buildable, in the same tick, for good: destroying X never re-locks. A
plan or a house under construction unlocks nothing. Each type has one default parent, no resource or population
condition (R §1; `assets_src/houses/houses.json`, `releasedBy`).

**Mission overrides (kept).** `BLOCK_HOUSE n` makes a type unbuildable for the hand whatever its parent does,
`RELEASE_HOUSE n` makes it buildable without its parent, `RELEASE_ALL_HOUSES` does that for every type; the last
command wins and both beat the default chain (R §2).

**Per-map unlock rules (new).** A scripted campaign mission changes the tree for its human hand: everything is Blocked
at the start but the Store, and a type opens when a named house is completed. TSK20 opens Inn after School, Woodcutters
after Inn, Sawmill after Woodcutters, and the Barracks, Watch tower and mines only after the Sawmill; Quarry, Fisherman,
Marketplace, Town hall and Siege workshop never open (C §1, set T-H). Other missions differ by edge and by strength
(sets T-A to P-E): most only gate, so a type opens when the named house is built and its default parent is built too.
Visible today as a defect: TSK20's hand 0 can build Barracks, Watch tower and Woodcutters from the start
(`TSK20.dat:62,67,68`, `RELEASE_HOUSE 21/17/9`) and never the Inn (`TSK20.dat:64`, `BLOCK_HOUSE 27`). The lines at
`TSK20.dat:190` are the AI hand's (`SET_CURR_PLAYER 1`, C §2) and stay as they are.

**Build menu (kept).** A locked house keeps its slot with sprite 41, hint text 156 ("Building not available at this
time"), click ignored; blocked and not-yet-unlocked look the same; the button flips the moment the permission becomes
true. No message, sound or log on unlock (R §3). Wood and stone are never checked here.

**Stats and ratios pages.** The stats page shows a house row when the hand can build the type or owns one, and has no
locked sprite (R §3, one rule for the whole page; the earlier idea of sprite 41 there is dropped). The ratios page shows
sprite 41 for a house that is Blocked and not built; a house only waiting for its parent shows normally. The ratios page
therefore needs the lock mode, not just the yes/no answer.

## What exists

| Part | Where |
|---|---|
| `releasedBy` per type, validated (one start type, no cycles) | `data/house_types.cpp:285-523` |
| Per hand `m_houseUnlocked` bits and `m_houseLocks[hand][type]` (Default, Blocked, Granted); `houseUnlocked`, `setHouseLock`, `releaseAllHouses`; Store-type start bits | `sim/world.cpp:59-97,837-864`, `world.hpp:144-152,1324` |
| Unlock on a created house, called from `insertBuiltHouse` (mission placement) and from site completion | `sim/world_houses.cpp:64,96,135` (`unlockReleasedHouses`) |
| Plan validation ends in `valid && world.houseUnlocked(hand, type)`; the placement and the re-check of a standing plan use it, so a `PlaceHousePlan` for a locked type is dropped like any invalid one (K2) | `sim/build_query.cpp:209` |
| Saved and hashed through the one state archive | `sim/world_save.cpp:135-140` |
| Mission `.dat` commands parsed to `MissionHouseLock`, applied before the mission houses are placed | `content/mission_terrain.cpp:493-511`, `original_map.cpp:237-245` |
| Build menu entry `available`, locked sprite 41 and hint 156 | `game/game_input.cpp:586`, `ui/build_panel.cpp:26-128` |

Missing: unlock rules, a read of the lock mode for the UI, the stats row rule (`ui/stats_panel.cpp:128` holds a stale
comment about locked sprites), the ratios page lock look (`ui/ratios_panel.cpp` has none), scenario vocabulary for house
locks (tile `lock` only).

## Design

**Unlock rules per hand.** The tree is a rule table in each hand's state: "completing a house of type X sets the lock of
type Y to Granted or Default". It is stored per hand as, for each X, a Granted mask and a Default mask over the 29 types
(2 masks of `uint32` per type per hand, ~2 KB). `unlockReleasedHouses(owner, type)` keeps its `releasedBy` loop for the
default chain and then applies the rules of `type` through `setHouseLock`: Granted sets Granted; Default turns a Blocked
type into Default and leaves Granted and Default alone (R §2, `HouseAllow(true)`). Several rows may name the same Y, so
an OR needs no extra mechanism. The rules are mission data: the TSK and TPR scripts are not run, their calls are
translated into a declarative unlock file at import (see "Map data and save").

**Effective permission.** Unchanged: Blocked is never buildable, Granted always, Default only when the default parent
bit is set (`releasedBy`). So a Default rule opens Y only when X is built and Y's `houses.json` parent is built; it never
opens a type whose default parent is missing. Blocked is left only through a rule, `RELEASE_HOUSE` or
`RELEASE_ALL_HOUSES`.

**Start state.** Each hand has a start lock mode per type (Blocked, Default, Granted), set through the existing
`setHouseLock` before the mission houses are placed. `.dat` `BLOCK_HOUSE` gives Blocked, `RELEASE_HOUSE` Granted. In the
13 scripted lock sets the script's `LockBuildings(0)` erases every hand-0 `.dat` lock and the script is the only rule
(C §2), so the import writes the final hand-0 state (Blocked for all but the Store, plus a few start grants such as
TSK08's Watch tower and Quarry) and the game has no override order to keep: that state replaces the hand-0 `.dat`
entries, it is not appended to them. The Store's start mode is part of the data: Granted in TSK20, Default in the other
12 sets (C §1); both look the same at the start, since the Store's chain bit is set. Hands and missions without a
generated file keep their `.dat` locks as today.

**Houses placed at start.** Remake's `OnHouseBuilt` does not fire for houses a mission places complete, and TSK20 adds an
explicit loop for them (C §3). Here the rules run in the same call that creates the house, so a placed house triggers
them with no extra pass: `insertBuiltHouse` already calls `unlockReleasedHouses` (`world_houses.cpp:64`), and
`populateWorld` sets locks and rules first and places the houses after (`original_map.cpp:237-245`). The result does not
depend on the placement order, since a rule sets a lock mode and the chain sets a bit, and the two are only combined
when the permission is read. This was chosen over folding the rules into the start state at import because that would
need the importer to repeat the sim's rule logic over the placed houses, in a second place.

**Tick.** A rule fires in the call that completes the house, after the default unlock, which is the tick the house
becomes operational and the build menu may offer it (C §3: default unlock, then the handler, one call stack). The
completion call is the one that already unlocks the default children, so no extra tick appears and no event queue is
added.

**No re-lock.** Destroying X changes nothing. Rules and unlocks are one-way, as in Remake (C §4).

**Map data.** The rules and start modes of a mission are a declarative per-mission unlock file: per hand the start lock
mode per type, plus `rules: [{when: house type completed, type, mode: Granted|Default}]`. The asset import
([ADR-0003](../decisions/0003-asset-pipeline.md)) produces it from the mission `.dat` and `.script` of the TSK and TPR
campaigns. The script-frame reader (`LockBuildings`, the `TraditionalUnlock` edges, TSK08's start grants) lives in the
import tool and never in the runtime game; a script that leaves the frame fails the import, so no lock is lost silently.
Only TSK and TPR are in scope, because the roadmap supports no other Remake campaign (`roadmap.md:75-77`). Runtime
`content` reads the generated file into `OriginalMap` and nothing else. The key is the mission's path in the installation
(campaign folder and mission name), the way `original_map.cpp:210-221` already finds the `.dat` next to the `.map`; there
is no campaign key. A mission without a generated file uses its `.dat` locks only. Phase 5 extends the same format with
mission events.

**Save.** The rules go into the state archive next to the lock modes (`world_save.cpp:133-142`), so the hash covers
them and a load never reads the map for them. On load each entry is checked with `ar.check((granted | default) &
~houseTypeMask) == 0` (as at `world_save.cpp:137`), and the table is indexed only by types below
`kMaxLockableHouseTypes`. The world save version is bumped; saves of any other version are refused, as before
([ADR-0002](../decisions/0002-simulation-core.md): no migration before the first release). Per the contract the sim
change needs this note as its justification line.

**Command check.** Stays in `checkHousePlan`, which the UI preview and the sim share, so the menu and the command never
disagree. No separate check in `apply`.

**UI.** The build menu keeps `available` from `World::houseUnlocked`. The ratios page needs a read-only
`World::houseLock(hand, type)` to tell Blocked from waiting; no UI code reads rules.

**Rejected: goal conditions.** The condition language of [ADR-0025](../decisions/0025-mission-goals.md) (predicates over
`HandStats` counters) would reuse code, but goals are evaluated every 27 ticks while an unlock must fire in the
completion call, and the "ever built" counter it would need does not exist before goals slice G4. No mapped script has a
compound or count condition, only the house type (C §1, §4). Revisit only if one appears.

**Rejected: list of trees with `handTree[hand]`.** An edge list in unlock bits cannot express Blocked-until-granted or
Default-versus-Granted, and the two script semantics differ in the ratios look. Lock-mode rules cover all 13 sets. Turning
the default chain into masks would be churn: it is 29 iterations per completion and shows nothing.

## Elements

| Element | Class |
|---|---|
| Store only at start; unlock on completion or mission placement in the same tick; no re-lock; a plan unlocks nothing | Observable |
| `BLOCK_HOUSE`, `RELEASE_HOUSE`, `RELEASE_ALL_HOUSES`, last wins, beat the chain | Observable |
| Scripted campaign trees (TSK20 Granted; the other 12 sets Default, gating) | Observable |
| Build menu sprite 41, hint 156, click ignored | Observable |
| Stats row rule, ratios sprite 41 for Blocked and not built | Observable |
| Rule table per hand as Granted and Default masks, applied in `unlockReleasedHouses` | Internal |
| Rules in the state archive, hashed, no map read on load | Internal |
| Import writes the final start state, no `.dat` override order in the game | Internal |
| Rules fire from the creating call, also at mission start | Internal |
| Import writes a declarative unlock file per mission from `.dat` and script, keyed by the mission path; runtime reads only that file | Internal |
| Scenario `houseLock` and `unlockRule` go through the in-memory `.dat` and `OriginalMap`, so `populateWorld` keeps its order | Internal |
| `World::houseLock` read for the ratios page | Internal |

Determinism and replay: the rules are per-hand integer masks in hashed state, evaluated in the completion call, with no
order hazard. Cost is O(types) per completion.

## Review findings

All ten findings are resolved; none is dropped.

- **1 `.dat` interaction:** resolved. The import writes the final hand-0 state from the script (Blocked for all but the
  Store), so `RELEASE_HOUSE 21/17/9` of TSK20 no longer leaks and no `.dat` entry is dropped by hand.
- **2 Rules on lock modes:** adopted, with the Granted and Default masks.
- **3 Ratios page:** `houseLock` added and a slice for it.
- **4 O3 before the model:** done by C (13 sets, all scripts of TSK and TPR read, every call has the same frame, hand 0,
  house-type trigger only). The SUS, HFV, AED, TBK scripts are outside this phase; the importer fails on any script off
  the frame, which is where they would surface.
- **5 Invisible `sim` slice:** the sim slice is small, brings the scenario setup, and the TSK20 import follows at once.
- **6 Keying:** by the mission path in the installation, no campaign key (second review, finding 1).
- **7 Tick:** settled by C §3, pinned in Design.
- **8 Stats wording:** one rule, R's row rule; no locked sprite there.
- **9 Start flags in scenarios:** dropped; scenarios place the parent house at setup.
- **10 Gaps text:** rewritten, with the visible TSK20 defect.

## Second review findings

All six are resolved.

- **1 Rule data (major):** a declarative file per mission produced at import; the script reader is import-side only
  (Design, "Map data").
- **2 Invisible first slice:** the first slice is the import and the TSK20 start state, with no `sim` change.
- **3 No mapping slice:** added as slice 2.
- **4 Save details:** the `ar.check`, the index bound and the refusal of other versions are in Design, "Save".
- **5 Scenario vocabulary:** goes through the in-memory `.dat` and `OriginalMap`.
- **6 Store start mode:** stated in "Start state", with the replacement of the hand-0 `.dat` entries.

Noted for phase 5: rules fire on every `insertBuiltHouse`, so a later event that gives a house triggers them too; C §3
does not say what Remake does for script-given houses.

## Open

- **O1 Unlock notice.** Remake says nothing when a house unlocks. Not now; if wanted later it is a `deviations.md` entry.
- **O2 Why locked.** Keep Remake's single hint; a hint naming the parent would be a visible deviation.
- **O3 Other scripts.** Closed by C for TSK and TPR. Other campaigns' scripts are read when their phase comes.
- **O4 TPR.** The importer takes TPR scripts with the same frame, but the data is only exercised when phase 6 loads that
  campaign.
- **O5 Block unit and trade.** Left to the mission-goals and market notes.

## Slices

Each is at most ~300 production lines; estimates are production lines. The first slice shows the TSK20 start state in
the build menu with no `sim` change; the `sim` rule slice follows the mapping slice and the scenario vocabulary.

| # | Slice | Modules and files | Lines | sim |
|---|---|---|---|---|
| 1 | Import: script-frame reader and the per-mission unlock file for TSK20; `content` reads it into `OriginalMap` and applies the start locks (replacing hand-0 `.dat` entries) through `setHouseLock`; build menu shows Barracks, Watch tower, Woodcutters locked at start | `tools/asset_import`; `content`: `original_map.cpp`, `original_map.hpp` | ~250 | no |
| 2 | Mapping: `World` lock fields and save block, scenario setup and expect tables, `populateWorld` | read only | none | no |
| 3 | Scenario vocabulary: setup `houseLock` (to `BLOCK_HOUSE` and `RELEASE_HOUSE` lines) and `unlockRule` (to the `OriginalMap` rule field); expect `houseUnlocked` per hand and type at a tick | `content` scenario loader and runner | ~130 | no |
| 4 | Rule table: per-hand masks, `World::setUnlockRule`, `World::houseLock`, rules applied in `unlockReleasedHouses`, state archive with `ar.check`, version bump; `populateWorld` passes the rules before placing houses; scenarios | `sim`: `world.hpp`, `world.cpp`, `world_houses.cpp`, `world_save.cpp`; `content` | ~140 | yes |
| 5 | Other sets: the 12 remaining lock sets (TSK start grants such as TSK08), all TSK and TPR missions through the same reader, import fails on a script off the frame | `tools/asset_import` | ~90 | no |
| 6 | Ratios page lock look (sprite 41 for Blocked and not built) and the stats row rule, replacing the stale comment | `ui`: `ratios_panel.cpp`, `stats_panel.cpp`; `game` | ~70 | no |

Scenario ideas ([ADR-0017](../decisions/0017-scenario-expectations.md), `tests/data/scenarios/`):
- Slice 3: Store built at tick N, School placeable from N and not before; destroy the Store and School stays placeable;
  `BLOCK_HOUSE` for a type whose parent is built stays refused; `RELEASE_HOUSE` allows a Sawmill without a Woodcutters; a
  plan alone unlocks nothing.
- Slice 4 (through the vocabulary): rule Inn to Woodcutters Granted and Quarry to Woodcutters Granted, either house
  unlocks it; a Default rule does not open a type whose default parent is missing; a rule fires for a house placed
  complete at setup, in either placement order; save mid-run and load give the same hash.
- Slice 4, TSK20 hand 0: Barracks, Watch tower and Woodcutters refused at tick 0; Inn allowed in the tick the School
  completes; Quarry never allowed; Sawmill only after Woodcutters.
