# E2 handover (ADR-0031 slice E2, partial)

Branch `feat/events-e2`. Read together with `e2-map.md` (excerpts and decisions). The build is NOT green yet: the code
below is written but never compiled, and `World` does not declare what `event_state.cpp` defines.

## Done (uncompiled)

- `src/sim/include/kr/sim/goal.hpp`, `src/sim/src/goal.cpp`: validator split into
  `isValidCondition(span<const ConditionNode>, houseTypeCount, unitTypeCount)`; `isValidGoal` = kind check + it.
- `src/sim/src/condition_visit.hpp` (new): `visitConditionNodes(ar, nodes)`, shared by goals and events;
  `world_save.cpp` `visitGoal` now calls it (layout unchanged).
- `src/sim/include/kr/sim/world_event.hpp`: `MissionMessage{hand, text}` appended to `WorldEvent`.
- `src/sim/include/kr/sim/event_state.hpp` (new): `kMaxMissionEvents` 255, `kMaxEventActions` 16, `EventFilter`
  (kind `None` only, plus saved `hand`, `by` for E5b), `MessageAction` with `kSchemaName`, `EventAction` variant,
  `MissionEvent{when, on, actions, fired}`, `MessageLogEntry{tick, text}`, `EventState{events, logs}` with
  `isValid(houseTypes, unitTypes, tick)` and `visit`; free `isValidEvent`.
- `src/sim/src/event_state.cpp` (new): visit (marker "events", u8 action index like `visitIssuedCommand`, four
  explicit instantiations), `isValid` (log per hand <= message actions of fired events to it, ticks ascending,
  last <= tick), and the World members `updateEvents()`, `setMissionEvents(std::vector<MissionEvent>)`,
  `messageLog(hand)`. They use the member name `m_missionEvents`.
- `src/sim/src/world.cpp`: `updateEvents();` called right after `updateGoals();` in `tick()`.

## Remaining

1. `src/sim/CMakeLists.txt`: add `src/event_state.cpp` to SOURCES (sorted).
2. `world.hpp`: `#include <kr/sim/event_state.hpp>`; public, next to `setGoals` (:199): `bool setMissionEvents(...)`
   (false and no change for an invalid list; clears the logs) and `std::span<const MessageLogEntry>
   messageLog(std::uint8_t hand) const noexcept` (empty for hand >= kMaxPlayers); private next to `updateGoals`
   (:1008): `void updateEvents();`; member after `m_outcomes` (:1495): `EventState m_missionEvents;`.
3. `world_save.cpp` `visitFields`: after the goals loop (before `Terrain::visit`): `EventState::visit(ar,
   self.m_missionEvents);` then `if constexpr (Ar::kLoading) { ar.check(self.m_missionEvents.isValid(houseTypeCount,
   unitTypeCount, self.m_tick)); }`, return if `!ar.ok()`. In `worldSchemaFingerprint`, per `EventAction`
   alternative: `archive.marker(Alternative::kSchemaName)` then visit an `EventState` holding one event with one
   node, that alternative and one log entry (pattern of `visitAlternative`, :56-66).
4. `world_save.hpp:20` `kWorldSaveVersion` 85 -> 86; append `SaveVersion{86, <new>}` to `kSaveVersions` in
   `tests/sim/world_save_test.cpp:369` (the failing test prints the new fingerprint).
5. `content`: `eventsDir` after `unlocksDir` in `MissionTerrainRules` (original_map.hpp:224) and `ImportData`
   (world_assembly.hpp:83, set `dataDir / "events"` at world_assembly.cpp:433, pass in `makeMissionRules`
   :447-458); `OriginalMap::events` (`std::vector<sim::MissionEvent>`); in `loadMapFile` after `applyUnlockFile`
   read `<eventsDir>/<campaign>/<stem>.events.json` with `data::readMissionEvents` (missing = none, error = load
   error) and convert: `TimeCondition{op, ticks}` -> one `ConditionNode{kind Time, op (Equal/AtLeast/AtMost map 1:1),
   value ticks, size 1}`, `data::MessageAction` -> `sim::MessageAction`. In `buildWorld` (world_assembly.cpp
   ~471) call `world.setMissionEvents(map.events)` after `setMissionGoals`; fail on false.
6. Scenario: root key `"events"` (scenario_parse.cpp:149) parsed with `data::parseMissionEvents` on
   `{"version":1,"events":<array>}` (or a shared element reader), converted as in 5 into `OriginalMap::events` before
   `buildWorld` (scenario_build.cpp ~385). Expect: `message` (and cheap `messageCount`) rows, subject `kHand`, fields
   in `ScenarioHandExpect` (scenario_file.hpp:498-516), checks over `World::messageLog(hand)`.
7. Tests: scenario `tests/data/scenarios/<name>.json` with an event `time >= 10` messaging hand 0, expectations
   `{"at": 9, "hand": 0, "messageCount": 0}` and `{"at": 10, "hand": 0, "message": K}` (R0b,
   mission-script-timing.md:19-25: GameTime N is our tick N; `>= 10` fires in tick 10); a `[sim][save]` case in
   world_save_test.cpp: save at a tick with one fired and one pending event, load, equal hash and equal logs after
   both run on; a load rejecting a log longer than the fired messages (patch the count with `replaceOnce`) if cheap.
8. Format, `tools/check.ps1 -BuildDir build/events-e1`, quick suite green, commit.
