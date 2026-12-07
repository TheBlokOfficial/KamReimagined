# AU audit, risk 2: determinism hazards (627dc3c..main; sim, ai, content, data)

Verdict: approve with fixes. Findings: 0 blocker, 1 major, 2 minor, 1 uncertain. Status: partial (budget), see
"Not covered" at the end.

## Mechanical search (all changed files of the scope)

Searched: `float`, `double`, `unordered_*`, `std::hash`, `rand(`, `random_device`, `chrono`, `time(`, `std::sort` /
`ranges::sort` / `nth_element` / `min_element`, `memcpy`, `reinterpret_cast`, `stof/stod/atof/strtod`, `locale`,
`directory_iterator`, `std::map/set` (with pointer keys), `std::less`, function-local `static`, `thread_local`,
`sqrt/pow/sin/cos`.

Hits and judgement:
- `float` only in `src/content/include/kr/content/save_file.hpp:29-31` (`SaveCamera`): presentation state in the save
  container, not in the world blob or hash. Fine. `SaveHeader::saveTime` is wall clock, header only. Fine.
- No `unordered_*`, `std::hash`, `rand`, `random_device`, `chrono` anywhere in the scope.
- Sorts: `group.hpp:114`, `world.cpp:257`, `world_check.cpp:430`, `plan.cpp:182-192`, `house_work.cpp:635`,
  `fog.cpp:215`, `fog.cpp:418` sort integers or full-value tuples (total order, ties identical). `plan.cpp:80` sorts by
  `PlanKey` only, whose keys are unique per (slot, tile) as the comment says. `world_fields.cpp:174-207` and
  `world.cpp:997` use `stable_sort`. `goal_sets.cpp:35/57`, `scenario_expect_table.cpp:663` sort integers. All fine.
- `directory_iterator` in `campaign_catalog.cpp:92` and `map_catalog.cpp:89`: both results sorted by name before use,
  and they feed menus only, not ids in the world. Fine.
- `std::map<std::string,...>` in scenario parsing (`scenario.hpp:31`, `scenario_parse_internal.hpp:219`) and
  `std::set<uint8_t>` in `scenario_build.cpp:136`: ordered by value, no pointer keys. Fine.
- No function-local mutable statics, no pointer-ordered containers, no `memcpy` into hashes.
- `combat_fight.cpp:70` mentions `sqrt(2)` in a comment only; integer arithmetic (`core::isqrt`) elsewhere.

AI (`src/ai`): per ADR-0030 the AI runs only at the authority, its commands are logged and replayed, it is not part of
the hashed state but must be reproducible. `classic_controller.cpp` iterates only through `PlayerView` (pool slot
order), breaks ties by list order / lowest hand / strict `<` (lines 100-133, 400-406), uses no RNG yet
(`PlayerView::aiRandom` derives from world seed + tick), no floats, no wall clock. Pointers to `Group` taken in
callbacks are only read while the world is not mutated (commands are queued). `startCommandLoop` is skipped after a
load (`game_session.cpp:70`), so a save never duplicates queued AI commands. Save/restore of the controller state is
complete for what it decides on (`m_started` is derived). Fine.

Sim new state: `FogState` (`fog.hpp`) keeps derived data (`m_viewers`, `m_viewerHands`, `m_feeders`, `m_viewChanged`,
stamp caches) out of save and hash; `m_viewChanged` is cleared at the start of `update` (`fog.cpp:365`) and consumed
in the same tick by `recheckPlans` (`world.cpp:993-994`), so a load between ticks loses nothing. Stamp caches are
pure functions of (radius) / (type, radius). `EventState` is saved and hashed in full; events run in file order.
`World::m_advancing` is set and cleared inside one unit update (`unit_walk.cpp:310`, `:369`). Fine.

## Findings

### [major] src/content/src/match_assembly.cpp:100-106 — the world depends on which hand is local

Defect: `assembleMatch` resets `map->aiSetups[*request.hand]` before `buildWorld`, so the local player's `--hand`
choice changes saved and hashed world state: `HandController` of that hand (`world_assembly.cpp`, the
`setHandController(..., Ai)` loop) and the fog `m_knowsAll` bitmask (`setFogKnowsAll`, hashed per ADR-0030 "Fog").
ADR-0030 "Which hands" says the match setup carries the set of human hands, and its rejected alternative
"Controllers chosen by the local hand → differ between peers" names exactly this.

Failure scenario (phase 8 lockstep): a mission with AI hands 1 and 2; peer A plays hand 1, peer B plays hand 2. A
builds hand 1 as Human (knowsAll off), B builds it as Ai (knowsAll on). The start-state hashes differ at tick 0; the
`OrderSource` of hand 1's group orders and every fog knowledge gate differ, so peers desync silently. Single-player
today is unaffected.

Suggested fix: replace `request.hand` as the source of truth with a set of human hands in `MatchRequest`
(`src/content/include/kr/content/match_request.hpp:25-26`: add e.g. `std::uint32_t humanHands` bitmask, the local
hand stays a separate presentation choice). In `match_assembly.cpp:100-105` reset `aiSetups[h]` for every bit of
`humanHands` instead of only `*request.hand`; single-player fills `humanHands = 1 << localHand`. `chooseLocalHand`
(`match_assembly.cpp:21-40`) then picks among those hands. Add a test that two requests with the same
`humanHands` but different local hands give the same `worldHash` (see missing tests).

### [minor] src/content/src/original_map.cpp:96-103 — mission events depend on the map's on-disk location

Defect: the events file is found from `absolute(mapPath).parent_path().parent_path().filename()` and a missing file
silently means "no events". The events are saved and hashed world state (`EventState`).

Failure scenario: two peers (or a host and a joiner) hold the same map under different folder layouts (a map copied
into a user maps folder); one finds `<eventsDir>/<campaign>/<map>.events.json`, the other does not; the event lists
differ from tick 0. Also not covered by `rulesFingerprint` (`save_file.cpp:30-49` lists no `events/` file).

Suggested fix: for multiplayer, ship the assembled start snapshot from the host (likely already the plan) or key the
events file by a map identity carried in the match setup rather than by the path; at least add the events file's
bytes to a per-match fingerprint that peers compare. Decide in the phase 8 design; no change needed for
single-player now.

### [minor] src/content/src/save_file.cpp:30-49 — rules fingerprint misses inputs that now feed the sim

Defect: `rulesFiles` claims to list every input of the rules, but `world_assembly.cpp` (added hunk around the
`units.houseSight` loop) now takes the marketplace's sight from the house look file (`look.look.sight`), and mission
start state reads `eventsDir` and `unlocksDir`; none of these files is in the list.

Failure scenario: a data update changes the market look sight; old saves still load as rule-compatible, and the
loaded world's fog sources (derived `houseSight`) differ from the saved run, so a resumed game or replay diverges
from its log (fog-gated orders accepted or rejected differently). For multiplayer, peers with different look files
pass the same fingerprint.

Suggested fix: add the market look file (the path `world_assembly.cpp` reads it from) to `rulesFiles` in
`save_file.cpp:32-49`; consider the unlocks and events directories (hash their sorted file list and contents) for
the per-match fingerprint. Verify the exact path in `world_assembly.cpp` first (not read in full: budget).

### [uncertain] src/sim/src/fog.cpp:191-218 — stamp cache returns references into growable vectors

`unitStamp`/`houseStamp` return a reference into `m_unitStamps` / `m_houseStamps`, which grow on a new radius or
type. The only caller (`fog.cpp:306-308`) uses one reference at a time and calls neither again inside the loop, so
there is no bug today. A future caller holding two stamps would read freed memory, whose content (and so the stamp)
would be address- and allocator-dependent. No action needed; a comment on the two functions would guard it.

## Missing critical tests

1. Start-state independence of the local hand: assemble the same mission with two different local hands and the
   same human set, compare `worldHash` at tick 0 (after the fix of the major finding). `tests/content/`.
2. AI reproducibility: run a scenario with a classic AI hand twice with the same seed and compare the command logs
   byte for byte; and save/load the controllers mid-run at a cycle tick (27-tick boundary) and compare the
   continued log with the uninterrupted one. ADR-0030 lists the replay and save/load checks; verify they cover a
   save exactly on a cycle tick and a save on a tick with a pending threat response.
3. Dynamic-fog determinism across save/load: a scenario in `FogMode::Dynamic` with houses being built and destroyed
   and plans rechecked, saved mid-run, compare state hashes after N ticks against the uninterrupted run (covers
   `m_viewChanged`, `m_seenTiles`, `rememberChangedTiles` journals).
4. Mission events across save/load: an event firing on `Attacked` in the tick right after a load.

## Not covered (budget)

Read in full or in the relevant parts: fog.hpp, fog.cpp 190-475, event_state.hpp/.cpp, player_view.cpp,
classic_controller.cpp 80-685, command_loop.cpp, controller_set.cpp, world.cpp 840-1000, world_fields.cpp 150-224,
plan.cpp 60-270, mission_ai.cpp 1-60, original_map.cpp 80-120, the match/world assembly diffs, the data parser diffs
for settings, movement and house types. Not read beyond the mechanical search: group_order.cpp, combat_fight.cpp,
projectile.cpp, barracks.cpp diffs; fog.cpp 1-190 and 475-849; data/src/mission_events.cpp, ai_setup.cpp,
ai_tactics.cpp, campaign_*.cpp, minimap_settings.cpp; content/src/scenario_*.cpp, mission_terrain.cpp,
save_file.cpp (except the fingerprint), condition_visit.hpp, goal.cpp. These had no hit in the mechanical search;
a follow-up reviewer should still read group_order.cpp and the rest of fog.cpp for tie-breaking in target choice.
