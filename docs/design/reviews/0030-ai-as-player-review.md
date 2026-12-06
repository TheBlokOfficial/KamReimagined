# Review: ADR-0030 rewritten for AI as a player

Target: `docs/decisions/0030-enemy-ai.md` (uncommitted rewrite on `main` at 975770d), against deviation #10, the
command map [enemy-ai-recon/commands-map.md](../../recon/enemy-ai-recon/commands-map.md), [ai-no-build.md](../../research/kam-remake/ai-no-build.md),
the [mission matrix](../../research/kam-remake/mission-matrix/README.md) and the code. The owner's model (#10) is not
reopened; this review checks how the ADR realises it.

**Verdict: approve with fixes.** The model is realised soundly: module placement, the single command loop in `content`,
`AiSetup` in `data`, commands through the normal queue and log, the unhashed controller block and the replay without
the AI are the right choices. Six points must change in the ADR before S0: the `exploreAll` fog shortcut leaks the
whole map to allied humans and does not work in dynamic fog (F1), so it cannot wait for S7 (F2); the existing attack
event cannot drive S2 (F3); the controller reads events across the save boundary (F4); the scenario harness changes
are in no slice (F5); and a skipped save block loses the setup it must restart from (F6).

## Findings

**F1 (major) `exploreAll` is world fog shared with allies, and fails in dynamic fog.** `FogState::exploreAll`
(`src/sim/src/fog.cpp:269-283`) fills the explored planes from `exploredPlanes` (`fog.cpp:220-233`), which are the
hand's plane *and its receivers'*; fog sharing follows alliances (`content/world_assembly.hpp:107`). In TSK05, TSK06,
TSK07, TSK14, TSK20, TPR01, TPR02, TPR03 and TPR10 an AI hand is allied to the human (matrix README), so the human's
map would be fully revealed at mission start: a player-visible change Remake's `ignoreFog` does not make. In dynamic
fog `exploreAll` also does not answer the TODO: `knowsHouse` (`fog.cpp:156-172`) needs a lit vertex (`isVertexLit`
uses `isVisible`, which in dynamic mode reads viewer planes, `fog.cpp:138-153`) or a `seenHouses` record, and
`exploreAll` sets neither, so `AttackHouse` from an unseen AI hand is still rejected (`group_order.cpp:345-349`). In
classic fog (the default, `match_request.hpp:32`) the gates pass, because `isVisible` falls back to `isExplored`.
Fix: replace "`exploreAll` at mission start" with a per-hand knowledge flag in `FogState` (a saved, hashed bitmask, not
propagated to receivers, set by import on TSK/TPR AI hands) that `knowsHouse`, the new `knowsUnit` and the visibility
test of `orderGroupAttackUnit` (`group_order.cpp:259`) honour; leave `isVisible` used by combat detection
(`combat_detect.cpp:123-124`, `combat_fight.cpp:187`) untouched so the AI hand's units do not gain sight. Amend the
fog-of-war.md line accordingly.

**F2 (major) The fog fix cannot wait for S7.** S3 attacks come first, but before S7 the AI either finds no known
target through `PlayerView` (nothing beyond its explored area is known) or its `AttackHouse`/`AttackUnit` commands are
rejected at apply. 194 of 265 campaign attacks target houses (enemy-ai.md), so S3 would show nothing in most missions.
Fix: move the knowledge flag of F1 (~30 lines, `sim` fog and `content` import) into S3; S7 keeps attack waits for a
known target and events through fog. Delete the stale conditional at ADR lines 115-116: fog S6/S7 are in the code
(`fog.cpp:156`, `group_order.cpp:348`).

**F3 (major) `HandAttacked` names neither attacker nor victim.** `HandAttacked{owner, kind, tile}`
(`src/sim/include/kr/sim/world_event.hpp:247-253`) carries the victim's tile only and is also raised for the attacker's
hand (`combat_fight.cpp:244-250`). S2 needs the victim's group and the attacker (a shot names the victim's tile, so an
archer attacker is not found by scanning near it). The note's threat record holds "unit id" (enemy-ai.md:133). Fix: S2
uses the `UnitAttacked{victim, victimHand, attacker, attackerHand}` event of mission-events E5b (not yet in `src/sim`;
S2 adds it if E5b has not landed) and `HouseStruck` (already names the attacker); `PlayerView` defines which events a
hand gets (its own victims; the attacker id only if `knowsUnit` or per the S7 decision).

**F4 (major) Events are read across the save boundary.** The controller "folds the last tick's `HandAttacked` events"
on its next call, before the next tick. `World::m_events` is "never saved or hashed" (`world.hpp:1508`), so a save
taken between `tick()` and that call loses the threats, and the loaded run decides differently from the continuous
one: the scenario save/load check (`tests/content/scenario_files_test.cpp:140-163`) would fail on AI scenarios. Fix:
in the single loop, run the controllers right after `tick()` (fold events and issue commands; their commands wait in
the pending queue, which the world save holds, ADR-0024) and once before the first tick; write "Nothing is read from
an earlier tick's events" back into Cadence.

**F5 (major) The scenario harness changes are in no slice.** The ADR says "the headless run records the log with the
AI, and the replay check replays it without the AI", but `ScenarioRun::advance` (`content/src/scenario_run.cpp:48-53`)
records no log, the harness's replay check re-runs the file (`scenario_files_test.cpp:120-138`), and its save/load
checks save the world only (`saveToMemory`, `:91-103`, `:166-190`). Fix: S0 lists `tests/content/scenario_files_test.cpp`
and the testing helpers: the first run records the command log; the replay check replays start snapshot plus log with
no controllers; the two save/load checks save and restore the controller blocks with the world.

**F6 (major) A skipped save block loses the setup.** "Unknown kind or version is skipped and that controller starts
fresh from its setup", but the setup copy is inside that block, and the save holds only `mapName`
(`content/save_file.hpp:32-52`), so neither the setup nor the controller kind survives. Fix: per AI hand save two
parts: a stable assignment record `{hand, controller kind, AiSetup}` (versioned with the data struct, like other
container blocks) and an opaque `{kind, version, bytes}` state; only the state is skipped on mismatch. On a fresh
start at tick > 0, mark once-attacks (`TYPE 1`) whose delay has passed as fired, or the controller re-fires them at
once (repeating ones are unaffected).

**F7 (major) The `commands` expectation checks intent, not effect.** The log stores every queued command
(`save_file.hpp:63-66`); `apply` re-validates and may reject it (commands-map §1), so "at least one
`OrderGroupAttackHouse` by tick 600" passes even when every attack is rejected by the fog gate (F1/F2). Counts above
"at least one" depend on re-issue habits of the controller and break on harmless changes. Fix: allow only `atLeast`
and `none` (the latter useful: a `NO_BUILD` hand issues no `PlaceHousePlan`), and make S3 scenarios pair each with a
group expectation (order `AttackHouse` held, or the target house damaged).

**F8 (major) S0 and S1 exceed the slice size.** The contract allows ~300 lines in ~3-4 files of one subsystem. S0
touches `content`, `game`, `sim`, `ai` and, with F4-F6, the harness and the save container. S1 merges the old S1a
(~300) and S1b (~200) into ~300 while adding the match-setup set and scenario parse. Fix: S0a single loop (controllers
after `tick()`, F4) plus harness log/replay (F5), headless; S0b `ai` skeleton, `PlayerView`, save blocks (F6). S1a
import, `AiSetup`, controllers built, groups walk to positions (visible); S1b fill rule (re-sort, 1-man split-link,
formation), scenario `players[].ai.defence` and group expectations.

**F9 (minor) `PlayerView` misses reads the classic AI needs.** It lists point queries (`isVisible`, `knowsHouse`,
`knowsUnit`) but no fog-filtered enumeration of known enemy units, groups and houses, needed for threat scans and
targets 0-3; without it the AI would need the pools. It also lacks the alliance relation (TSK14 "ally AI must filter
by alliance", `DEFEND_ALLIES`), an event filter (F3) and a placement query for S10 (commands-map: none exists). Fix:
add `forEachKnownEnemyUnit/House`, `isEnemy(other)`, `isAlly(other)` to the `PlayerView` sentence; note the placement
query as an S10 addition. Strength of enemy groups (S5) should use type stats, not live hit points a human cannot see
(uncertain: check what Remake's UI shows of enemy condition).

**F10 (minor) The read boundary is not enforced.** `ai` links `sim`, whose public headers include `world.hpp`, so
nothing stops controller code taking a `World&`; the commands map's "deps enforce the boundary through CMake" is not
true. Fix: keep the old ADR's `tools/` check, now rejecting `kr/sim/world.hpp` includes under `src/ai/`, in S0b.

**F11 (minor) Stale and imprecise text.** Status line still says "to be revised ... the saved and hashed `AiState`
below" (only a brief changes status; the orchestrator should set it). The note enemy-ai.md "Where the AI runs",
"State, save and hash" and "Fog" sections now contradict the ADR; say they are superseded. `HandController::Ai` also
drives the AI passer-by attack (`passingByRange100`, enemy-ai.md:119), not only the order gate. S8a has no S8b (the
matrix calls it S8t). The overview amendment should let `tools/*` link `content` as well, if a headless runner comes.

**F12 (minor) S4 needs an importer change it does not name.** The importer skips non-store `ADD_WARE_TO_LAST` and
`ADD_WEAPON` (matrix open items, `mission_terrain.cpp:321-323` per the matrix), so no AI barracks holds weapons and S4
is not visible. Fix: name the import in S4's files (`content` mission terrain).

## Elements

| Element | Kind | Verdict | Note |
|---|---|---|---|
| `ai` module (core, data, sim), `game` depends on it | Internal | keep | below `game`, beside `content`; F10 |
| Single loop in `content`, controllers as injected source | Internal | keep | `content` owns the log and `ScenarioRun`; `sim` must not know the log, `game` is not linked by tests; order per F4 |
| `AiSetup` in `data` | Internal | keep | the only module below both `content` and `ai` |
| `PlayerView` as `sim` public header | Internal | keep, extend | F9 |
| Commands through queue, log, validation | Internal | keep | commands map finds no missing command |
| One-tick command delay | Observable | keep | accepted by #10 ("1-2 ticks") |
| Controller save block, unhashed | Internal | replace layout | F6 |
| Replay without the AI | Internal | keep | harness per F5 |
| Response on new threat, 27/108-tick cycles staggered | Observable | keep | threat source per F3, timing per F4 |
| Controller RNG, 10-draw pick, integer distance, slot order | Internal | keep | reproducible scenarios |
| `ignoreFog` as `exploreAll` | Observable | replace | F1, F2 |
| `NO_BUILD` split | Observable | keep | matches ai-no-build.md: only house, ware-flow and road planning stop; feeding the whole group |
| Host checkpoint | Internal | keep | same bytes as the state block |
| `commands` expectation | Internal | keep, narrow | F7 |
| Slice table | Internal | replace sizes | F8; order S1, S2, S3 fits the matrix (S3 unlocks most missions) |

Nothing Observable of the old ADR is lost: tactics T1-T6, cadence, retaliation timing, the 10-draw pick and Remake's
army supply all carry over. Pin with tests from the research: the 27/108-tick cycles and a once-attack firing at its
`COUNTER` tick (scenario with `commands atLeast` plus a group order expectation), and that a `NO_BUILD` hand issues no
`PlaceHousePlan` but does issue `SchoolEnqueue` (ai-no-build.md).

## Open

- Does Remake reveal fog for AI hands (it would change their units' target detection)? Not needed for F1's fix, which
  leaves combat sight alone; a researcher question if the owner wants the AI's units to see the map.
