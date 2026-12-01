# Phase 4 risk audit 1/3: sim state saved, loaded and hashed

**Scope.** `git diff c667e43..main -- src/sim src/content tests` (95 files under `src/sim` and `src/content`). Read in
full: `src/sim/src/world_save.cpp`, `src/sim/src/command_visit.hpp`, `src/sim/src/goal.cpp`,
`src/content/src/save_file.cpp`, the diffs of `world.hpp`, `hand_stats.hpp`, `goal.hpp`, `unit.hpp`, `group.hpp`,
`world_save.hpp` and `tests/sim/world_save_test.cpp`, plus the save/load harness in
`tests/content/scenario_files_test.cpp` and `tests/content/mission_determinism_test.cpp`. Verdict: **approve with
fixes** (no blocker or major; three minor).

**State inventory.** Every World member added in the range is visited by `World::visitFields`, which one template
serves for save, load, hash and schema, so nothing is saved but unhashed or hashed but unsaved except the deliberate
chart exclusion below.

| State | Version | Save/load | Hash | Load check | Test |
|---|---|---|---|---|---|
| `m_pending` (command queue) | 76 | yes, insertion order | yes | alternative index, enum ranges | world_save_test "Queued commands…", scenario mid-tick save/load |
| `m_unlockRules` | 77 | yes | yes | known-type masks only | world_save_test "The unlock rules…" |
| `m_goals`, `m_outcomes` | 78 | yes | yes | `isValidGoal`, outcome range | world_save_test "Goals and hand outcomes…", goal_* scenarios |
| `HandStats` result counters | 79 | yes | yes | not recounted (grow-only, documented in `world_check.cpp:257`) | result_counters_* scenarios via harness |
| `waresProduced`, `m_chartPeriod`, `m_chartSampleCount`, `m_charts` | 80 | yes | newest sample only (documented, append-only) | count bound, period consistency | chart_sampling scenario (hash only), mission determinism byte check (slow, env-gated) |
| removed: group lanes, `departTick`, `pruneGrace`, `traded` | 73-75 | removed | removed | — | version fingerprints |

`World::idleWorkers` is derived from units and not stored; `BeastNoise` adds no House or Unit field; combat events
(`HandAttacked`) are output in `m_events`, never state. Old versions: `loadWorld` accepts only the current
`kWorldSaveVersion` and the container marks other world versions or rules fingerprints `Incompatible`
(`save_file.cpp:224-227`); every layout change in the range has its own bump and fingerprint
(`world_save_test.cpp` versions 73-80). The rules fingerprint lists every file `loadSimData` feeds the kept rules,
including `house_work.json`, `worker_steps.json` and `goal_sets.json` (`save_file.cpp:28-47`).

## Findings

**1. [minor] Older chart samples are neither hashed nor byte-checked by the fast suite.**
`src/sim/src/world_save.cpp:246` hashes only the newest sample by design. The scenario save/load harness
(`tests/content/scenario_files_test.cpp:141-161`) compares only state hashes, and the chart_sampling scenario's
expectations run only in the first run. A load defect that loses, reorders or zeroes an older sample (for example
a change to `visitChartSample` or the `charted` flag at `world_save.cpp:228-243`) would pass every quick test; the
only guard is the byte comparison in `tests/content/mission_determinism_test.cpp:189`, which is `[slow]` and skipped
without `KR_KAM_REMAKE_DIR`. Failure scenario: the player saves at minute 20, loads, and the results charts show a
wrong or flat history while the hash stays equal. Fix: in `scenario_files_test.cpp` after `loadFromMemory(saved,
resumed)` (line 143) add a failure when `saveToMemory(resumed.world) != saved` ("save/load: re-saved bytes differ"),
which covers every saved-but-unhashed byte for all scenarios; alternatively add a `world_save_test.cpp` case that
calls `setChartPeriod(1)`, inserts a house, ticks 3 times, round-trips and checks `saveWorld(loaded) == bytes` and
`loaded.handChart(0) == world.handChart(0)`. Needs a test: yes (this is the test).

**2. [minor] The chart load check assumes the period never changed after tick 1.**
`src/sim/src/world_save.cpp:223-224` rejects `m_chartSampleCount > m_tick / m_chartPeriod + 1`, but
`setChartPeriod` (`src/sim/include/kr/sim/world.hpp:210`) is public and accepts a change at any tick. Failure
scenario: a caller raises the period mid-run (e.g. 30 to 150 after 100 samples at tick 3000): the next save is
rejected by `loadWorld` as `InvalidValue` and shows as Corrupt. Today only `buildWorld`
(`src/content/src/world_assembly.cpp:457`) calls it, before the first tick, so it is latent. Fix: make
`setChartPeriod` a no-op once `m_chartSampleCount > 0` (or `m_tick > 0`) and say so in its comment at
`world.hpp:207-210`. Needs a test: no.

**3. [minor, uncertain] A loaded queued command's hand is not range-checked.**
`src/sim/src/command_visit.hpp:167` reads `issued.hand` as any u8, and `World::visitFields` (`world_save.cpp:489-503`)
takes it as is. This is safe only if every `apply(hand, …)` rejects `hand >= kMaxPlayers` other than `kNoHand`; the
two checked (`world_commands.cpp:189-195`, `256-261`) do, the rest were not verified within this slice's budget. If
one indexes a per-hand array first, a corrupt save reads out of bounds on the next tick. Fix: in
`world_save.cpp:496` after `visitIssuedCommand` add `ar.check(issued.hand < kMaxPlayers || issued.hand == kNoHand)`
(the save layout is unchanged, no version bump). Needs a test: a one-line case in `world_save_test.cpp` patching a
queued command's hand byte to 200 and expecting `InvalidValue`.

**Not covered.** Whether every `apply(hand, …)` guards the hand (finding 3), and the game-side state that a load
rebuilds (alert cooldowns, the outcome screen), which lies outside `sim`.
