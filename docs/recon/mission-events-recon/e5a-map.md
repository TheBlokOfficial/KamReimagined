# E5a mapping (ADR-0031 slice E5a)

Pinned to the tree at `37f1349`. Paths relative to the repo root, except the game install
(`D:\Gry\KaM Remake Beta r16397\Campaigns\...`). Excerpts verbatim. Not verified: the `.dat` start armies of TSK01 hands 3
and 4 (binary, not read), and the actual in-game firing (nothing was built or run).

## 1. Spec rows

- docs/decisions/0031-mission-events.md:68 `| E5a | JSON count/all/any/outcome, importer P10; visible: TSK01 armies-dead message | data, content, tools/asset_import | ~150 |`
- ADR :25-28 `when` "is an ADR-0025 condition tree read by the goal evaluator (the lost-target rule stays in the goal step)"; events run at slot 15b after goals, in file order; no repeat, counter or variable.
- docs/design/mission-events.md:36-42 "`when` is a `sim::ConditionNode` pre-order tree of ADR-0025 (`Count`, `Outcome`, `Time`, `All`, `Any`) ... P10 is `All(Count(3, warriors) == 0, Count(4, warriors) == 0)`. No new condition kind is added ... A missing `when` means true. The goal-only rule ... must live in the goal step, not in the shared leaf evaluator".
  Resolved by the code: the lost-target rule is not in `conditionHolds` (src/sim/src/goal.cpp:99-129, Count reads `m_handStats` only, Outcome reads `m_outcomes`); it lives in `setMissionGoals` as `Any(count == 0, outcome(t, lost))` (src/content/src/world_assembly.cpp:106-111). So `Count(3, warriors)==0` does not hold for a Lost hand with warriors alive. No sim change needed.
- mission-events.md:86 trigger row `State | when with count, outcome, all, any | P10 | Observable`; :147 `P10 armies dead message (TSK01) | all(count == 0) + message`.
- mission-events.md:188-192 JSON: "`{time: {op, ticks}}`, `{count: {hand, houses: [keys], units: [keys], op, n}}` where the unit key `anyWarrior` expands to every warrior type (... the mapping slice aligns this with `goal_sets.json`), `{outcome: {hand, is: "won"|"lost"}}`, `{all: [..]}`, `{any: [..]}`; `op` is `==`, `>=`, `<=`. ... Limits: 255 events, 16 actions per event, `kMaxGoalNodes` per `when`."
  Alignment finding: assets_src/missions/goal_sets.json:5 and src/data/src/goal_sets.cpp:50,56 use `"any_warrior"` and `"any_serf"` (snake_case, the only two unit "any" names), house keys from houses.json. Recommended: events reuse `any_warrior` / `any_serf`, not `anyWarrior`.
- mission-events.md:271 test row: "`all(count == 0)` fires the tick the last warrior dies and not while a hand is Lost with warriors alive".
- Remake: campaign-scripts-difficulty.md:22 `P10 | event: when P3 and P4 army counts are 0 -> message (once) | yes | TSK01 | OnUnitAfterDied, States.StatArmyCount(p)`. `StatArmyCount` = `gHands[h].Stats.GetArmyCount` = sum of `GetUnitQty` over WARRIOR_MIN..WARRIOR_MAX (kam_remake_ref src/hands/KM_HandStats.pas:572-579).

Timing (inference, differs slightly from Remake): Remake checks only inside `OnUnitAfterDied`, after the death animation (KM_ScriptingEvents.pas:1039 note "a delay of several ticks between OnUnitDied and OnUnitAfterDied"); we check every tick at 15b, so the message comes in the tick `m_handStats` reaches 0, a few ticks earlier, and would also fire in tick 1 if both counts started at 0 (TSK01 hands 3 and 4 have armies per the script's own behaviour; `.dat` unverified). Fired once via `MissionEvent::fired`.

## 2. Current code and where to extend

**sim: nothing to change.** `sim::MissionEvent::when` is already a `std::vector<ConditionNode>` pre-order tree (src/sim/include/kr/sim/event_state.hpp:70), evaluated by `conditionHolds(event.when, 0)` (src/sim/src/event_state.cpp:165), validated by `isValidEvent` (event_state.cpp:84) and saved/hashed with it. Node type (src/sim/include/kr/sim/goal.hpp:19-39):
```
    enum class ConditionKind : std::uint8_t { Count, Outcome, Time, All, Any };
    enum class CompareOp : std::uint8_t { Equal, AtLeast, AtMost };
    struct ConditionNode { ConditionKind kind; CompareOp op; std::uint8_t hand; HandOutcome outcome; std::uint32_t value;
        std::uint64_t houses; std::uint64_t units; std::uint16_t size = 1; };  // size = subtree node count, itself included
```
`inline constexpr std::uint32_t kMaxGoalNodes = 255;` (goal.hpp:52); masks hold type ids below `kMaxGoalTypes = 64`. Save version is 87 (src/sim/include/kr/sim/world_save.hpp:20); E5a changes no saved layout, no bump.

**data: `src/data/include/kr/data/mission_events.hpp` and `src/data/src/mission_events.cpp`.** Today `when` is time only:
```
    struct TimeCondition { TimeOp op = TimeOp::AtLeast; std::uint32_t ticks = 0; ... };   // hpp:32-37
    struct MissionEvent { TimeCondition when; std::vector<EventAction> actions; ... };     // hpp:73-78
```
```
        bool readCondition(const JsonValue& value, TimeCondition& when, JsonError& error) {      // cpp:21-32
            if (!jf::expectObject(value, "'when'", error) || !jf::checkKeys(value, {"time"}, error)) { return false; }
            ... return jf::readNameMember(time, "op", kOpNames, when.op, error) && jf::readIntegerMember(time, "ticks", when.ticks, error);
```
`readEvent` (cpp:122-144) calls it; `writeMissionEvents` writes `when/time` inline (cpp:214-219). Helpers available: `jf::readKeyList(object, member, std::vector<std::string>&, error)` (json_fields.hpp:190, optional, distinct keys), `jf::readArray`, `jf::readNameMember(obj, "op", kOpNames, ...)` (`kOpNames{"==", ">=", "<="}` cpp:19), `jf::readIntegerMember(..., min, max)`. The scenario `events` list uses the same reader (`readMissionEventList`, cpp:194), so scenarios get the new conditions free.
Extension: replace `TimeCondition when` by a flat pre-order node vector mirroring sim (kinds Time, Count{hand, houses keys, unit keys, op, n}, Outcome{hand, won/lost}, All, Any, `size`), recursive reader with depth/total-node cap `kMaxGoalNodes`-equivalent, recursive writer. Keys stay strings in `data` (data has no sim tables); `Count` needs at least one key.

**content: `toSimEvents` (src/content/src/original_map.cpp:371-406, decl src/content/include/kr/content/original_map.hpp:194-199).** Today it builds one Time node:
```
            event.when.push_back({.kind = sim::ConditionKind::Time, .op = static_cast<sim::CompareOp>(source.when.op),
                                  .value = source.when.ticks, .size = 1});
```
Called at src/content/src/world_assembly.cpp:484 `world.setMissionEvents(toSimEvents(map.events, map.groups, placed.groups))`, where `data` (`const SimData&`) is in scope (`data.houseTypes` data::HouseTypeTable, `data.unitDefinitions` sim::UnitDefinitions, `data.goalSets`; world_assembly.hpp:41-59). Extension: add parameters for key resolution (house key -> `data.houseTypes.types[i].key/id`, as goal_sets.cpp:26-33; unit keys `any_warrior`/`any_serf` -> type ids; see Open), build the mask bits (`kMaxGoalTypes` check like world_assembly.cpp:85-88, 94-95), convert nodes one to one, `static_cast<CompareOp>` for op is already valid. The scenario path reaches the same call (scenario_build.cpp:421 `imported.map->events = {.events = file.events}`), so scenario files with these conditions need no extra wiring. A mask/key that does not resolve: `setMissionEvents` returns false and `buildWorld` prints a warning and drops all events (world_assembly.cpp:484-486); better a load error like `checkEventGroups` (original_map.cpp:359) — decision below.

**asset_import: `tools/asset_import/src/event_script.cpp` and `campaign_script.cpp`.** Classification: `campaign_script.cpp:86-91` already claims every P10 line as `LineRole::Deferred`:
```
            if (startsWithAny(line, {"setupai(", ..., "ifnotbunitsattacked", "ifnotbmessageshowed",
                                     "if((states.", "bunitsattacked:=", "bmessageshowed:="}) || ...
                return LineRole::Deferred;
```
`importMissionEvents` (event_script.cpp:175-255) reads only `ontick` and returns early if there is none (:185-188), reads `Message` lines only inside `LineRole::Time` bodies, and has helpers `lower`, `parseNumber` (:27), `parseMessage` (:55, `actions.showmsg(H,'<$K>');`), `splitArguments` (:99). Procedures: `script.procedure("onunitafterdied")` gives `{first, last}` line indexes (campaign_script.cpp:137, struct in include/kr/asset_import/campaign_script.hpp). Compacted (spaceless) lines of TSK01.script:238-247 as `readCampaignScript` stores them (lower-cased on use):
```
procedureOnUnitAfterDied(aUnitType,aOwner,aX,aY:Integer);
begin
ifnotbMessageShowedthen
if((States.StatArmyCount(3)=0)and(States.StatArmyCount(4)=0))then
begin
Actions.ShowMsg(0,'<$0>');
bMessageShowed:=true;
end;
end;
```
Extension: a P10 reader (new function, called from `importMissionEvents` before/after the tick loop and not dependent on `ontick`) that matches exactly this frame in `onunitafterdied`: guard `ifnotb<flag>then`, condition `if(` terms joined by `and` of `states.statarmycount(P)=0` `)then`, body one `Actions.ShowMsg`, then `<flag>:=true;`; the flag name must equal the guard's; anything else in that procedure fails with file and line (the "unclaimed statement fails" rule). Emits `{when: all[count(P, any_warrior, ==, 0)...], do: [message]}`. Only `=`, `and`, `0` forms exist in TSK/TPR (survey below); reject others.

## 3. Survey: which TSK/TPR scripts use P10

Grep over all 34 scripts for `States.Stat*` and `procedure On(Unit|House|Player|Group|Warrior)`: `StatArmyCount` and `OnUnitAfterDied` occur only in TSK01.script:238-247 (other hits are `StatPlayerCount` loops, `StatHouseTypeCount` in difficulty.script under TESTMODE, and `OnHouseBuilt`). No TPR script uses P10. So E5a imports exactly one event, TSK01 script lines 241-246 (`<$0>` to hand 0), expected JSON (importer output, `writeMissionEvents` shape):
```
{"version":1,"events":[{"when":{"all":[{"count":{"hand":3,"units":["any_warrior"],"op":"==","n":0}},
 {"count":{"hand":4,"units":["any_warrior"],"op":"==","n":0}}]},"do":[{"message":{"hand":0,"text":0}}]}]}
```
Sim tree: `[All size 3, Count{hand 3, units=warrior mask, ==, 0}, Count{hand 4, ...}]`. TSK01's OnTick `GameTime()=18000` unitBlock (lines 253-257) stays Deferred (E8) and its P9 `OnUnitAttacked` (:222-236) is E5b; TSK01 `.events.json` therefore holds only the P10 event after E5a. Visible: TSK01 shows message 0 when the last warrior of hands 3 and 4 dies (the initial enemy armies). Existing events files in play: TSK04 (tick 10 message), TPR06/TPR07/TPR08/TSK02/TSK08/TSK19 walks and attacks (E4).

## 4. Tests and scenario vocabulary

- data: tests/data/mission_events_test.cpp (round trip `MissionEvents` through writer/reader, 2 cases; uses `{data::TimeOp::AtLeast, 100}` aggregate for `when`, so the type change touches lines 13-18 and 33-50 strings) . Registered at tests/CMakeLists.txt:75.
- asset_import: tests/asset_import/campaign_script_test.cpp (reads `.when.ticks` at :43, :70, :124; real-script cases skip without `KR_KAM_REMAKE_DIR`; TSK02 case at :108 shows the import + read-back pattern: `parseMissionEvents(writeMissionEvents(*result.events)) == *result.events`).
- content: tests/content/match_assembly_test.cpp:222-275 builds a `data::MissionEvents` with `.when = {.op = ..., .ticks = 10}` and writes it to an eventsDir (touched by the type change).
- Scenarios (auto-globbed by tests/CMakeLists.txt:258): tests/data/scenarios/event_message_timed.json (events + `expect` with `messageCount`, `message`, `during`), event_group_walk_timed.json, event_attack_house_fog.json. Goal scenarios (goal_default_fight_no_troops.json, goal_victory_target_destroyed.json) show how armies are expressed (`groups` of `militia`, `units`, `expect outcome`). Nothing kills units on a schedule: a death scenario needs two hostile warrior groups that fight (see feed_retarget_dead_warrior.json for a fight setup); a state-only scenario can use `count >= 1` / `== 0` at tick 1 instead.
- Critical tests E5a should pin (parser/importer transformation, not behaviour of sim):
  1. data: round trip of a nested `all[count, any[count, outcome]]` tree through writer and reader, and refusals (unknown condition key, two keys in one condition node, empty `all` list is allowed? decide, `is` not won/lost, hand above 15, op `~`, tree above the node cap).
  2. asset_import: TSK01-shaped synthetic script text imports to exactly the expected `all(count(3), count(4))` + `message(0, 0)` event; a variant with an `or`, `>`, a different flag name, or an extra statement is refused with `script line N:`; real TSK01 (skipped without `KR_KAM_REMAKE_DIR`) yields one event equal to the JSON above, and no other TSK/TPR script yields a non-time `when` (guards "only TSK01 uses P10").
  3. content: `toSimEvents` of the JSON gives the expected `ConditionNode` vector (All size 3, masks from any_warrior), pinned by one scenario `event_armies_dead_message.json`: two hands with one militia each, `all(count 3==0, count 4==0)`-style rule, expect no message while one lives and the message in the tick after the last dies (needs combat setup; fallback: units absent at start is NOT acceptable since it fires in tick 1).

## Open

1. Unit key resolution in content: `anyWarrior` (design note) vs `any_warrior` (goal_sets.json). Recommended `any_warrior` and `any_serf`, expanded through the unit table that goal_sets uses (`data::UnitTypeTable`); `SimData` holds `unitDefinitions` (sim) and `goalSets`, not a `UnitTypeTable`, so either pass `goalSets.find(4)->unitTypes`-style expansion (hacky) or add the kind lookup from `unitDefinitions` (check it exposes `kind`, `isWarrior` in src/sim/src/unit_kind.cpp:19 does). Decide in the slice; propose the second.
2. A `when` key that does not resolve: load error (recommended, as `checkEventGroups`) instead of silently dropping all events.
3. `data::MissionEvent::when` type change: flat pre-order vector (recommended, mirrors sim, no recursion in structs) breaks aggregate inits in 3 test files; or keep `TimeCondition when` plus an optional tree (less churn, two representations). Recommended: flat vector with a `makeTimeCondition(op, ticks)` helper.
4. Timing deviation (earlier than Remake's `OnUnitAfterDied` by the death animation, and a possible tick-1 fire if a hand starts with no warriors): within TSK/TPR it only matters for TSK01; worth a line in deviations.md if the owner wants it logged (player-visible by a few ticks only).

## Proposed split

- E5a-1 `data` + `tools/asset_import` (~130 production lines): node-vector `when`, reader/writer for the four conditions, P10 reader in `event_script.cpp`, tests 1 and 2, existing tests adapted.
- E5a-2 `content` (~70 lines): key and mask resolution in `toSimEvents`, load-error check, scenario `event_armies_dead_message.json` (test 3), TSK01 events visible. If the owner prefers one slice: ~200 lines, still under 300.
