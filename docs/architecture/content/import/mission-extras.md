# Mission extras: goals, alliances, locks, clear-ups, colours, events, AI setups

Part of the content architecture ([README](../README.md)). Code: the same pass as [mission-terrain.md](mission-terrain.md)
(`mission_terrain.cpp`), `original_map.cpp` (`loadMapFile`, `applyUnlockFile`, `applyEventsFile`, event conversion,
`populateWorld`), `mission_ai.cpp` (`readAiSetups`). What these things mean at runtime is owned elsewhere (goals
[ADR-0025](../../../decisions/0025-mission-goals.md), events [ADR-0031](../../../decisions/0031-mission-events.md),
locks [ADR-0026](../../../decisions/0026-house-unlock.md), fog [fog-of-war.md](../../../design/fog-of-war.md), AI
[ADR-0030](../../../decisions/0030-enemy-ai.md)); this file is the import: which command or file becomes which value.

## Commands that need a current hand

All are dropped while no `SET_CURR_PLAYER` has been seen; entries are kept in command order in `OriginalMap`.

| Command | Value | Rule |
|---|---|---|
| `ADD_GOAL`, `ADD_LOST_GOAL` c status msg target | `MissionGoal` (Victory / Survive, condition, target hand) | A target outside the hands is dropped silently. A condition other than 3, 4, 6, 7, 8 (`isSupportedGoalCondition`, `goal_sets.json`) is dropped with a warning. The status is ignored. A message id drops an `ADD_GOAL` but keeps an `ADD_LOST_GOAL`, as Remake does. |
| `SET_ALLIANCE p v` | `MissionAlliance` (one side of the relation) | Ally for `v == 1`, any other or missing `v` is Enemy; `p` equal to the current hand or out of range is ignored. A later entry wins. |
| `CLEAR_UP x y r` | `MissionClearUp` | `x == 255` explores the whole map whatever `y` and `r` are, checked before the map filter. Otherwise the centre must be on the vertex grid, else the command is dropped. Radius default 0. |
| `BLOCK_HOUSE id`, `RELEASE_HOUSE id`, `RELEASE_ALL_HOUSES` | `MissionHouseLock` (Blocked or Granted, or `all`) | The id is a script id; one out of range or without a type is ignored. A later entry wins. |
| `SET_MAP_COLOR i` | player colour = entry `i & 0xFF` of `pal0.bbm` | Without a palette (`rules.palette` null) a warning and no change. |
| `SET_RGB_COLOR v` | player colour from `$BBGGRR` | Alpha is not kept. |

Colours start from `player_colors.json` (`rules.playerColors`) and the last colour command of a hand wins. Goals in
the map are only the file's: the default goals of a played map are added later by `assembleMatch` and `buildWorld`
(`DefaultGoals`, see [world-assembly.md](../assembly/world-assembly.md)); `OriginalMap::defaultGoals` is `None` after
import. A goal's target is checked against enabled hands when the goal is resolved into `sim::Goal`, not here.

## Order of use in `populateWorld`

Alliances, then locks (`releaseAllHouses` or `setHouseLock`), then unlock rules (before the houses, because completing a
house fires them), then houses, fields, units and groups, then group orders ([mission-units.md](mission-units.md)).
Goals, clear-ups and events are not inserted here: `buildWorld` reads them from `OriginalMap`.

## Unlock file

`loadMapFile` looks for `<unlocksDir>/<campaign folder>/<map name>.unlock.json`; the campaign folder is the map folder's
parent. Missing is the common case; unreadable is a load error (`readMissionUnlocks`, see
[mission-script.md](mission-script.md)). For each hand in the file its start state replaces every lock the `.dat` gave
that hand, and its rules (`when` completed, set `type` to a mode) become `MissionUnlockRule`. Script ids with no type are
dropped; the unused id is skipped. A hand not in the file keeps the `.dat`'s locks.

## Events file

`<eventsDir>/<campaign folder>/<map name>.events.json` the same way (`readMissionEvents`). It is checked at load; the
failure is an error naming the file:
- `checkEventConditions`: every house key resolves to a house type, every unit key (`any_warrior`, `any_serf`, unit
  names) to unit types below `sim::kMaxGoalTypes`. Without unit definitions a condition naming a unit fails here.
- `checkEventGroups`: every group tile in an action is a member tile of some imported group. A tile with no group is a
  load error, because the events were made from the same mission.

`toSimEvents` turns the file into `sim::MissionEvent` once the world exists: the `when` tree node for node with keys as
type masks (an empty `when` becomes `time >= 0`), the `on` filter, and each action. A group tile becomes the id of the
first group with a member on it (`groupAt`, as Remake's `GroupAt`); an empty id where nothing was inserted, which `World`
skips. Event semantics: [mission-events.md](../../../design/mission-events.md).

## AI setups

`readAiSetups(commands, terrain)` is a second pass over the script, separate from the terrain pass, and fills
`OriginalMap::aiSetups` (one optional `data::AiSetup` per hand). Only hands named by `SET_AI_PLAYER` keep their entry
(a parameter outside the hands means the current hand); the settings of other hands are dropped. It reads start
position, `SET_AI_CHARACTER` (troop params, equip rates, `MAX_SOLDIER`; other fields are not read yet), army type, no-build,
defence positions and attacks. Attack fields go to one pending record for the whole script, as in Remake: `COPY_AI_ATTACK`
stores it without reset, `SET_CURR_PLAYER` does not reset it either, `CLEAR_AI_ATTACK` does. A tile off the map or a
value Remake would read out of range skips the command. `buildWorld` makes those hands `HandController::Ai`; how the
AI acts is [enemy-ai.md](../../../design/enemy-ai.md).

## Invariants

- No random numbers and no clock; every list is in file order.
- A missing optional file (unlocks, events) is no error; a present but unreadable or inconsistent one is.
- The import stores facts only; a decision (is this goal live, is that target enabled) is made when `World` is built.

## Deviations from Remake

[#48](../../../design/deviations.md#d48): scripts are data, the events come from a declarative file instead of
PascalScript. [#58](../../../design/deviations.md#d58) concerns when goals are checked (every tick), not the import.

## Gaps

- `loadMapFile` accepts only the campaign layout (`<folder>/<map>.unlock.json` beside the map's parent folder name);
  other maps have no unlock or events file.
- `SET_AI_CHARACTER` fields the classic AI does not use yet are ignored.
- Goal conditions 1, 2, 5 are not supported (they speak of things that do not exist, ADR-0025).
- An own map format would carry goals, locks and events in one file: proposed, not built.

## Tests

`tests/content/original_map_test.cpp`: `SET_CURR_PLAYER` out of range, `SET_ALLIANCE`, `CLEAR_UP` (disc, whole map, off the
map), goals kept and dropped, house lock commands. `tests/content/mission_houses_test.cpp`: colours.
`tests/content/match_assembly_test.cpp`: events file read, a unit key without unit definitions failing the load, goals.
`tests/content/mission_ai_test.cpp`: `SET_AI_PLAYER` hands, army type, no-build, equip rates, attack records and carry-over,
positions on the edge. `tests/content/mission_fog_alliance_test.cpp`: alliance-driven reveals.
`tests/content/mission_determinism_test.cpp`: a campaign mission with AI, events and unlocks across save and load. No
dedicated test of `applyUnlockFile` or `checkEventGroups`.
