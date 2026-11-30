# House unlock tree

Design note for phase 4: which houses a hand may build, how that opens up, and how a map or mission changes it.
Behaviour comes from [house-unlock.md](../research/kam-remake/house-unlock.md) (R, its Observable rows are the spec);
the first build of the tree is already in `main` from G2 ([economy-g2-construction.md](economy-g2-construction.md)
K1-K5, [economy-g2-build-ui.md](economy-g2-build-ui.md) B7). This note records what is kept, what is still missing
(per-map trees, the stats page, tests) and the slices for it.

## What the player sees (kept)

**Start and unlock.** Only the Store can be built at the start. Completing a house of type X, or a mission placing one,
makes every type with `releasedBy = X` buildable, in the same tick, for good: destroying X never re-locks. A plan or a
house under construction unlocks nothing. Each type has one parent, no AND/OR, no resource or population condition
(R §1; table in `assets_src/houses/houses.json`, `releasedBy`). Store gives School and Inn, School gives Woodcutters and
Quarry, Sawmill gives nine types.

**Mission overrides.** `BLOCK_HOUSE n` makes a type unbuildable for the current hand whatever its parent does,
`RELEASE_HOUSE n` makes it buildable without its parent, `RELEASE_ALL_HOUSES` does that for every type; the last
command for a type wins, and both beat the chain, which keeps updating underneath (R §2).

**Build menu.** A locked house keeps its slot with sprite 41, hint text 156 ("Building not available at this time"),
click ignored; blocked and not-yet-unlocked look the same; the button flips the moment the permission becomes true. No
message, sound or log on unlock (R §3). Wood and stone are never checked here. The stats page shows a house row when
the hand can build it or owns one; the ratios page shows sprite 41 for a house that is blocked and not built.

## What exists

| Part | Where |
|---|---|
| `releasedBy` per type, validated (one start type, no cycles) | `data/house_types.cpp:285-523` |
| Per hand `m_houseUnlocked` bits and `m_houseLocks[hand][type]` (Default, Blocked, Granted); `houseUnlocked`, `setHouseLock`, `releaseAllHouses`; Store-type start bits | `sim/world.cpp:59-97,837-864`, `world.hpp:144-152,1324` |
| Unlock on a created house | `sim/world_houses.cpp:135` (`unlockReleasedHouses`) |
| Plan validation: `checkHousePlan` ends in `valid && world.houseUnlocked(hand, type)`; `placeHousePlan` and the re-check of a standing plan (`plan.cpp:212,234`) both use it, so a `PlaceHousePlan` command for a locked type is dropped like any invalid one (K2) | `sim/build_query.cpp:209` |
| Saved and hashed through the one state archive | `sim/world_save.cpp:135-140` |
| Mission commands parsed to `MissionHouseLock` and applied after the world is built | `content/mission_terrain.cpp:493-509`, `original_map.cpp:237` |
| Build menu entry `available`, locked sprite 41 and hint 156 | `game/game_input.cpp:586`, `ui/build_panel.cpp:26-128` |

## Gaps

**Per-map trees.** TSK20's script is not the default tree. It blocks everything but the Store, then unlocks on
completion: Store gives School, School gives Inn, Inn and Quarry give Woodcutters, Woodcutters give Sawmill, Sawmill
gives Watch tower, Iron mine, Gold mine, Coal mine, Vineyard, Farm, Weapon workshop and Barracks, and so on; Quarry,
Fisherman, Marketplace, Town hall and Siege workshop are never unlocked
(`Campaigns/The Shattered Kingdom/TSK20/TSK20.script:35-103`). So the Inn has two parents' worth of difference from the
default and Woodcutters have two parents (OR). We run no scripts, so today the Inn stays Blocked from the `.dat`
(`BLOCK_HOUSE 27`) for ever (session note `archive/sessions/2026-11/2026-11-15-economy-g4-impl-8.md:25`). Thirteen
other TSK scripts have a similar-sized block of these calls (not read; each may carry its own tree).

**Test and UI coverage.** The scenario vocabulary has no house-lock setup or expectation (tile `lock` only), the stats
page does not show locks (`ui/stats_panel.cpp:128` marks the spot, ST5).

## Design

**Tree as data, state per hand.** `content`/`data` own the trees; `sim` owns the state. A tree is a list of edges
`parent -> children` as masks (`releases[parent]`, one bit per child, 29 types fit in 32 bits) plus the start set. The
default tree is built from `releasedBy`. `World` holds a small list of trees and `handTree[hand]` (an index), so a map
can give each hand its own. Why: TSK20 needs OR parents and different edges, a per-type `releasedBy` cannot express it,
and masks keep `unlockReleasedHouses` a single OR. Per-hand index rather than per-world because the script locks hand 0
only.

**Effective permission, unchanged.** Blocked beats all, Granted beats the chain, else the unlocked bit. A tree only
changes which bits `unlockReleasedHouses` sets and which are set at the start. Unlock stays one-way, set from the same
call that creates the house.

**Map and save.** The tree choice and edges are a property of the map and are written into the save (state archive, so
the hash covers them, version bump). A load never reads the map again for them. The `.dat` locks stay as they are and
are applied after the tree is chosen, so a later command wins as in Remake. For a map with its own tree the importer
drops the `.dat` Blocked entry of each type the tree can unlock (the script's `HouseUnlock` would have overridden it).
Types the tree never unlocks stay unbuildable.

**No scripts.** The per-map tree is hand-written declarative data in `assets_src` (the rules only, no script text),
chosen by mission name in `assembleMatch`. This is the roadmap rule that building blocks belong to map, mission and
save.

**Command check.** Stays in `checkHousePlan`, which the UI preview and the sim share, so the build menu and the command
can never disagree. No separate check in `apply`.

**UI.** Reads `World::houseUnlocked` only; the menu and the stats page get `available` from the game layer, never the
tree. Same icon and text for both reasons, as in Remake.

## Open

- **O1 Unlock notice.** Remake says nothing when a house unlocks; the new button just changes. Proposal: a short
  message line or sound. Recommendation: not now; if wanted later it is a `deviations.md` entry, since the player
  sees it. The slices below do not depend on it.
- **O2 Why locked.** Remake shows the same hint for blocked and not-yet-unlocked. Proposal: hint names the parent house.
  Recommendation: keep Remake's behaviour in this phase; it is a visible deviation and needs the owner.
- **O3 Other TSK trees.** Whether TSK01-TSK18 scripts differ from TSK20's. Recommendation: a mapping slice reads
  them all before slice 4 and lists only the differing trees.
- **O4 TPR.** The Peasant Rebellion campaign belongs to phase 6; its lock scripts are read then. Recommendation: defer.
- **O5 Block unit and trade.** `BLOCK_UNIT` and `BLOCK_TRADE` are not building blocks. Recommendation: left to the
  mission-goals and market notes.

## Slices

The thin path (locked button, sim rejecting the plan, unlock on completion) is already merged, so the first slice pins
it and gives the later ones a way to be tested. Estimates are production lines.

| # | Slice | Modules | Lines | sim |
|---|---|---|---|---|
| 1 | Scenario vocabulary: setup `houseLocks` (hand, type, mode) and `unlocked` start flags; expect `houseUnlocked` per hand and type (at/during ticks) | `content` | ~120 | no |
| 2 | Stats page: `StatsHouse.available`, locked house shows sprite 41 and hint 156 (row shown when buildable or owned) | `ui`, `game` | ~80 | no |
| 3 | Mapping: read all TSK scripts' lock blocks, list distinct trees (O3) | docs only | - | no |
| 4 | Tree in sim: `releases` masks, `handTree`, list of trees, default from `releasedBy`, state archive and version bump | `sim` (opus) | ~150 | yes |
| 5 | Map trees: declarative tree data, `assembleMatch` picks it by mission, drops covered `.dat` blocks; TSK20 first | `content`, `data` | ~200 | no |

Scenario ideas (ADR-0017, `tests/data/scenarios/`):
- Slice 1: Store built at tick N, School placeable from N and not before; place a School plan at N-1 and expect no
  plan; destroy the Store and expect School still placeable; `BLOCK_HOUSE` for a type whose parent is built stays
  refused; `RELEASE_HOUSE` allows a Sawmill without a Woodcutters; a plan alone unlocks nothing.
- Slice 4: a tree with Woodcutters under both Quarry and Inn: either parent built unlocks it; save mid-run and load must
  give the same hash (the standard scenario replay and save checks).
- Slice 5: TSK20 hand 0: Inn refused at start, allowed after the School completes; Quarry never allowed; Sawmill
  allowed only after Woodcutters.
