# Mission script, unlock files and goal sets

Part of the content architecture ([README](../README.md)). Code: `src/data/` `mission_script.hpp/.cpp` (the `.dat`
reader), `mission_unlocks.hpp/.cpp` (the generated unlock file), `goal_sets.hpp` (the goal-condition sets); the import
tool `tools/asset_import`. Data: `assets_src/missions/goal_sets.json`. This file is about reading and generating them;
what a command means is in [mission-terrain.md](mission-terrain.md), [mission-units.md](mission-units.md) and
[mission-extras.md](mission-extras.md). Mission events and goals semantics belong to
[mission-events.md](../../../design/mission-events.md), [ADR-0031](../../../decisions/0031-mission-events.md) and
[ADR-0025](../../../decisions/0025-mission-goals.md); only their parsing is described here.

## The `.dat`

A script is text, `!COMMAND p1 p2 ...`, read by `readMission` / `parseMission` into a `MissionScript`: a list of
`MissionCommand` in file order (`name` without the `!`, up to `kMissionMaxParams` = 6 parameters, `text`) and the
`encoded` flag. The result is neutral: names and numbers, no game meaning; coordinates stay 0-based as in the file and
unknown commands are kept.

1. Decode. Original files are XOR-ed with `0xEF`. Like Remake, the reader has no header to test: when fewer than 20% of
   the bytes are tab, CR, LF, `0`..`9`, space or `!`, every byte is XOR-ed.
2. Normalise. Tab, CR and LF become spaces; a run of spaces, or of `!`, collapses to one character.
3. Tokenise. Text outside a command is skipped. A command name runs to the next space. A parameter ends at a space or a
   `!`, and a `!` ends the list; tokens after the sixth are dropped.
4. Parameters. A token is a decimal int32 with an optional sign, else `nullopt` (hex, which Remake's `TryStrToInt` would
   take, is not read; no mission uses it). When the first parameter is not a number its text is kept in `text`
   (the `SET_MAP` file name). `param(i)` gives `nullopt` for a missing or non-numeric one, so a command's consumer
   decides what an absent value means.

Errors: only `CannotReadFile` (missing, unreadable, over 16 MiB) and `EmptyFile` (Remake refuses empty missions).
A malformed command is not an error here; the interpreting code decides what to do with it.

## Unlock files

The asset import (`asset_import <kamDir> <dataDir> <mission>...`) reads a mission's `.script` and `.dat` and writes
`<dataDir>/unlocks/<campaign>/<mission>.unlock.json` (design: [house-unlock.md](../../../design/house-unlock.md),
[ADR-0026](../../../decisions/0026-house-unlock.md)). `parseMissionUnlocks` / `readMissionUnlocks` read it at load,
`writeMissionUnlocks` is its inverse.

- Layout: `{"version": 1, "hands": [{"hand", "blocked", "default", "granted", "rules": [{"when", "type", "mode"}]}]}`.
  House ids are the script ids of the `.dat`, so the file does not depend on our type numbering; the unused script id is
  excluded.
- Strict: an unknown key, a version other than `kMissionUnlocksVersion`, a house id that is out of range, the unused one,
  repeated or in none of the three lists, a rule mode other than `granted` / `default`, hands not ascending or repeated.
  The error carries file, line and column.
- At load `loadMapFile` looks for the file by the map's campaign folder and name. A missing file is normal, an
  unreadable one fails the load. For each hand in the file its start list replaces the locks the `.dat` set, and its
  rules are added; ids with no house type of ours are skipped.

Events are generated the same way into `<dataDir>/events/` by `asset_import --events` and read by `readMissionEvents`
(`mission_events.cpp`); their format and conditions are in mission-events.md and ADR-0031.

## Goal sets

`goal_sets.json` gives the Remake goal conditions 3, 4, 6, 7 and 8 their meaning as sets of houses and unit types:
`{"version": 1, "sets": [{"condition", "houses": [keys], "units": ["any_warrior" | "any_serf"]}]}`. `parseGoalSets`
resolves house keys through the house table and expands the `any_*` entries through the unit table (`expandUnitEntry`,
also used by the events' count condition). Strict: unknown key, repeated or unsupported condition, unknown house key or
`any` name, a house twice, sets not in ascending condition order, a wrong version, an empty set. `loadSimData` reads the
table at start-up into `SimData::goalSets` and `buildWorld` hands it to `setMissionGoals`
([world-assembly.md](../assembly/world-assembly.md)); semantics in ADR-0025. Conditions 1, 2 and 5 have no set.

## Invariants

- Decoding and tokenising are pure functions of the bytes; the same file gives the same commands.
- Command order is file order, and the interpreters rely on it (units and groups are merged back by command index).
- A written unlock file reads back equal (`writeMissionUnlocks` lists ids ascending per mode).
- Every real house id is in exactly one of `blocked`, `default`, `granted` per hand.

## Deviations from Remake

- Numbers: decimal only (see above). Remake reads hex via `TryStrToInt`.
- Remake detects the XOR by the same 20% rule; nothing else differs in decoding.
- Unlock rules are data generated at import; Remake runs the Lua script that sets them while the game plays.

## Gaps

- The reader keeps unknown commands and reports none; naming the commands the interpreters ignore is proposed, not
  built.
- A generated map has no `.dat` of ours: its script, goals, locks and events need an own mission format
  (proposed, not built; see the README checklist).
- `goal_sets.json` parsing has its own test but this file does not repeat the cases.

## Tests

`tests/data/mission_script_test.cpp`: XOR decoding, whitespace and `!` collapse, up to 6 parameters with text only as the
first, empty and missing files, every installed campaign mission parses (skipped without `KR_KAM_REMAKE_DIR`).
`tests/data/mission_unlocks_test.cpp`: write-read round trip and the refused files. `tests/data/goal_sets_test.cpp`: the
shipped file and refusals. `tests/content/mission_determinism_test.cpp` exercises generated unlock rules end to end.
`tests/content/match_assembly_test.cpp` covers the events-file load. No dedicated test of the unlock-file replacement of
the `.dat` locks in `loadMapFile` apart from those.
