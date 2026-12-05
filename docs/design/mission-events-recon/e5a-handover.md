# E5a handover (partial)

Branch `feat/events-e5a` (worktree agent branch). Production code for E5a-1 and E5a-2 is written but NEVER BUILT,
formatted or tested: expect compile errors on the first build.

**Done.**
- `src/data/include/kr/data/mission_events.hpp`: `TimeOp`/`TimeCondition` replaced by `EventOp`, `EventConditionKind`,
  `EventCondition` (flat pre-order node: kind, op, hand, won, value, houses keys, units keys, size),
  `makeTimeCondition(op, ticks)`, `kMaxEventConditionNodes = 255`; `MissionEvent::when` is `std::vector<EventCondition>`.
- `src/data/src/mission_events.cpp`: recursive `readNode`/`readLeaf` (time, count, outcome, all, any; one key per
  node, empty all/any refused, count needs a key, node cap) and `writeNode`/`writeKeys`; `readEvent` and
  `writeMissionEvents` use them.
- `src/data/{include/kr/data/goal_sets.hpp,src/goal_sets.cpp}`: new `expandUnitEntry(name, UnitTypeTable, out)` shared by
  goal sets and events (`any_warrior`, `any_serf`); `readUnits` calls it.
- `tools/asset_import/src/event_script.cpp`: P10 reader `importArmiesDead` (+ `parseArmyTerm`, `parseArmyCondition`),
  called first in `importMissionEvents` for `onunitafterdied` (before the `ontick` early return); time events use
  `makeTimeCondition`. Frame check is exact: begin / ifnot<flag>then / if((..)and(..))then / begin / ShowMsg /
  <flag>:=true; / end; / end;; `procedure.last == first + 7`.
- `src/content`: `convertCondition` (anonymous, original_map.cpp), `checkEventConditions(file, houses, units)` (public,
  declared in original_map.hpp), `toSimEvents` gains `houses` and `units` parameters; load error wired in
  `applyEventsFile` (original_map.cpp, skipped when `rules.units == nullptr`) and `scenario_build.cpp`;
  `world_assembly.cpp` passes `data.houseTypes`, `data.unitDefinitions.types`.
- Existing tests adapted: `tests/data/mission_events_test.cpp`, `tests/content/match_assembly_test.cpp`
  (`makeTimeCondition`), `tests/asset_import/campaign_script_test.cpp` (`.when[0].value`).

**Remaining.**
1. Build (`tools/check.ps1 -BuildDir build/<name>`, see contract for the FetchContent dirs), fix compile errors,
   clang-format all touched files, rerun the quick suite. Check other users of `toSimEvents` (only world_assembly.cpp)
   and of `data::TimeOp` (grep found none left in src/tools/tests).
2. Tests (critical only): in `tests/data/mission_events_test.cpp` a round trip of a nested
   `all[count(units+houses), any[count, outcome]]` tree plus refusals (two keys in one node, empty all, `is` not
   won/lost, hand 16, op `~`, count with no key, more than 255 nodes); in `tests/asset_import/campaign_script_test.cpp`
   a synthetic TSK01-shaped script importing to the expected JSON of e5a-map.md section 3 (and refused variants with
   `or`, a different flag, an extra statement, message `script line N:`), plus a real TSK01 case skipped without
   `KR_KAM_REMAKE_DIR` (one event). Use the existing TSK02 case as the pattern.
3. Scenario `tests/data/scenarios/event_armies_dead_message.json` (auto-globbed): copy the terrain and fight setup of
   `feed_retarget_dead_warrior.json` in short form (hand 0 `militia` group, hand 1 `sword_fighter` group with
   `attackUnit` order at tick 5 or so, store house of hand 1); event `when`
   `{"all":[{"count":{"hand":0,"units":["any_warrior"],"op":"==","n":0}},{"count":{"hand":1,"houses":["store"],"op":">=","n":1}}]}`
   -> message 0 to hand 0; expect `messageCount` 0 `during` [0, N] and 1 `by` a margin tick (measure the death tick;
   the old scenario shows the militia dies before 400 when attacked at 80). Also an unresolved key case is optional.
4. Commit on the branch (formatted, warning-free build, green quick suite). Delete this file after the merge.

**Notes.** The imported TSK01 events are build output in `<dataDir>/events/`, not in the repo: nothing to regenerate.
`readNode` writes `nodes[index].size` after children; the `all`/`any` loop in `readNode` relies on `value.size() == 1`.
