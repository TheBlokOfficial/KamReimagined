# G1 map: mission goals (pinned to commit d6a1547)

Mapping slice G1m for G1 of [ADR-0025](../../decisions/0025-mission-goals.md). Partial: the `scenario_file`/`scenario_expect` side, `GameInput::localHand` wiring and the units.json serf key are not read (see "Not verified"). Spec: [mission-goals-end.md](../mission-goals-end.md), research [mission-goals.md](../../research/kam-remake/mission-goals.md).

## Spec rows G1 implements (verbatim)

Note, "Deciding": "Goals are evaluated every tick for every undecided hand, so the result appears on the tick the condition is met (#58). Defeat is tested first: any unsatisfied survive goal loses; otherwise a hand with at least one victory goal and all of them satisfied wins. A victory goal is also satisfied once its target hand has lost. A mission with no victory goal is never won by goals but can still be lost. A hand that won or lost is not checked again, and its units and houses stay where they are; ... AI hands decide silently; only the local hand raises the end screen."

Note, "Goals in the file": "`ADD_GOAL condition status message player` (a victory goal) and `ADD_LOST_GOAL ...` (a survive goal). The status parameter is ignored. A message id drops an `ADD_GOAL` but keeps an `ADD_LOST_GOAL`, as in Remake. The target `player` must be an enabled hand. Conditions 3 (buildings), 4 (troops), 6 (military assets), 7 (serfs and schools) and 8 (economy buildings) are supported; 1, 2, 5 and anything outside 0..8 are dropped with a log line."

Note, "Condition language": predicates `count(hand, set, op, n)` (op `==`, `>=`, `<=`; a set is a list of house types, plus optionally "any warrior" and "any serf"; "The count reads `HandStats` as `World` keeps it"), `outcome(hand, won|lost)`, `time(op, ticks)`; combinators `all[...]`, `any[...]`, no negation. "A goal is `{kind, condition}`."

Note, "Remake conditions as instances": "`ADD_GOAL` n with target hand t becomes a victory goal `any[count(t, set_n, ==, 0), outcome(t, lost)]` ... `ADD_LOST_GOAL` n becomes a survive goal `count(t, set_n, >=, 1)`. Conditions 3, 4, 6, 7, 8 are the sets `set_3` to `set_8`, kept as data ... `assets_src/missions/goal_sets.json`, read by `data` like `combat_rules`, loaded by `content` and part of the rules fingerprint. Rows use house and unit keys, not ids. Condition 6 as the research table says (Tannery not counted)."

Research condition table (mission-goals.md:33-37; "has" = count > 0):

| Id | "Thing exists" test |
|---|---|
| 3 | any of Store, School, Barracks, TownHall |
| 4 | army count > 0 (all warriors) |
| 6 | army > 0 OR any of Barracks, CoalMine, WeaponWorkshop, ArmorWorkshop, Stables, IronMine, IronSmithy, WeaponSmithy, ArmorSmithy, TownHall, SiegeWorkshop (Tannery in a Remake comment, not in its code) |
| 7 | any School OR serf count > 0 |
| 8 | any of Store, School, Inn |

Parse rules (mission-goals.md:15-17): P0 out of 0..8 or unsupported = dropped; P2 non-zero drops ADD_GOAL but the LOST_GOAL is kept; P3 must be an enabled hand else the command is silently ignored; applies to the current hand (SET_CURR_PLAYER), ignored if none. Evaluation (mission-goals.md:64-71): victory goal satisfied if target `HasLost` OR condition holds; all goals AND; defeat beats victory.

## Code G1 plugs into

**Mission command parsing** (`src/content/src/mission_terrain.cpp:167-221`, `apply`): commands dispatch by `name` after `m_hand` (current hand, `std::optional`) check; alliances are the model.
```
if (name == "SET_ALLIANCE") { addAlliance(command); return; }
if (name == "BLOCK_HOUSE" || name == "RELEASE_HOUSE" || name == "RELEASE_ALL_HOUSES") { addHouseLock(command); return; }
```
`addAlliance` (`mission_terrain.cpp:480-489`): reads `command.param(0)` (optional<int>), range-checks against `kMaxHands`, pushes `{.hand=*m_hand, .other, .alliance}` to `m_result.alliances`. Result struct `MissionTerrainResult` (`mission_terrain.hpp:14-28`) holds `std::vector<MissionAlliance> alliances; // in command order`; moved into `OriginalMap` at `original_map.cpp:232` (`result.map->alliances = std::move(applied.alliances);`). `OriginalMap` (`original_map.hpp:115-130`) is positional-initialised in `match_assembly.cpp:44-54` (generated world: ten `{}`), so a new member must be appended there too (or given a default and the list extended). Where `kMaxHands` vs `kMaxPlayers`: apply uses `kMaxHands`; "enabled hand" validation is not in the parser (nothing like it exists yet; `World::handController` has only Human/Ai, every hand is Human until AI import).

**Alliances into World** (`original_map.cpp:288-293`, `populateWorld`, called by `buildWorld` `world_assembly.cpp:308-319`):
```
for (const MissionAlliance& alliance : map.alliances) {
    world.setAlliance(alliance.hand, alliance.other, alliance.alliance);
}
```
`assembleMatch` (`match_assembly.cpp:39-95`) calls `buildWorld(*map, sim, request.seed)` (line 82), then `chooseLocalHand`, returns `MatchSetup{world, look, playerColors, localHand, mapName, mode (request.fightMode ? Fight : Build), notes}` (`match_assembly.hpp:21-29`). `MatchRequest` has `fightMode` (`match_request.hpp:29`); `map_catalog.cpp:131` detects `SET_TACTIC`. Goals therefore follow alliances: `MissionTerrainResult.goals` -> `OriginalMap.goals` -> a `populateWorld` loop calling `world.setGoals(hand, std::vector<Goal>)`. Goal sets (data) must reach the parser through `MissionTerrainRules` (built by `makeMissionRules`, `world_assembly.cpp:291-302`, positional aggregate of references into `SimData`/`ImportData`).

**Loading data** (`world_assembly.cpp:33-233` `loadSimData`; `235-289` `loadImportData`): pattern `auto x = data::readX(dataDir / "dir" / "file.json", ...); if (!x.ok()) { out.error = x.error.toString(); return out; } data.x = std::move(x.table);`. Reader pattern: `parseX(std::string_view)` + `readX(path)` returning `{table, JsonError error}` with `ok()` (`house_types.hpp:168-178`, `unit_types.hpp:165-175`), strict, house/unit by key; `data` CMake lists sources by hand (`src/data/CMakeLists.txt`, alphabetical), `kr_data` has deps `core` only, and `kr/data/json.hpp` is the yyjson wrapper. House type has `key` (`house_types.hpp:107`, "snake_case, e.g. swine_farm"), `UnitTypeTable::idOfKey(key)` and `kind` (Citizen/Warrior/Animal, `unit_types.hpp:53,162`). `HouseTypeTable` has no idOfKey; resolve by scanning `types[].key`. `assets_src/missions/` does not exist yet (only `assets_src/unlocks/` per `unlocksDir`, a per-map optional file that is not in the fingerprint).

**Rules fingerprint** (`src/content/src/save_file.cpp:26-44, 229-241`): a hard-coded list; a data file joins by one new line in the returned vector.
```
std::vector<fs::path> rulesFiles(const fs::path& dataDir, const fs::path& kamDir) {
    const fs::path defines = kamDir / "data" / "defines";
    return {dataDir / "terrain" / "terrain_kinds.json", ... dataDir / "houses" / "work_plans.json",
            dataDir / "objects" / "map_objects.json"};
}
std::optional<std::uint64_t> rulesFingerprint(...) {
    core::StateHasher hasher;
    hasher.add(sim::kWorldSaveVersion);
    for (const fs::path& path : rulesFiles(dataDir, kamDir)) {  // hashes size + bytes of each; missing file = nullopt
```
Add `dataDir / "missions" / "goal_sets.json"`. Effect: the file must exist or `rulesFingerprint` returns nullopt (saves and menu Load become unavailable); every existing test with real data dir needs the file in `assets_src/missions/`. The header check also compares `sim::kWorldSaveVersion` (`save_file.cpp:221-222`).

**Tick order** (`src/sim/src/world.cpp:914-985`, `World::tick`): `++m_tick; m_events.clear();` then regenerateHitPoints, updateFallingTrees, growTrees, growFields, updateGroups, updateUnits, updateHouses, updateSchools, updateProjectiles, commands applied (sorted by hand), `sweepUnits()`, passability update, `updateBuilderAssignment()`, `if (logisticsDue()) { updateLogistics(); ... }`, debug asserts, then snapshot swap/capture. Counters change in place: unit `quantity` drops in `kill` at the death tick (`unit_death.cpp:37-39`, UnitDied emitted at :34), created in `world.cpp:219`; houses `quantity` incremented at completion (`world_houses.cpp:65-67` `insertBuiltHouse`, `97-100` `completeSite`) and decremented at destruction only when `BuildState::Done` (`world_houses.cpp:447-449`; else `--wip`). Everything that changes stats happens before the debug asserts, so the new step goes right after `updateLogistics` block (before the asserts and `std::swap(m_previousSnapshot...)`, `world.cpp:969-980`), as `updateGoals()`; appending `HandWon`/`HandLost` to `m_events` there lands in `lastEvents()` of the same tick. Outcome change of a hand is visible to later hands in the same pass (decide all hands from stats first, then apply outcomes, or iterate by hand index; pick one and say so: `outcome(t, lost)` of a hand decided earlier in the same tick otherwise depends on order).

**Hand statistics usable by `count`** (`src/sim/include/kr/sim/hand_stats.hpp:10-46`, `World::handStats(hand)` `world.hpp:179`): `HandStats{ std::vector<HouseStats> houses; // by house type id; std::vector<UnitStats> units; // by unit type id }`, `HouseStats{quantity, wip, open}` (quantity = completed houses only; wip = plans and sites), `UnitStats{quantity (alive; drops on the death tick), training}`. So `count` of a house set = sum of `houses[type].quantity` (completed, alive; sites do not count, matching the note), warriors = sum of `units[t].quantity` over types with kind Warrior, serfs = `units[serfType].quantity`. Unit quantity also counts animals and a unit that is dying already is excluded. `sim` has `m_unitDefinitions.types.types[t].kind` (UnitTypeTable) for "any warrior" at evaluation; alternatively content resolves "any warrior" to a list of unit type ids (preferred: no kind lookup in sim, and a node stores `houseMask` + `unitTypes`).

**World save/hash** (`src/sim/src/world_save.cpp:117-170`, `visitFields`): one function serves save, load, hash and schema fingerprint (`World::visit` templates instantiated for Save/Load/Hash/Schema, `world_save.cpp:427-430`; `hashState` `:432-435`). A per-hand field is written next to `m_enemies`/`m_houseLocks`, e.g.
```
for (std::uint32_t hand = 0; hand < kMaxPlayers; ++hand) {
    auto& enemies = self.m_enemies[hand];
    ar.value(enemies);
    ar.check((enemies & ~kAllHands) == 0 && ((enemies >> hand) & 1U) == 0);
}
```
Variable-length lists use `auto n = (uint32_t)self.m_x.size(); ar.count(n, limit); if constexpr (Ar::kLoading) { if (ar.ok()) self.m_x.resize(n); }` then `ar.value`/`ar.check` per element (`world_save.cpp:181-208`, trees/fields). So goals + outcome need no separate hash code; goal nodes must be validated with `ar.check` (child indices < node count and, to avoid cycles, child index > parent index; hand and type ids in range). Version: `kWorldSaveVersion = 76` (`world_save.hpp:20`); a bump needs a new row in the append-only table `tests/sim/world_save_test.cpp:244-336` (last: `SaveVersion{76, 0xB0EE'4349'9E18'F1FAULL}, // World m_pending command queue (ADR-0024)`) with the new `worldSchemaFingerprint`, so G1 changes a test file: 77 unless another slice merged first.

**Events** (`src/sim/include/kr/sim/world_event.hpp:178-181`): `using WorldEvent = std::variant<UnitDied, UnitRemoved, GroupDied, MeleeStrike, RangedAim, HouseDamaged, HouseDestroyed, HouseStruck, TreeFelled, HouseUnstaffed, HouseExhausted, PlanPlaced, PlanRejected, PlanRemoved, WareOrderCompleted, UnitTrained, MarketTraded, GroupSplit>;` each event a struct with `friend bool operator==(...) = default;`, emitted `m_events.emplace_back(X{...})`. Output only (`world.hpp:1342`, "never saved or hashed"). Add `struct HandWon { std::uint8_t hand = 0; ... }`, `HandLost` and append both to the variant (check any `std::visit` over WorldEvent with exhaustive overloads: not searched).

**game consumption**: `GameSession::simulateTick` (`src/game/src/game_session.cpp:52-80`) calls `m_world.tick()`, then copies `m_world.lastEvents()` into `m_frameEvents` (:63-64), then terrain renderer update and `afterTick(tickCount)`. `advance` (`game_session.cpp:40-50`):
```
const FrameSteps steps = m_loop.advance(elapsedNs, speed);
m_alpha = steps.alpha;
bool heightChanged = false;
m_frameEvents.clear();
for (int i = 0; i < steps.ticks; ++i) {
    heightChanged = simulateTick(beforeTick, afterTick) || heightChanged;
}
return heightChanged;
```
Signature `advance(elapsedNs, speed, const BeforeTick&, const AfterTick& = {})` (`game_session.hpp:60-61`). `GameSession` does not know the local hand (the hand lives in `GameInput::Options.localHand`, `shell.cpp:467`; `GameInput::localHand()` used `match_screen.cpp:271`), so the stop predicate needs the hand passed in (a new `advance` argument or `setLocalHand`). `MatchScreen::phaseSimulation` (`match_screen.cpp:159-180`) runs `m_session.advance(...)` only when `maySimulate()` (`m_pauseSources.none()`, `match_screen.hpp:84-97,125`: `enum class PauseSource : std::uint8_t { Key, Count }`); afterwards `phaseEvents` reads `m_session.frameEvents()` (:196-200). `m_leave` ends the frame (`match_screen.cpp:92-105`): `return m_leave ? Transition::endMatch(MatchResult::Quit) : Transition::none();`.

**Match end** (`src/game/src/transition.hpp:11,30-34`): `enum class MatchResult : std::uint8_t { Quit };` and `Transition::endMatch(MatchResult)`. Shell: `case Transition::Kind::EndMatch: endMatch(); break;` (`shell.cpp:207-209`), `Shell::endMatch()` (`shell.cpp:332-342`) resets the match and calls `m_menu->onMatchEnded()` = `show(Page::SinglePlayer)` (`src/menu/include/kr/menu/menu.hpp:76`); the result value is ignored by the shell today. G1 interim: in `phaseEvents`/after `phaseSimulation` scan `frameEvents()` for `HandWon/HandLost` with `.hand == m_input.localHand()`, set a `m_result`, and return `Transition::endMatch(MatchResult::Win/Defeat)` (add both enumerators; `frame()` currently only knows `m_leave`).

## Design findings

1. **Where `GoalSystem` lives**: ADR names a "step"; sim code is `World` member functions split by topic (`world_*.cpp`, `school.cpp`, `market.cpp` ...). Make `src/sim/src/goal.cpp` with `World::updateGoals()` plus `src/sim/include/kr/sim/goal.hpp` (`Goal{kind, root}`, `GoalNode`), not a separate class; the CMake list is by hand.
2. **Reuse**: mirror `setAlliance` (`World::setGoals(hand, goals)` in `populateWorld`) and `HandStats::visit` for save; reuse `ar.count`/`ar.check`; reuse the `unlocks` reader (`mission_unlocks.cpp`) as the parser template, `readX/parseX` + `JsonError`.
3. **Condition tree for later reuse**: the node array must stay generic (count/outcome/time/all/any); G1 only produces count, any and the survive/victory kinds. Do not build `outcome`/`time` evaluation unless tested; either implement all three (cheap) or leave out and state it.
4. **Same-tick order**: `outcome(t, lost)` of a target decided in the same tick needs a fixed order (by hand, ascending) or a two-phase pass; this is determinism-relevant and visible. ADR is silent.
5. **Hand validity**: "enabled hand" has no counterpart in code (all kMaxPlayers hands exist). A hand with no houses and no units defeated at tick 1 is a risk: a `count(>=1)` survive goal on a hand the mission never populated loses at once; on import pick "enabled" = hand has anything placed in the mission (houses, units or groups), decide and note it. Also every victory goal on an empty hand is satisfied at tick 1.
6. **Fingerprint**: new file in `rulesFiles` makes `rulesFingerprint` fail without the file; asset-staging/CMake copy of `assets_src/missions/` must be checked (not mapped). Tests with `kr::content::rulesFingerprint` fixtures may hard-code the file list.
7. **Save bump 77** touches `tests/sim/world_save_test.cpp` (new fingerprint row) and every golden hash in tests (state hashes include new per-hand fields); G1 then also invalidates old saves (no migration pre-release, per `world_save.hpp:25-27`).
8. **Scenario/`--map` matches without goals** never end; outcome `Playing` stays; no change to scenario runner needed for G1 (G1t does vocabulary).

## Size and split

G1 at ~300 lines does not fit one slice: it spans four modules (`data`, `content`, `sim`, `game`) with ~7 new/changed production files (`goal_sets` reader + header + CMake; `mission_terrain` parse + result/OriginalMap/populate; `save_file` fingerprint; `goal.hpp/.cpp`, `world.hpp`, `world_save.cpp`, `world_event.hpp`, `world.cpp`; `game_session`, `match_screen`, `transition`) and a sim save bump with test row. Proposed split:
- **G1a data + content** (~130 lines, sonnet): `src/data/include/kr/data/goal_sets.hpp`, `src/data/src/goal_sets.cpp`, `src/data/CMakeLists.txt`, `assets_src/missions/goal_sets.json`, `src/content/src/save_file.cpp` (fingerprint), `world_assembly.cpp/.hpp` (load into `SimData`/rules), `mission_terrain.cpp/.hpp` + `original_map.hpp/.cpp` (parse into content-side `MissionGoal` list, passed on but not yet given to sim). Parser tests in C++ (ids 0/1/2/5/9, message id, disabled target).
- **G1b sim** (~110 lines, opus): `src/sim/include/kr/sim/goal.hpp`, `src/sim/src/goal.cpp`, `world.hpp`, `world.cpp` (step + `setGoals`), `world_save.cpp` + `world_save.hpp` (77), `world_event.hpp`, `tests/sim/world_save_test.cpp` row, `populateWorld` loop in `original_map.cpp`.
- **G1c game** (~60 lines, sonnet): `game_session.hpp/.cpp` (stop predicate + local hand), `match_screen.cpp/.hpp`, `transition.hpp`. Order a, b, c; only after c is the result visible, so G1b+G1c may be one session if the owner wants a visible path per merge.

## Not verified (ran out of budget)
- `units.json` key for the serf and whether `HouseTypeTable` has a key lookup; no `assets_src/missions/` dir exists; how the staging copies `assets_src` data; users of `WorldEvent` variant with exhaustive visits; `scenario_file.hpp`/`scenario_expect_table.cpp` (G1t); whether `GameInput::localHand()` is accessible from `MatchScreen::frame` for the event check (it is used at `match_screen.cpp:271`).
