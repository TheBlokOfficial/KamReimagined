Pinned to `main` d3e796d.

# G2-5 code map: hand house locks, unlocks, mission block/release

Slice: per-hand `unlocked` and `lockMode` in `World`, unlock on house creation, mission commands to the world, save v36. Not mapped: G2-4 (plan commands, plan pools, save v35).

## 1. Spec rows (verbatim-short)

Source `docs/design/economy-g2-construction.md:128-132`, `docs/decisions/0018-economy-g2.md:72-73,25`.

| Row | Text |
|---|---|
| K1 | `unlocked[29]` and `lockMode[29]` with `{Default, Blocked, Granted}`; Store unlocked at start. Effective: Default gives the unlocked flag, Blocked never, Granted always (PL §3). Saved |
| K2 | `PlaceHousePlan` for a type that is not effectively unlocked is dropped like any invalid command. Remake has no such check on the command path, only the disabled build button (Internal) |
| K3 | When a house of type X is created (built or placed by a mission) every type with `releasedBy = X` becomes unlocked, permanently, also if X is destroyed. A plan alone unlocks nothing |
| K4 | `ctBlockHouse` sets Blocked (overrides unlock and grant), `ctReleaseHouse` sets Granted, `ctReleaseAllHouses` sets Granted for all |
| K5 | Locked slots look the same for both reasons; the UI reads the effective flag |
| ADR 12 | "Hand locks (K1-K4): `unlocked[29]` and `lockMode[29]` per hand (Default, Blocked, Granted), saved. Creating a house of type X (built or from a mission) permanently unlocks every type with `releasedBy = X`." |
| Tests 10, 18 | Scenario-review list: unlock chain (K3); "`ctBlockHouse` overrides a grant (K4)". Line 192-193: vocabulary to add first includes "lock state at a tile" (tile locks, not house locks) |
| X7 / Open 3 | Mission-placed finished houses flatten and clear objects: already true, see 3 |

Remake research `docs/research/kam-remake/economy-construction-placement.md:65-78` (PL §3) adds: init only Store unlocked; unlock evaluated on creation only; `ctBlockHouse` `hlBlocked`, `ctReleaseHouse` `hlGranted`, `ctReleaseAllHouses` `hlGranted` for all houses; scripting `HouseAllow`/`HouseUnlock` are out of scope (no script engine). Savegames store locks and flags.

## 2. Code places

| What | Where |
|---|---|
| Hand state precedent | `world.hpp:100-112` (`setHandController`, `setAlliance`/`alliance`); fields `world.hpp:778-780` (`m_handControllers`, `m_enemies` u32 row per hand); init `world.cpp:240` (`m_enemies(defaultEnemies())`); setter `world.cpp:993-1010` |
| `kMaxPlayers` = 27 hands | `src/sim/include/kr/sim/house.hpp:15`. The 29 is the house type count |
| `visitFields` | `world.cpp:1120`. Hands: controllers `1124-1127`, enemies loop `1128-1133` (with `ar.check`), then `Terrain::visit` `1134`. Put lock data right after the enemies loop (before terrain). Pool<House> visit at `1191`. G2-4 touches only after `Pool<Unit>`, so no overlap |
| `houseUnlocked` seam | decl `build_query.hpp:41` (comment `:28-31` says default is G2-5); default `return true` at `build_query.cpp:129-131`; sole caller `build_query.cpp:209` (`check.valid = valid && inputs.houseUnlocked(hand, type)`). No test overrides it (only `OnePlan` overrides `plansAt`, `tests/sim/build_query_test.cpp:75`) |
| Unlock hook | `World::insertBuiltHouse`, `world.cpp:457-475` (after `m_houses.create` succeeds, `:464`). The only creator today; mission houses reach it via `populateWorld` `original_map.cpp:213-214`. G2-9 completion must call the same private helper |
| `releasedBy` data | `kr/data/house_types.hpp:42` (comment) and `:93` (`std::optional<std::uint8_t> releasedBy`, id of unlocking type, none = start type); parse `src/data/src/house_types.cpp:228-247,316-360` (resolved to ids, cycles rejected); shipped data `assets_src/houses/houses.json` (all 29 types; only `store` has none). Test `tests/data/house_types_test.cpp:276-323`. World reads it via `World::houseTypes().types[t].releasedBy` (`world.hpp:161`) |
| Mission import | `src/game/src/mission_terrain.cpp`: `apply` dispatch `:160-218` (commands before `SET_CURR_PLAYER` dropped `:174`; `SET_ALLIANCE` branch `:192`), `addAlliance` `:435-444`, script id to type `houseTypeOf` `:295-300` (id 26 has no type, range `0..data::kHouseScriptIdCount-1` as in `addScriptHouse` `:309-310`). Result struct `mission_terrain.hpp:21` (`alliances`); moved at `original_map.cpp:161`; `OriginalMap` field `original_map.hpp:108`, `MissionAlliance` `:77-84`; applied in `populateWorld` `original_map.cpp:207-212` (alliances first, then houses) |
| Scenario path | `src/game/src/scenario.cpp:156-191` builds a `MissionScript` from the scenario file (players: `hand`, `allyOf` only: `scenario_file.hpp:55-58`, parser `scenario_file.cpp:321-340`) |
| Save version | `world_save.hpp:20` `kWorldSaveVersion = 34`; comment on fields `world.hpp:413`; test table `tests/sim/world_save_test.cpp:217-265` (row 34 `:264`), check `:863-876` (`kSaveVersions.size() == kWorldSaveVersion`, last fingerprint equals `worldSchemaFingerprint(schemaWorld())`, all distinct). Fingerprint is schema-based, so new `ar.value` calls change it without editing `schemaWorld()` (`:137`); the implementer reads the new value from the failing run. G2-4 appends row 35, G2-5 row 36 (expect a trivial merge conflict on this table and on `world_save.hpp:20`) |

## 3. Behaviour facts that settle open points

- Mission import of finished houses already flattens and clears objects (`mission_terrain.cpp:376-405`, X7 satisfied); `populateWorld` then calls `insertBuiltHouse`. Open 3 of the spec can be closed.
- The hook point for "mission-placed houses on load" is therefore `insertBuiltHouse`; no extra importer code is needed for K3.
- Order inside a mission file does not matter for locks: Blocked/Granted are modes, unlocks come from houses, effective flag is evaluated on read.

## 4. Does G2-5 need a player command?

No. K1-K5 define no command; locks change only through mission import (`ctBlockHouse`, `ctReleaseHouse`, `ctReleaseAllHouses`) and house creation. K2 enforcement lands on the G2-4 `PlaceHousePlan` path through `checkHousePlan`. The command codec, `Command` variant and `commands` tests stay untouched.

## 5. Checklist

1. `World`: per hand a lock mode (Default/Blocked/Granted) and an `unlocked` bit set (house types are 29, fits u32; reserve bits >= types.size() as zero). Init: types with no `releasedBy` unlocked for every hand. Public: `houseUnlocked(hand, type)` (effective; false for hand or type out of range), `setHouseLock(hand, type, mode)` and `releaseAllHouses(hand)` (or `setHouseLock` in a loop in `populateWorld`). Doc comments like `world.hpp:106-112`.
2. `insertBuiltHouse` (`world.cpp:464`): set `unlocked` for every type whose `releasedBy == type`, for the owner only.
3. `visitFields`: marker/values after `world.cpp:1133` with `ar.check` (mode <= Granted, no bits beyond type count). Bump `kWorldSaveVersion` to 36, add row 36 in the test table, update the `world.hpp:413` comment.
4. `checkHousePlan` (`build_query.cpp:209`): use `world.houseUnlocked(hand, type)` (see Gap 1).
5. Import: parse `BLOCK_HOUSE`, `RELEASE_HOUSE`, `RELEASE_ALL_HOUSES` in `mission_terrain.cpp` `apply` (after `:195`, needs `m_hand`), result vector (e.g. `MissionHouseLock {hand, type, mode}` or `releaseAll`) in `mission_terrain.hpp`, `original_map.hpp`, `original_map.cpp:161`, applied in `populateWorld` (before houses, after alliances, `:210-212`).
6. Docs: close Open 3 in `economy-g2-construction.md:199`; roadmap G2-5 row.

## 6. Tests

| Test | Kind | Pattern to copy |
|---|---|---|
| Locks are hashed, saved, loaded; invalid mode or stray bit rejected (`InvalidValue`) | C++ unit, `[sim][save]` (critical per CLAUDE.md) | `tests/sim/world_save_test.cpp:402-433` (alliance hash and corrupted byte) |
| Fingerprint row 36 | table edit | `world_save_test.cpp:264,863-876` |
| Unlock on `insertBuiltHouse`: Store gives School and Inn; destroyed X keeps it; Blocked beats grant and unlock; Granted beats Default | C++ unit in sim | `tests/sim/build_query_test.cpp` style with a table from `houseTypes()`; the shared `makeWorld` has few types, so build a small `HouseTypeTable` with `releasedBy` like `schemaWorld()` `world_save_test.cpp:141-148` |
| Commands to `populateWorld` | C++ unit in game | `tests/game/original_map_test.cpp:432-455` (SET_ALLIANCE: parse result then `populateWorld`) plus `tests/game/mission_houses_test.cpp:139-149` (`load` helper) |
| Marker query invalid when locked | C++ unit | `build_query_test.cpp` |

Scenario vocabulary (ADR-0017) cannot express this: `ScenarioPlayer` has only `hand` and `allyOf` (`scenario_file.hpp:55-58`), there is no lock script field, no plan command (G2-4) and no expectation on unlocked types. Per CLAUDE.md missing vocabulary is added first; spec scenarios 10 and 18 are review-session work, so G2-5 uses C++ tests. Cheap vocabulary later: `players[].blocked/released` plus an `expect` on `houseUnlocked`.

## 7. Gaps and recommendations

1. **Where K2 lives.** The seam is a virtual on `BuildQueryInputs` whose default (true) knows no world. Recommend: `checkHousePlan` calls `world.houseUnlocked(hand, type)` directly (AND the old virtual for now so G2-4 code that overrides inputs still compiles); delete the virtual seam in a cleanup. Update the comment `build_query.hpp:28-31`.
2. **Exact mission command names and parameters.** Spec gives only the Remake enums (`ctBlockHouse` and so on); the research note has no syntax or range rules, and Remake source is off limits. Best guess from the enum naming: `!BLOCK_HOUSE <id>`, `!RELEASE_HOUSE <id>`, `!RELEASE_ALL_HOUSES`, with `<id>` a house script id (like `SET_HOUSE`). Unverified. Recommend: the implementer checks with the user or a campaign `.dat` under `KR_KAM_REMAKE_DIR`, grepping the three names, before coding; tolerant parse (missing, out-of-range or no-type id such as 26: ignore silently, as the other commands do).
3. **Id space.** Use script ids through `houseTypeOf` (`mission_terrain.cpp:295`), not houses.json ids. Recommend that, with a test.
4. **Commands before `SET_CURR_PLAYER`** are dropped by the generic guard `:174`. Recommend: same for locks (unverified in Remake).
5. **Representation and size.** Spec says `unlocked[29]`; the type count comes from data, not a constant. Recommend bit sets sized by `kMaxHouseTypes`-style u32 and a save check on bits beyond `types.size()`, not hard-coded 29.
6. **Hand-over of unlock by an ally or by the enemy's house.** K3 says "a house of type X is created": recommend owner only (PL §3 unlock is per hand `Locks`).
7. **Unlock on load.** A loaded save restores flags; do not recompute from houses (destroyed X must stay unlocked, K3).
8. **UI (K5)** is not part of this slice; the Build tab reads `World::houseUnlocked` later.
