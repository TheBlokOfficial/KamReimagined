# E5b mapping (ADR-0031 slice E5b)

Pinned to the tree at `09e3577` (main; E5a and S2 are in). Paths relative to the repo root, except the game install
(`D:\Gry\KaM Remake Beta r16397\Campaigns\...`). Excerpts verbatim. Not verified: nothing was built or run, the `.dat`
start groups of TSK01 (binary), and whether adding variant alternatives changes `worldSchemaFingerprint` (see Save).
`D:\Projekty\kam_remake_ref` was not needed: the S2 map and the install script settle every point.

## 1. Origin and spec

- docs/status.md:57 `| E5b | Zdarzenia | `on attacked` z wiązaniem napastnika, importer P9 (może iść równolegle z AI) | ~150 |`
- docs/decisions/0031-mission-events.md:30-32 "**Attack trigger.** A new output-only `UnitAttacked{victim, victimHand, attacker, attackerHand}` world event, emitted where Remake raises `OnUnitAttacked`; `on attacked{hand, by}` matches only it and binds the first match in event-list order. `HandAttacked` stays the alert."
- ADR :34-37 "Group actions are command templates applied at 15b through the step-11 apply function with `OrderSource::Mission`, exempt from the fog S7 gates, so units act from the next tick." ADR :27-28 "reading the event list as it stood when 15b began".
- docs/design/mission-events.md:44-51 (Internal; the response is Observable): "`on: attacked{hand, by}` matches only `UnitAttacked` events of this tick with that victim hand and attacker hand and binds the attacker; if several match in one tick, the first in event-list order is bound. ... `attacked` is the only `on` kind until a mission needs another."
- mission-events.md:62-64 "`attackUnit {target: "attacker"}` is stored as `{command template, targetFromOn}` and gets its target from the `on` binding. A target that no longer exists skips the action, as a scenario order is skipped."
- mission-events.md:87, :96, :98 vocabulary: `on: {attacked: {hand, by}}` (P9); `halt {group}` (P9); `attackUnit {group, target: "attacker"}` (P9). :182-183 JSON: `{ "on": { "attacked": { "hand": 4, "by": 0 } }, "do": [ { "halt": { "group": [88, 20] } }, { "attackUnit": { "group": [88, 20], "target": "attacker" } } ] }`
- mission-events.md:269-271 test row: "an `attacked` event fires on the victim side only, not on a reciprocal alert or house damage, and makes the group attack the attacker once and not again on a second attack".
- Remake (Observable): docs/research/kam-remake/campaign-scripts-difficulty.md:21 `P9 | event: first time a P4 unit is attacked by P0: halt and attack with 4 start groups (once) | yes | TSK01 | OnUnitAttacked, GroupOrderHalt, GroupOrderAttackUnit`. Script, `...\The Shattered Kingdom\TSK01\TSK01.script:222-236` (Internal frame, Observable effect):
```
procedure OnUnitAttacked(aUnitID, aAttackerID: Integer);
var g: Byte;
begin
	if not bUnitsAttacked then
		if ((States.UnitOwner(aUnitID) = 4) and (States.UnitOwner(aAttackerID) = 0)) then
		begin
			for g := 0 to Length(iGroup) -1 do
			begin
				Actions.GroupOrderHalt(iGroup[g]);
				Actions.GroupOrderAttackUnit(iGroup[g], aAttackerID);
			end;
			bUnitsAttacked := true;
		end;
end;
```
  `iGroup[0..3]` come from `States.GroupAt(55,71)`, `(51,62)`, `(58,63)`, `(46,73)` in OnMissionStart (script :205-208). Only TSK01 uses P9 (E5a survey: no other script defines `OnUnitAttacked`; re-grep before the slice, the survey covered `States.Stat*` and `procedure On*`). Remake raises the script event only for the primary notice, not the reciprocal one (s2-map.md:94). Differences from Remake: none visible; the owner check is the filter's `hand`/`by`, the once flag is `fired`.

## 2. Code the implementer changes or calls

### 2.1 sim: the event exists already (S2), no change there

src/sim/include/kr/sim/world_event.hpp:263-279 (read-only for E5b):
```
    struct UnitAttacked {
        EntityId<Unit> victim;
        EntityId<Unit> attacker;
        std::uint8_t victimHand = 0;
        std::uint8_t attackerHand = 0;
        bool victimWarrior = false;
        bool attackerWarrior = false;
        bool reciprocal = false;
```
Emitted at src/sim/src/combat_fight.cpp:248-263 (primary, then `.reciprocal = true` with roles swapped) and src/sim/src/projectile.cpp:249-254 (shot at a unit at launch, primary only). `m_events` is cleared at the start of `World::tick` (src/sim/src/world.cpp:968) and 15b runs at world.cpp:1034 `updateEvents();`, so `m_events` at 15b holds exactly this tick's events. E5b filters `!reciprocal`.

### 2.2 sim: `EventFilter`, actions, validity (src/sim/include/kr/sim/event_state.hpp)

```
    enum class EventFilterKind : std::uint8_t { None };                        // :28  -> add Attacked
    struct EventFilter { EventFilterKind kind = None; std::uint8_t hand = 0; std::uint8_t by = 0; ... };   // :29-35
    struct GroupAttackHouseAction { static constexpr std::string_view kSchemaName = "attackHouse";
        EntityId<Group> group; TilePos house; ... };                           // :58-64
    // Alternatives are only ever appended: the save stores the index.
    using EventAction = std::variant<MessageAction, GroupWalkAction, GroupAttackHouseAction>;   // :66-67
```
Add `GroupHaltAction{EntityId<Group> group}` (kSchemaName "halt") and `GroupAttackUnitAction{EntityId<Group> group}` ("attackUnit", target is the `on` binding) as alternatives 3 and 4; comment at :99-100 ("no filter yet") changes.

src/sim/src/event_state.cpp:84-94 (`isValidEvent`, to change: filter and the new actions):
```
        return event.on == EventFilter{} && !event.actions.empty() &&
               event.actions.size() <= kMaxEventActions &&
               isValidCondition(event.when, houseTypeCount, unitTypeCount) &&
               std::ranges::all_of(event.actions, [](const EventAction& action) { ...message->hand < kMaxPlayers
```
New rule: `on.kind` is None (then hand = by = 0, no attackUnit action) or Attacked with `hand`, `by` below `kMaxPlayers` and `hand != by`; an `attackUnit` action requires `on.kind == Attacked`. Save needs only the new action alternatives in `visitActionFields` (event_state.cpp:27-40, the `else` branch asserts GroupAttackHouseAction; add `halt` and `attackUnit` as `EntityId<Group>::visit(ar, action.group)`); the filter fields are already saved (event_state.cpp:63-65 `ar.value(event.on.kind); ar.value(event.on.hand); ar.value(event.on.by);`). `emplaceAction` and `visitAction` (:22-59) take new alternatives through `std::variant_size_v` with no change.

`World::updateEvents` today (event_state.cpp:163-196), the function to extend:
```
    void World::updateEvents() {
        for (MissionEvent& event : m_missionEvents.events) {
            if (event.fired || !conditionHolds(event.when, 0)) {
                continue;
            }
            event.fired = true;
            for (const EventAction& action : event.actions) {
                std::visit([this]<class Action>(const Action& alternative) { ... GroupWalkAction / GroupAttackHouseAction ...
                            static_cast<void>(orderGroupAttackHouse(alternative.group, houseAt(alternative.house), OrderSource::Mission));
```
Change: `const std::size_t seen = m_events.size();` before the loop (events appended by actions in 15b, `MissionMessage`, are not seen by later events); per event with `on.kind == Attacked` scan `m_events[0, seen)` for the first `UnitAttacked` with `!reciprocal`, `victimHand == on.hand`, `attackerHand == on.by`; no match: `continue` (not fired); match: bind `attacker = match.attacker`. The lambda gets the binding (capture). `GroupHaltAction` calls `orderGroupHalt(group)` (src/sim/src/group_order.cpp:219-230, takes no source); `GroupAttackUnitAction` calls `orderGroupAttackUnit(group, attacker, OrderSource::Mission)` (group_order.cpp:254-267: returns false for a dead group, dead or removed target, a target that is no enemy of the group's owner; the fog gate is skipped for Mission). Both skip silently, as the other actions. No new member of `World`, so `world.hpp` stays untouched (S3f edits it).

### 2.3 data: reader and writer (src/data/include/kr/data/mission_events.hpp, src/data/src/mission_events.cpp)

hpp:102-109 today:
```
    using EventAction = std::variant<MessageAction, WalkAction, AttackHouseAction>;
    struct MissionEvent {
        std::vector<EventCondition> when; // pre-order tree, never empty
        std::vector<EventAction> actions; // in script order, at least one
```
Add `struct HaltAction { EventTile group; }`, `struct AttackUnitAction { EventTile group; }` (JSON `"target": "attacker"` is required and checked, the only value), `struct EventAttacked { std::uint8_t hand = 0; std::uint8_t by = 0; }` and `std::optional<EventAttacked> on;` in `MissionEvent`; header comment :20-24 documents the layout (add `on`, `halt`, `attackUnit`).

cpp:217-244 `readAction` (checkKeys `{"message", "walk", "attackHouse"}`, the "exactly one of" text :222-224, dispatch by `find`) and cpp:246-268 `readEvent`:
```
            if (!jf::expectObject(value, "an event", error) || !jf::checkKeys(value, {"when", "do"}, error) ||
                !jf::requireMember(value, "when", when, error) || !readNode(when, event.when, error) ||
                !jf::requireMember(value, "do", actions, error) ||
```
Changes: keys `{"when", "on", "do"}`; `when` becomes optional (design :39 "A missing `when` means true"; empty vector in `data`); `on` read by `jf::checkKeys(on, {"attacked"})` then `attacked` object `{hand, by}` with `readHand`-style 0..15 (readHand cpp:25-27 is for key "hand"; add a "by" call of `jf::readIntegerMember(..., "by", ...)`); `readTileMember(body, "group", ...)` (cpp:162-177) for `halt`/`attackUnit`; refusal: `attackUnit` without `on`. Writer cpp:331-369 (`writeMissionEvents`): write `when` only if non-empty, then `on`, and the two actions through the `else if` chain at :343-359. `writeTile` cpp:179-184.

### 2.4 content: key and id resolution (src/content/src/original_map.cpp)

:355-364 `groupTileOf` (extend with `HaltAction`, `AttackUnitAction`, so `checkEventGroups` :368-378 refuses a tile that holds no group):
```
            if (const auto* walk = std::get_if<data::WalkAction>(&action)) { return walk->group; }
            if (const auto* attack = std::get_if<data::AttackHouseAction>(&action)) { return attack->group; }
            return std::nullopt;
```
:439-474 `toSimEvents`: `convertCondition(source.when, houses, units, event.when);` at :454 and the action chain :455-470 (`idAt(tile)` at :444). Changes: when `source.when` is empty push one `{.kind = Time, .op = AtLeast, .value = 0, .size = 1}` node (sim refuses an empty tree, goal.cpp:39 `count == 0` false); map `on` to `event.on = {sim::EventFilterKind::Attacked, hand, by}`; add `sim::GroupHaltAction{idAt(halt.group)}` and `sim::GroupAttackUnitAction{idAt(attack.group)}` (the final `else` branch currently does `std::get<data::AttackHouseAction>`, so it becomes an `else if`). The scenario path needs no wiring: scenario_build.cpp:421 `imported.map->events = {.events = file.events};` then `checkEventConditions` :422 and `checkEventGroups` :428, and the `events` key uses `readMissionEventList` (cpp:318-321). `applyEventsFile` (original_map.cpp:91-119) reads `data/events/<campaign>/<mission>.events.json` for campaign missions, no change.

### 2.5 asset_import: P9 reader (tools/asset_import/src/event_script.cpp)

Classification already claims every P9 line as Deferred (tools/asset_import/src/campaign_script.cpp:86-91: `"actions.grouporder"`, `"ifnotbunitsattacked"`, `"if((states."`, `"bunitsattacked:="` and `":=states.groupat("`), so nothing fails today. `importMissionEvents` (event_script.cpp:265-352) reads the P10 procedure (:275-281), then returns early without `ontick` (:282-285), then builds `GroupTiles variables` from every `name[k]:=states.groupat(X,Y);` (:286-297, keys are lower-case `igroup[0]` ...). Compacted lines of the procedure as `readCampaignScript` stores them (declarations and `var` lines are Frame, kept in `lines`):
```
procedureOnUnitAttacked(aUnitID,aAttackerID:Integer);
varg:Byte;
begin
ifnotbUnitsAttackedthen
if((States.UnitOwner(aUnitID)=4)and(States.UnitOwner(aAttackerID)=0))then
begin
forg:=0toLength(iGroup)-1do
begin
Actions.GroupOrderHalt(iGroup[g]);
Actions.GroupOrderAttackUnit(iGroup[g],aAttackerID);
end;
bUnitsAttacked:=true;
end;
end;
```
(Exact compaction of `var g: Byte;` and the `for` line: verify with `compact` at campaign_script.cpp before writing the matcher; the P10 matcher `importArmiesDead` event_script.cpp:153-202 is the pattern: `lower`, `frame(k, expected)` lines, flag taken from the guard and checked against `flag + ":=true;"`, `procedure.last` check, failure through `badLine`/`reason` into `fail(...)`.) Existing helpers to reuse: `parseNumber` :27, `splitArguments` :99, `parseGroup` :208 (variables), `lower` :19.

New function `importFirstAttack(script, procedure, variables, events, badLine, reason)`: match exactly the frame above (guard `ifnotb<flag>then`; condition `if((states.unitowner(<param1>)=V)and(states.unitowner(<param2>)=A))then` with V, A in 0..15 and the two parameters the procedure's own names in order; loop variable name read from the `for` line with bound `length(<arr>)-1`; body halt then attackunit of `<arr>[<loopvar>]` with the second argument the attacker parameter; `<flag>:=true;`); the groups are every `<arr>[k]` of `variables` in index order (k = 0 .. n-1 contiguous, else fail). Emits
`{"on":{"attacked":{"hand":4,"by":0}},"do":[{"halt":{"group":[54,70]}},{"attackUnit":{"group":[54,70],"target":"attacker"}}, ...]}` for the four groups in order (halt then attackUnit per group, as the script; tiles 0-based: 55,71 becomes [54,70]; 51,62 [50,61]; 58,63 [57,62]; 46,73 [45,72]); eight actions, within kMaxEventActions 16. The call goes before the `tick == nullptr` return, so the `variables` collection (:286-297) moves above it (a small refactor: the P10 call stays first).

### 2.6 scenario vocabulary (tests/data/scenarios, src/content)

Nothing to add to the parser: the `events` key goes through the shared reader, and the expectations used exist (src/content/src/scenario_expect_table.cpp:1205 `messageCount`; `during`, `group`/`alive`/`inside`/`orderDone` as in tests/data/scenarios/event_group_walk_timed.json:32-34). A scenario order starts the fight, as tests/data/scenarios/event_armies_dead_message.json:49-51 does: `"orders": [ { "tick": 80, "group": "foe", "attackUnit": "near" } ]`. The group ids are scenario ids in `groups` (`at`, `count`, `columns`, `facing`, `condition`); `events` name groups by member tile (event_group_walk_timed.json:29). Expectation for "group is attacking": `inside` over time on the responder's move (sword fighters cross the map), as in the walk scenario; no new expect kind is needed.

## 3. Save version

World save is v88 (src/sim/include/kr/sim/world_save.hpp:20 `kWorldSaveVersion = 88`, history table tests/sim/world_save_test.cpp:379-380 `SaveVersion{88, 0x8226'7357'BEFF'B0EFULL}, // Group hungerTimer (B-039a)`; the fingerprint test is at :1418). S3f (branch) takes v89. E5b adds only alternatives 3 and 4 to a variant that is saved as an index plus fields and a new `EventFilterKind` value in a field already saved; the saved byte layout of every existing save stays valid. Inference, to be measured by the slice: `worldSchemaFingerprint(schemaWorld())` is computed from the schema archive over a world whose event list is probably empty, so it probably does not change, and the version does not move (the rule is world_save.hpp:18-19, "Bumped whenever the layout World::visit writes changes (worldSchemaFingerprint() differs)"). If the fingerprint test fails, bump to the next free number after S3f's merge (v90 when S3f merged first, else v89 and S3f renumbers) and add the history row. Either way the conflict with S3f is only the two lines in world_save.hpp:20 and world_save_test.cpp:380-381 (see Parallel).

## 4. Critical tests (CLAUDE.md: determinism, save/load, parsers, data transformations; ADR-0017)

1. Scenario `tests/data/scenarios/event_first_attack_response.json` (auto-globbed by tests/CMakeLists.txt:258; the scenario common checks cover the replay hash and mid-run save and load, which pins determinism and the event state through a save, no extra C++). Setup after event_armies_dead_message.json: hands 0 and 1; hand 1 holds `victim` (militia) in a fight started by hand 0's `foe` through `orders` at tick 80, plus `responder` (a distant militia group of hand 1) and `bystander`. Event `{on:{attacked:{hand:1,by:0}}, do:[halt responder, attackUnit responder]}`; no `when`. Expect: `responder` stays on its tile during [0, 85]; it has left the tile by a later tick and reaches the fight (an `inside` box around the fight); a message action in a second event with `when` Time >= 0 is not needed. Second case in the same file or a second scenario: a hand-2 unit attacked by hand 0 (and the reciprocal alert on hand 0's own unit: hand 0 victim, by 1 is not the filter) does not trigger it. A repeat attack does not re-order (once): needs a way to see a second order; pin with `fired` expect if the vocabulary has it (design :265 names `{"at": t, "event": "<id>", "fired": true}`; grep scenario_expect_table.cpp for `"fired"` in the slice; if absent, pin once-only through the unit test in 4.3).
2. data (tests/data/mission_events_test.cpp, 2 cases today): round trip of an event with `on` and no `when`, `halt` and `attackUnit`; refusals: `attackUnit` without `on`, `target` other than `"attacker"`, `on` with an unknown kind or a hand above 15, `on` with two keys.
3. sim (tests/sim, one case, Catch2): a world built by hand is exactly what ADR-0017 forbids for behaviour, so only the data-level cases: `EventState::isValid` refuses `attackUnit` with `on.kind == None`, `on.hand >= kMaxPlayers`; save and load of an event with `on = Attacked` and the two new actions returns equal state (the world_save_test pattern with `schemaWorld()`).
4. asset_import (tests/asset_import/campaign_script_test.cpp, which reads `.when.ticks` at :43, :70, :124 as `.when[0].value` after E5a, check): a TSK01-shaped synthetic script text (the 13 lines of 2.5 plus four `iGroup[k]:=States.GroupAt(...)` lines in OnMissionStart) imports to exactly the expected event; variants refused with `script line N:`: a different flag name, `or`, `<>`, an extra statement, non-contiguous `iGroup` indexes, the attacker passed as a different variable; real TSK01 (skipped without `KR_KAM_REMAKE_DIR`) yields two events (P10 and P9), P9 equal to the JSON of 2.5, and no other TSK/TPR script gives an event with `on` (guards "only TSK01 uses P9").
5. content: a `toSimEvents` result with `on` and an empty `when` gives `[Time >= 0]` and `EventFilterKind::Attacked` (one case in tests/content/match_assembly_test.cpp:222-275 style, or covered by scenario 1; prefer the scenario, per CLAUDE.md "not tested: step-by-step repeats").

Not tested: the order of the halt and attack result beyond the scenario, constants.

## 5. Size

Read beyond the excerpts (lines the implementer must read): event_state.cpp rest ~60 (the visit and `isValid`), mission_events.cpp reader rest and `jf::` helpers ~110, original_map.cpp around :91-119 and :368-378 ~60, event_script.cpp whole file ~190 (only :1-114 and :208-352 read twice), campaign_script.cpp `compact` and `LineRole` ~40, tests (mission_events_test.cpp ~60, campaign_script_test.cpp ~130 around the P10 cases, the two scenarios ~110, world_save_test.cpp history ~40). Total about 750 as one slice (over the ~700 rule), split below.

Write: sim ~55 (filter kind, two actions, validity, save visit, `updateEvents` binding), data ~75, content ~35, importer ~95 (matcher ~75, refactor ~20), tests ~110 C++ plus ~75 JSON. About 270 production, 185 tests: 455 as one slice (over ~350), so split.

| Part | Scope | Read | Write |
|---|---|---|---|
| E5b-1 | sim (`Attacked` filter, `halt`, `attackUnit`, binding), data (`on`, optional `when`, two actions), content (`toSimEvents`, `groupTileOf`), scenario `event_first_attack_response.json`, data and sim tests | ~330 | ~190 (165 production + 70 JSON counted in; ~120 production, ~70 tests) |
| E5b-2 | asset_import P9 matcher and `variables` refactor, importer tests (synthetic and real TSK01), TSK01 events file shows the response | ~260 | ~150 (~95 production, ~55 tests) |

E5b-2 depends on E5b-1 (it emits `on`, `halt`, `attackUnit` of `data`). Visible result only after both: TSK01 enemy right-hand army reacts to the first attack from hand 0. Models: E5b-1 `opus` (sim and save), E5b-2 `sonnet`.

## 6. Parallel with S3f and S3

- Shared with S3f (src map `docs/recon/s3f-fog-recon/mapping.md`): `src/sim/include/kr/sim/world_save.hpp` (v89) and `tests/sim/world_save_test.cpp` (history row, fingerprint): E5b touches them only if the fingerprint changes; otherwise nothing shared. `src/sim/src/group_order.cpp` and `world.hpp`: S3f edits, E5b only calls `orderGroupAttackUnit` / `orderGroupHalt` (an S3f change of the `m_fog.knowsUnit` gate must keep the `OrderSource::Mission` exemption, group_order.cpp:259) and adds no member to `world.hpp`.
- S3 (attacks): touches `ai` and the command path; E5b reads `UnitAttacked` and does not edit `world_event.hpp`, `combat_fight.cpp`, `projectile.cpp` (S2 landed them). If S3 changes the emission points of `UnitAttacked` or the `reciprocal` flag, E5b's scenario would move with it.
- No file forbids a parallel run; the only expected conflict is the version lines above, resolved at the later merge.

## Open design questions

1. `when` absent on the P9 event. Remake: no state condition. Recommended: `when` optional in the file (design :39), `content` fills `Time >= 0`; no sim change. Alternative: importer writes `time >= 0` explicitly (no reader change, uglier file).
2. Several matches in one tick: bind the first non-reciprocal in event-list order (design :48-49, as Remake's first call). Recommended: as the design.
3. Bound attacker dies or hand `by` loses it before 15b: skip `attackUnit` silently (design :63); `halt` still runs. Matches Remake's ignoring a failed order.
4. `by`/`hand` equal or allied hands: `isEnemy` already skips the attack in `orderGroupAttackUnit`; validity requires `hand != by` only. Recommended: as stated.
5. Fingerprint: does it change (3)? Decided by running the fingerprint test in E5b-1; recommended no bump if it passes.
6. Timing note for deviations.md (owner reads it): E5b fires at 15b of the tick of the first strike, the response applies from the next tick; Remake calls the script inside the strike. No visible difference beyond one tick. Recommended: no entry.
