# AU risk 4: long determinism run and open review fixes

Audit range: `627dc3c` (phase 4 audit marker) to `main` `9ff44dc0`. Read-only review; nothing under review changed.

Verdict: **request changes** (a long run exists and passes, but since the marker it covers no AI controller, no
mission events, no unlock rules, no dynamic fog and not the game's own save path; a multiplayer lockstep phase needs
those in the run). Findings: 0 blocker, 3 major, 3 minor.

## (a) Long determinism run

### What exists

`tests/content/mission_determinism_test.cpp:240-294`, case "a real mission runs alike twice and across a mid-run save
and load", tags `[game][determinism][mission][kam][slow]`, ctest name `content.a real mission runs alike twice and
across a mid-run save and load`.

- Mission: Remake install `Campaigns/The Shattered Kingdom/TSK04/TSK04.map`, seed `20240229`, loaded with
  `loadMapFile` + `buildWorld` (`:59-70`), default `FogMode::Classic` (`src/content/include/kr/content/world_assembly.hpp:113`).
- 9000 ticks (15 in-game minutes), hash every 50 ticks, save at 4500 (`:34-36`).
- Scripted human commands through `World::enqueue` (`:73-197`): 6 house plans with roads, every group walks out and
  back, a split (1500/1800) and a link (6000), store accept/delivery mode, ware distribution, closed-for-worker, and four
  commands queued exactly at the save tick so the pending queue is in the save.
- Run A vs run B (same seed and script): all 180 hashes equal (`:271-279`).
- Run C: A's `sim::saveWorld` bytes at 4500 loaded into a fresh mission world, hash equal, re-save byte-equal, run to
  9000, every hash after 4500 equal and final save bytes equal (`:281-293`).
- Hash = the save visit (`src/sim/src/world_save.cpp:551-557`), so fog (`:456-459`), mission events and message logs
  (`:276`), goals, charts and hand controllers are hashed whenever present.

Run once: `tools/check.ps1 -Full -Filter "real mission runs alike"` -> **pass** (1/1, 6.82 s; ran, not skipped).

### What it covers since the marker

| System | Active in the run? | Why |
|---|---|---|
| Economy (production, delivery, construction) | yes | mission town + plans; `houses().size()` grows (`:262`) |
| Group orders, split, link, halt | yes | script |
| Command queue across save | yes | `:188-195`, `:257`, `:285` |
| Fog, classic | yes | `buildWorld` -> `startFog(Classic)` (`world_assembly.cpp:497`), hashed and saved |
| Fog, dynamic | **no** | only `assembleMatch` with `request.dynamicFog` sets it (`match_assembly.cpp:106-107`) |
| AI hands' fog flag (`setFogKnowsAll`) | probably (unverified) | set for hands with an `AiSetup` (`world_assembly.cpp:500-504`); TSK04 goals target hands 1, 2 (`match_assembly_test.cpp:202-222`), whether they are `SET_AI_PLAYER` was not checked |
| Classic AI controllers | **no** | the loop is `world.tick()` only (`mission_determinism_test.cpp:210-222`); no `controllerSource`, no `saveControllers`/`restoreControllers` |
| Mission events (ADR-0031) | **no** | `scenarioData()` uses `KR_ASSETS_DIR` = `assets_src` (`tests/CMakeLists.txt:249`), so `eventsDir` = `assets_src/events` (`world_assembly.cpp:441`), which does not exist; the generated files are in `build/debug/src/app/data/events/` (TSK04 has one: a tick-10 message) |
| Unlock rules (ADR-0026, campaign) | **no** | same cause, `assets_src/unlocks` does not exist |
| Default goals / fight mode | **no** | set only in `assembleMatch` (`match_assembly.cpp:86-98`) |
| Combat | unlikely | groups walk 4 tiles out and back; nothing asserts a fight happened |
| Game save path (`SaveFile`, `writeSave`/`loadSave` into `makeRulesWorld`) | **no** | the test uses `sim::saveWorld` and loads into a mission-built world (`:282-283`); the game loads into `makeRulesWorld` (`src/content/include/kr/content/save_file.hpp:162-164`) |
| Minimap | n/a | not sim state (no `minimap` in `src/sim`); presentation only |
| Campaign progress | n/a for determinism | outside the world; session field `campaignId/campaignMission` round-trip is in `save_file_test.cpp` |

Other tests touch the missing parts only briefly: `controller_save_test.cpp:90-130` (a fake controller on
`build_road_work`, 100 ticks, save at 40, compares the command log tail and the hash), `match_assembly_test.cpp:138-188`
(real `ClassicController` on TSK19, 54 ticks, two runs equal, controller state round-trip without a world save),
`world_save_test.cpp` (events, fog flag, goals round-trip on small worlds), `fog_test.cpp` (fog round-trip on small
worlds), `save_file_test.cpp:"A start snapshot and the command log replay to the same world"`. None runs the AI over
minutes, across a save, on a real mission.

### Findings

**[major] tests/content/mission_determinism_test.cpp:210-222 — the long run has no AI controller.** Since the marker the
classic AI (`src/ai/src/classic_controller.cpp`, 685 lines), its unhashed state and its save parts were added. Failure
scenario: a controller field missing from `saveState()` (or an iteration order in it) makes a loaded game issue
different AI orders minutes later; the world hash at the save tick still matches, so no current test fails, and in
lockstep the peers that loaded diverge. Fix: see "Test to write" below (controllers via `controllerSource`, saved with
`saveControllers`, restored with `restoreControllers(..., ai::classicControllerFactory(data->sim.aiTactics))`, and the
command log compared after the save tick, as `controller_save_test.cpp:124-129` does).

**[major] tests/content/mission_determinism_test.cpp:59-70 (with tests/content/scenario_support.hpp:38-40) — mission
events and unlock rules never load in tests.** `eventsDir`/`unlocksDir` point at `assets_src/{events,unlocks}`, which
do not exist; the importer writes them into the build tree. Failure scenario: an event's fired flag, a group action or
a `randomCondition` draw (E7a, paused) diverges after load; no long run sees it because no event is ever loaded.
Fix: add a compile definition for the content tests with the generated data dir (the dir `src/app/CMakeLists.txt`
writes `data/events` and `data/unlocks` into; make `kr_content_tests` depend on that import target) and in the new test
set `rules.eventsDir`/`rules.unlocksDir` from it, `REQUIRE(!map.events.events.empty())` so a missing file fails rather
than silently passing.

**[major] tests/content/mission_determinism_test.cpp:282-293 — the load does not take the game's path.** The game
reads a `SaveFile` and loads its world into `makeRulesWorld` (`save_file.hpp:156-164`), with controllers from the
container. Failure scenario: state that `buildWorld` sets but the save omits (any new field set at assembly) survives
this test because run C starts from a mission-built world, yet a loaded game lacks it. Fix: in the new test write and
read through `kr::content::writeSave`/`loadSave` (temp file, fingerprint from `rulesFingerprint`) and continue from
`LoadSaveResult::world` and `save->controllers`.

**[minor] mission_determinism_test.cpp — dynamic fog not in any long run.** Dynamic fog is a match option
(`match_assembly.cpp:106-107`); its viewer planes are rebuilt on load (`fog_test.cpp` "Fog survives a save and load").
Fix: run the new test once per fog mode (a `GENERATE(FogMode::Classic, FogMode::Dynamic)`), or only Dynamic if time
is tight, since classic is already covered.

**[minor] mission_determinism_test.cpp:261-269 — no check that combat or an event actually happened.** Fix: in the new
test assert at least one `UnitDied`/hit world event or a fired mission event and at least N AI-issued commands in the
log after the save tick, so a mission that stays quiet does not pass vacuously.

### Test to write (extend with a second TEST_CASE in the same file, `[slow]`)

- Mission: TSK19 (AI hands with defence positions, verified to issue AI walks in 54 ticks,
  `match_assembly_test.cpp:138-188`; has an events file) built through `assembleMatch` with `MatchRequest{mapPath,
  seed = 20240229}` and the generated `eventsDir`/`unlocksDir`. Before fixing the choice, measure that an AI attack or
  a fight happens before the end tick; if not, TSK02 or TSK08 (events with walks and attacks, E4) or TPR06-08.
- Loop: the game's loop, `startCommandLoop` then `runCommandTick` with `controllers = controllerSource(makeControllers(
  setup.aiSetups, data->sim.aiTactics))` and `log = &commandLog` (`src/content/src/command_loop.cpp:6-26`), plus the
  existing script for hand 0.
- Ticks: 12000 (20 in-game minutes), hash every 50; save at 6000, taken between two `runCommandTick` calls (after the
  controllers ran, ADR-0030 review F4), with commands queued at the save tick.
- Runs: A (uninterrupted), B (same seed, from scratch), C (A's `SaveFile` at 6000 via `writeSave`/`loadSave`, controllers
  restored with `restoreControllers`, resumed with `runCommandTick`, no `startCommandLoop`).
- Compare: B == A on every hash; C == A on every hash after 6000; C's command log entries from 6000 == A's (the
  controller state is outside the hash); final `saveWorld` bytes and `saveControllers` output equal; replay of A's start
  snapshot plus command log without controllers (`scenario_support.hpp` replay helper) gives A's final hash.
- Liveness asserts: houses grew, at least one AI-issued command after the save, at least one fired mission event, and
  (if measured) one fight.
- Budget: the current test takes 6.8 s for 3 x 9000 ticks on TSK04; expect ~15-25 s with AI on a bigger mission.

## (b) Open review fixes

Sources: `docs/backlog.md`, `docs/recon/**`, `docs/design/reviews/*` (the three design reviews). No `docs/recon` file
uses an "open finding" marker; items below are from leftovers named as review/audit output or handovers.

| Id | Origin | Open item | Determinism/save risk |
|---|---|---|---|
| B-040 | phase 4 risk audit (s139) | pending-command view replays in insertion order while `World::tick` stable-sorts by hand, and uses pre-tick `m_tick` for `SetDeliveryMode` | no (display only); but relevant for lockstep UI: the predicted state can differ from the applied one |
| B-040 | same | a match saved after it was decided does not reopen its results screen on load | low (save: presentation state lost, sim state fine) |
| B-040 | same | `house_work.json`/`worker_steps.json` step counts unbounded; `beastNoises` keys unchecked | low (parser hardening; a huge step count could stall a tick but is not a desync) |
| B-034 | review S9, S22 | step-aside and tree planting treat every lock as blocked; `group_march.cpp` checks only `House` | no (behaviour fidelity, deterministic either way) |
| B-058 | fog review S10 | no scenario pins a house plan on grey ground following remembered heights | no (test gap, fog behaviour) |
| B-061 | session 160 save work | no layout test for `kSaveContainerVersion` (`save_file.hpp:25`, now 6), unlike the world fingerprint test | **yes (save)**: a container change without a bump loads old saves as corrupt or misread |
| F-164 handover | `docs/recon/f164-occupancy-recon/fix-handover.md` | fix e62ffddb is in `main`; the logistics-pass scenario (leaveHouse from the pass outside the unit's update) is still to do; the file says to delete it once done | low: `m_advancing` is per-tick scratch, not saved or hashed; an uncovered occupancy path, not a desync |
| ADR-0030 review F1-F12 | `docs/design/reviews/0030-ai-as-player-review.md` | applied in code where checked: F4 (controllers after `tick()`, `command_loop.cpp:19-25`), F6 (assignment + state parts, `save_file.hpp:88-113`), F1/F2 (knowledge flag, `world_assembly.cpp:500-504`, `world_save_test.cpp` fog flag case), F10 (`ai.boundary.no_world_include`). F12 (importer of non-store wares) is tied to paused S4c (B-065) | F4/F6 were save risks, now closed; F5 (harness saves controllers with the world) only partly: `controller_save_test.cpp` does it with a fake controller, `scenario_files_test.cpp` save/load checks were not verified for controllers |
| mission-events review F10, F11 | `docs/design/reviews/mission-events-review.md:111-120` | `randomCondition` subject domains and the save shape for `unitBlock` land with E7a/E8, paused (B-065; E7a WIP on `feat/events-e7a-random-condition`, unbuilt) | **yes when resumed**: an RNG draw and a save-shape change; the long run with events above must exist before E7a merges |
| enemy-ai-review F1-F14 | `docs/design/reviews/enemy-ai-review.md` | superseded by the ADR-0030 rewrite and its review | none |

Not verified (budget): whether each mission-events review F1-F9 is reflected in ADR-0031 and code; whether
`scenario_files_test.cpp` save/load checks carry controller parts (ADR-0030 review F5).

## Unaudited scope of this report

Only risk 4. Not checked: per-field save/hash completeness, hashed-container and float hazards, parsers (other AU
risks).

## Long-run test result

Branch `test/au-long-run`. New case in `tests/content/mission_determinism_test.cpp`: "a campaign mission with AI,
events and unlocks runs alike across the game's save and load", tags `[game][determinism][mission][ai][save][kam][slow]`.
Result: **pass**, no divergence found; 48.2 s in Debug (`tools/check.ps1 -BuildDir build/au -Full -Filter "mission.*runs alike"`,
existing TSK04 case 7.6 s alongside). Skips without `KR_KAM_REMAKE_DIR`, like the TSK04 case.

What it runs:

- Mission **TSK08**, not TSK19: TSK19 has an events file but no unlock file (not in `KR_UNLOCK_MISSIONS`); TSK08 has
  both (events: message at tick 10, two groups `attackHouse` at 4290), 3 AI hands with attack lines. Seed `20240229`.
- Data loaded the way the game loads it, from the game's data dir: new compile definition
  `KR_GAME_DATA_DIR="$<TARGET_FILE_DIR:kam_reimagined>/data"` on `kr_content_tests` and
  `add_dependencies(kr_content_tests kam_reimagined_data)` (`tests/CMakeLists.txt`), so `loadSimData`/`loadImportData`/
  `rulesFingerprint` read the copied data plus the generated `events/` and `unlocks/`. No machine path in the test.
- `assembleMatch` with `dynamicFog = true` (the menu default). Classic is the TSK04 case; running both modes took
  86.5 s, so only dynamic stayed (both passed when run).
- Game loop: start snapshot, `startCommandLoop`, then `runCommandTick` with `controllerSource(makeControllers(...))` and
  the command log, 12000 ticks, hash every 50. Hand 0 script: every hand-0 group attacks the nearest AI group's leader
  (from tick 500, staggered), plus 3 commands queued at tick 6000 so they are pending in the save.
- Two saves in run A, both taken between ticks after the controllers ran, built as `Shell::currentSave` builds a
  `SaveFile` (header, session, start snapshot, command log, world, `saveControllers`), written with `writeSave`, read
  with `loadSave` (world into `makeRulesWorld`), controllers via `restoreControllers(classicControllerFactory)`, log
  taken over, no start pass: (1) fixed tick 6000; (2) **combat save at tick 5145**, the first tick from 1000 on whose
  `lastEvents()` hold a `UnitAttacked` with an AI victim hand (coordinator's addition: controller state and the unsaved
  event between ticks).
- Checks: run A twice (A vs B) all 240 hashes and the full command log equal; each resumed run: loaded world re-saves
  byte-equal, its hash equals A's at the save (queue included), controller parts round-trip, every hash after the save
  equal, command log from the save tick equal (AI commands explicitly; > 0 AI-hand commands after the save), full log
  equal, final `saveWorld` bytes and final `saveControllers` equal; replay of A's start snapshot plus log with no
  controller reaches A's final hash.
- Liveness (dynamic fog): 1 mission message fired, 698 `UnitAttacked` on AI hands, 92 `UnitDied`, houses 104 -> 103.

First run failed once on a test error (A's hash at 6000 was taken before the save-tick commands were queued); fixed in
the test by hashing at the save itself. No sim defect found.

Not covered: unlock rules are loaded but nothing asserts a lock acted; no randomCondition events (E7a paused); combat
save tick is not a multiple of 50, so between 5145 and 5150 only the save-point hash is compared.
