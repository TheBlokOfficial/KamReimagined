# Risk audit 1/3: simulation state completeness and determinism

Scope: `git diff 35e12fc3..main` over `src/sim src/ai src/content src/data`, plus `src/host`, `src/net`,
`src/server` and the save path in `src/game` (GameSession, Shell). Render, menu, UI not audited. Read-only;
no test was run, so pass/fail of the `[kam][slow]` cases below is not verified here.

Verdict: approve with fixes. Findings: 0 blocker, 2 major, 3 minor.

## Check 1: sim state saved, loaded, hashed

- No sim state struct changed since the marker: `unit.hpp`, `group.hpp`, `house.hpp` and the field list of
  `World` are not in the diff. `world_save.cpp` changed only by formatting (4635b639); `kWorldSaveVersion`
  stays 91 (`src/sim/include/kr/sim/world_save.hpp:20`).
- New members are derived, not state: `PassabilityCache::m_cropField`
  (`src/sim/include/kr/sim/walk_connect.hpp:113`), refilled from `m_fields` in `World::rebuildCaches()`
  (`src/sim/src/world.cpp:156-162`), which the load runs (`src/sim/src/world_save.cpp:537`). Every write to
  `m_fields` also updates it: insert `src/sim/src/world_fields.cpp:127`, erase `src/sim/src/build_dig.cpp:93`
  and `src/sim/src/build_field.cpp:253`.
- Changed meaning of saved fields: `MemberOrder::houseAttackTick` is now 0 until the first march
  (`src/sim/src/group_order.cpp:665`, `src/sim/src/house_attack.cpp:43-46`); `Group::offenders` cleared by
  player orders (`src/sim/src/group_order.cpp:477-484`). Both fields were already saved and hashed. See m3.
- Old saves: `assets_src/units/movement.json`, `combat.json`, `units.json` and `houses.json` changed, so
  `rulesFingerprint` changes and older saves load as Incompatible. Container version 6 -> 7
  (`src/content/include/kr/content/save_file.hpp:25`) matches the new notice layout (`save_file.cpp:25, 167-175,
  229-240`; 29 bytes per notice is correct). The bumps are consistent.
- Host-side state (TurnScheduler, Host) is documented as "not sim state". It is correct at D = 1. See M1.

## Check 2: determinism hazards in the diff

- No `float`/`double`, unordered containers, `std::hash`, wall clock or non-sim RNG in sim, ai, data, host or
  net additions. The only `double` is `src/content/src/map_preview.cpp:376-400` (menu preview image, not state).
- `assignMembersToSlots` (`src/sim/src/formation_assignment.cpp:81-203`): integers only; both sorts use a total
  key that ends in the index (`:100-107`), so `std::sort` does not depend on the standard library.
- Turn order: `Host::seal` sends to peers in registration order (`src/host/src/host.cpp:89`); the sim sorts
  the queue by hand with a stable sort (`src/sim/src/world.cpp:1003`). No address dependence found.
- Lobby start: `applyLobby` adds alliances in the order of `request.slots` (`src/content/src/match_assembly.cpp:105-118`).
  That order is the shared `MatchStart`, so it is deterministic. The local hand only sets colours on the lobby
  path (`:237-244`).

## Check 3: long determinism run with a mid-game save and load

- Exists: `tests/content/mission_determinism_test.cpp:583` "a campaign mission with AI, events and unlocks runs
  alike across the game's save and load". It runs TSK08 for 12000 ticks with dynamic fog. It saves at tick 6000
  with commands queued and again at the first AI attack, goes through the save container write and read, resumes
  both saves and compares the hash every kHashEvery ticks, the command log, the world bytes and the controller
  parts. It also replays the start snapshot plus the log. `:254` covers classic fog. Both cases skip unless
  `KR_KAM_REMAKE_DIR` is set and the packs are built (`:585`), so the full check passes them only on a machine
  that has both. Not run in this audit.
- Gap: that test drives the controllers through `host::controllerSource`, not through `Host`/`TurnScheduler`
  (`:426-450`). The game's real path (GameSession: `Host::runControllers` -> scheduler -> `seal` -> bundle ->
  `enqueue`, `sealForSave`, `restoreHistory` with `TurnScheduler(1, tick + 1)`) is tested only up to the save
  bytes (`tests/content/controller_host_test.cpp:85-119`, which never loads and resumes) and on small scenarios.
- Soak (`src/server/src/soak.cpp:103-188`, `tests/server/soak_test.cpp:105-125`): it runs TSK08 for 3000 ticks
  through Host at D = 1, with classic fog only, twice in one process, and compares the log lines. It does
  **not** save or load. Missing:
  (a) a mid-run `saveWorld` + `savedControllers()` and a resume through `loadWorld` +
  `restoreControllers` + `TurnScheduler(1, tick + 1)`, whose hash lines must equal the uninterrupted run's from
  the save tick on;
  (b) a `--dynamic-fog` case;
  (c) a check across processes (the CLI allows it by diffing logs, but no test or script runs two processes);
  (d) a save taken during a pause (`sealNow`) and at tick 0 (the autosave point, see M2).
  See M1 and the fix in m1.

## Findings

[major] M1 `src/game/src/game_session.cpp:157-179,220-225`; `src/host/include/kr/host/turn_scheduler.hpp:34-37`
— defect: a save keeps only the world queue. Turns already sealed for later keys are not saved, and a load
restarts the scheduler at `TurnScheduler(1, tickCount() + 1)` with D forced back to 1. `deliverTurns` enqueues
every bundle it receives at once ("At D = 1 ... every turn that arrives here is due now", `:170`). The contract
on `TurnScheduler` ("a save seals turn tickCount() first, so the loaded queue already holds it") holds only at
D = 1. Failure scenario: phase 8 runs at D = 3. `deliverTurns` puts turns tick+1 and tick+2 into the world now,
so they run a tick or two early, and peers that apply them at their key desync. A save at tick T leaves out
turns T+1..T+2; after a load, the scheduler starts at T+1 and those commands are lost. Today it is latent
because every caller uses D = 1, but it is exactly the foundation lockstep and replays build on.
Fix (one implementer):
(1) in `GameSession`, hold received bundles in a `std::map<key, commands>` and in `preTick` enqueue only the
entry whose key equals `tickCount()`;
(2) in `SaveFile`, add a section with the held sealed turns (key + commands through the command codec) and
`m_scheduler.delay()`, bump `kSaveContainerVersion` to 8, and restore both in `restoreHistory` as
`TurnScheduler(delay, lastSealedKey + 1)`;
(3) add a host test: D = 3, save mid-run, resume, and require the same log and hash as the uninterrupted run.

[major] M2 `src/sim/src/world_fields.cpp:125-131`, `src/sim/src/world.cpp:1021-1029`,
`src/content/src/original_map.cpp:563-567`; `World::m_tickDirty` is not state (`world.hpp:1540-1541`) —
defect: writes made between ticks reach the passability cache only at the end of tick 1, through `m_tickDirty`.
`m_tickDirty` is neither saved nor rebuilt. With 6730a9e8 this covers every mission field: `insertMissionField`
-> `setField` sets `m_cropField`, but the tile's flags are recomputed only when tick 1 ends. Wine objects through
`setTreeObject` (`src/sim/src/tree_growth.cpp:158-163`) had the same pattern before the marker. A load runs a
full `rebuild` with the crops. Failure scenario: the tick-0 autosave (`src/game/src/match_screen.cpp:169-170`)
or any replay from `m_startSnapshot` (`game_session.cpp:46`) starts tick 1 with the crop tiles closed to
wolves and crabs. The live match starts tick 1 with them open. An animal whose route or step in tick 1 crosses
a field then moves differently, and the hashes diverge from tick 1 on. Whether TSK08 triggers this is not
verified: the start-snapshot replay check (`mission_determinism_test.cpp:655`) passes only if no tick-1 query
touches a field tile.
Fix: add `World::finishSetup()`. If `m_tickDirty` is not empty, it runs the same
`m_passability.update(... dirty rect grown by 1 ...)` as `world.cpp:1021-1028` and resets `m_tickDirty`. Call it
at the end of `content::buildWorld` (`src/content/src/world_assembly.cpp`), and in scenario build after
`placeFields` (`src/content/src/scenario_build.cpp:467`). Add a scenario or mission test: take a tick-0
snapshot of a map with a field next to a wolf, load it, and compare hashes for 50 ticks against the live run.

[minor] m1 `src/server/src/soak.cpp:180-183`, `tests/server/soak_test.cpp:105-125` — gap: the soak never saves
or loads, so the Host path with a load (`restoreHistory`, `Host::setControllers` with `newMatch = false`,
`restoreControllers`) has no long-run test. That is the path GameSession takes. Failure scenario: a regression
in `TurnScheduler(1, tick + 1)` or in the controller restore after a load passes every test. Fix: add
`SoakOptions::saveAt` (`--save-at <tick>`). At that tick, run `host.sealNow`, then `saveWorld` and
`host.savedControllers()`, rebuild a second world, Host and observer from those bytes, and run it to `ticks`.
Log its hash lines with a `resumed` tag. In `soak_test.cpp` add a `[slow]` case with `saveAt = 1500` and
dynamic fog on that requires the resumed hash lines to equal the first run's from 1500 on.

[minor] m2 `src/net/include/kr/net/message.hpp:153-163` — gap for phase 8: `MatchStart` carries only `mapKey`
and the seed, and no message type carries a state hash. Peers with a different map file, data pack or build
assemble different worlds, and nothing notices. Failure scenario: a guest with an edited `.dat` desyncs from
tick 1 with no report. Fix (phase 8 brief): add the `rulesFingerprint`, a hash of the `.map`/`.dat` bytes and
the build version to `MatchStart`, and a `StateHash{tick, hash}` message appended to the `Message` variant. The
host compares the hashes every N ticks, using `World::hashState` as the soak does.

[minor] m3 `src/sim/src/group_order.cpp:665`, `src/sim/src/house_attack.cpp:43-46,92` — the saved
`houseAttackTick` changed meaning: it was the order tick and is now 0 until the first march. `kWorldSaveVersion`
was not bumped. Old saves are rejected only because data files changed in the same window (rules fingerprint).
`save_file.hpp:135-136` states that code-only rule changes are covered by the version alone. Failure scenario:
a later change of a saved field's meaning without a data change loads old saves silently with the wrong
meaning. Fix: bump `kWorldSaveVersion` to 92 in `world_save.hpp:20` and keep the rule "a saved field's meaning
changes -> version bump" with the version history comment there.

## Unaudited scope

Render, menu, UI, `src/game` beyond the save and turn path, `src/data/src/pack_file.cpp` and the other parsers
(risk 2), and the behavioural correctness of the sim rule changes (formation claim, doorway wait, stone dig,
school fill). They were checked only for state and determinism.
