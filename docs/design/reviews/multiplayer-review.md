# Review: multiplayer.md (phases 7 and 8)

Design review of [multiplayer.md](../multiplayer.md) (uncommitted, on main `a739466c`). Part 1 checks every claim the
note makes about our code, data, modules and maps. Part 2 lists findings, most severe first, each with a fix. Remake
claims were checked against our research notes ([match-lobby.md](../../research/kam-remake/match-lobby.md),
[match-end.md](../../research/kam-remake/match-end.md), [match-network.md](../../research/kam-remake/match-network.md),
[simulation.md](../../research/kam-remake/simulation.md)); the reference code was not opened.

**Verdict: request changes.** The architecture is sound: one host, intents stamped by the host, bundles that equal the
replay log, AI only at the host. But ten major holes need fixing in the note before slices are cut. Claims: 57
confirmed, 8 wrong or wrong in part, 3 unverifiable. Findings: 0 blocker, 10 major, 13 minor.

## 1. Fact table

C = confirmed, W = wrong or wrong in part, U = unverifiable.

| # | Claim (note line) | V | Evidence |
|---|---|---|---|
| 1 | Command is a variant of 34 plain structs (:17) | C | `src/sim/include/kr/sim/command.hpp:268-275`, 34 alternatives counted |
| 2 | Codec rejects malformed input (:17-18) | C | `src/sim/include/kr/sim/command_codec.hpp:19-22` |
| 3 | Pending queue stable-sorted by hand, applied after units and houses (:18-20) | C | `src/sim/src/world.cpp:993-1015`; the sort key is the hand alone, so "arrival order" matters only within one hand |
| 4 | RNG stateless Philox keyed by seed and tick (:20) | C | `src/core/include/kr/core/random.hpp:30-62` |
| 5 | No float, double, unordered_*, threads or clock in sim and ai (:21-22) | C | grep of `src/sim`, `src/ai` for `float\|double\|unordered_\|std::thread\|chrono`: no hits |
| 6 | Hash = full save visit, FNV-1a 64, includes the queue (:22-23) | C | `src/sim/src/world_save.cpp:510-526`, `:561-564`; `src/core/include/kr/core/state_hasher.hpp:22` |
| 7 | Replay = start snapshot + command log exists (:23-24) | C | `src/content/src/save_file.cpp:369-389`, `src/content/include/kr/content/command_loop.hpp:42-46`. Note: the log key is `tickCount()` *before* the tick that applies it (`save_file.cpp:372`, `command_loop.cpp:29-31`) |
| 8 | Input enqueues straight into the world; hand trusted (:26-27) | C | `src/game/src/game_session.hpp:84-87`, `src/sim/src/world.cpp:822-824` |
| 9 | Pause, speed, hold per machine; pacing local wall clock (:27) | C | `src/game/src/match_screen.hpp:107-127`; `src/game/include/kr/game/fixed_step_loop.hpp:14-38` |
| 10 | Shell assumes one local hand, 136 uses (:28) | C | grep `localHand` in `src/game`: 148 matches in 19 files (the count differs by pattern; the substance holds) |
| 11 | `GameSession` needs a renderer, `src/game/include/kr/game/game_session.hpp:57-58` (:28) | W | The header is private: `src/game/src/game_session.hpp:57-59` (no `include/kr/game/game_session.hpp` exists) |
| 12 | `ai` DEPS core data sim (:31) | C | `src/ai/CMakeLists.txt:2` |
| 13 | AI reads only `PlayerView`; `CommandSink` refuses terrain edits (:31-32) | C | `src/sim/include/kr/sim/player_view.hpp:21-24`; `src/ai/src/command_sink.cpp:7-15`; no `World` in `src/ai/src` |
| 14 | AI runs after `World::tick()` in `runCommandTick`, frame thread (:32-33) | C | `src/content/src/command_loop.cpp:12-26`; `src/game/src/game_session.cpp:88-102` |
| 15 | AI state saved outside the world blob, not hashed (:33-34) | C | `src/content/include/kr/content/save_file.hpp:111-125` |
| 16 | `ClassicController`: 27-tick staggered cycle, every-tick response (:35-36) | C | `src/ai/include/kr/ai/classic_controller.hpp:17-22`, `:57-86` |
| 17 | No economy commands in `src/ai/src` (:36-38) | C | grep `PlaceHousePlan\|SchoolEnqueue\|SetWareOrder\|EquipWarriors` in `src/ai`: 0 hits |
| 18 | AI needs a mission `AiSetup`; on build maps it only uses its start troops (:38-40) | W | Parse confirmed (`src/content/src/mission_ai.cpp:101-154`). The consequence is understated: of 216 MP maps in `D:\Gry\KaM Remake Beta r16397\MapsMP`, only 47 have `SET_AI_DEFENSE` and 51 have AI attacks. On most MP maps, fight maps included, an AI slot gets an empty setup and only answers attacks with the victim's group (finding M5) |
| 19 | ADR-0030 `:124-131` defers town building (:39-40) | C | `docs/decisions/0030-enemy-ai.md:124-131` |
| 20 | Build copies the ten maps of `maps.json:2-13` from `Maps/` (:42-43) | C | `assets_src/maps.json:2-13`; `cmake/KrMaps.cmake:13-37` (copies `.dat .map .txt .libx`) |
| 21 | `MapsMP/` has about 200 maps, none copied (:43-44) | C | 216 folders; 159 of them have a `.script`; `main.cpp:63` sets only `Maps` |
| 22 | MP `.dat` marks every location with three flags (`Across the Desert.dat:5-9`) (:44-45) | C | Lines 5-9 of that file: `SET_CURR_PLAYER 0`, `ENABLE_PLAYER`, `SET_USER_PLAYER`, `SET_AI_PLAYER`, `SET_ADVANCED_AI_PLAYER` |
| 23 | `readMapLocations` reads them as capabilities (:46-47) | C | `src/content/src/map_locations.cpp:61-72` |
| 24 | `readAiSetups` treats `SET_AI_PLAYER` as "is AI" (:47-48) | C | `src/content/src/mission_ai.cpp:127-133` |
| 25 | `buildWorld` sets `HandController::Ai` and `setFogKnowsAll` (:48-49) | C | `src/content/src/world_assembly.cpp:507-511`, `:528-532` |
| 26 | Today an MP map makes every hand but the requested one an all-knowing AI (:49-50) | C | With one correction: without `--hand`, every hand is AI and `chooseLocalHand` falls back to hand 0, itself an AI hand (`src/content/src/match_assembly.cpp:21-41`, `:101-108`) |
| 27 | Default goals only for maps playable as SP (:50-51) | C | `src/content/src/match_assembly.cpp:93-98` |
| 28 | Remake adds them to every MP map that is not special or coop (:51-52) | C | match-end.md:36-38 (`KM_Game.pas:973-976`) |
| 29 | `ScenarioRun` drives `runCommandTick` headless, `scenario_run.cpp:65` (:62-63) | W | Line 65 is `startCommandLoop`; `runCommandTick` is at `src/content/src/scenario_run.cpp:74` |
| 30 | Closure `content ai sim data core` has no platform, render or GL (:63) | C | DEPS lines of the five `CMakeLists.txt`; no `#if` in those modules (grep) |
| 31 | Controllers read a `PlayerView` of a world (`controller_set.cpp:20-23`) (:65) | C | `src/content/src/controller_set.cpp:18-25` |
| 32 | `net`, `host`, `server` are new rows for overview.md (:70) | W | `net` already has a row with DEPS core, sim (`docs/architecture/overview.md:51`); only `host` and `server` are new, and `net`'s responsibilities change |
| 33 | The game row says "bez `net`" (:78) | C | `docs/architecture/overview.md:55` |
| 34 | `overview.md:57` keeps game modules out of `tools/`; `:56` limits `app` (:78-79) | C | `docs/architecture/overview.md:56-57` |
| 35 | `content` builds `ClassicController` (`controller_set.cpp:1`, `:36`) (:80-81) | C | As cited. `content`'s only `ai` use is `controller_set` (grep), and `MissionAiSetups` is `data::AiSetup` (`original_map.hpp:41`), so the move is feasible |
| 36 | ADR-0030 `:48-51` intended an injected source (:82) | C | `docs/decisions/0030-enemy-ai.md:48-52` |
| 37 | `parseCommandLine`/`ApplicationOptions` in `game` (`application.hpp:25-122`) (:84-85) | C | `src/game/include/kr/game/application.hpp:25`, `:122`; `src/game/src/command_line.cpp` |
| 38 | Data and pack copy rules in `src/app/CMakeLists.txt:8-106` (:86) | C | Lines 6-106 |
| 39 | No logger in `core`; overview `:44` claims one (:90) | C | `src/core/CMakeLists.txt:1-6`; `docs/architecture/overview.md:44` |
| 40 | `std::format` needs GCC 13+; our GCC version unverified (:91-92, Q10) | W | GCC 15.2.0 (`cmake-build-debug/CMakeFiles/*/CMakeCXXCompiler.cmake`, `CLion 2026.2.3.1/bin/mingw`). `std::format` is already used in `src/game/src/shell.cpp` and `src/game/src/content_scenario_driver.cpp` |
| 41 | Intents replace `GameSession::enqueue` → `World::enqueue` (`game_session.hpp:82-87`) (:99) | C | `src/game/src/game_session.hpp:82-87` |
| 42 | `preTick` slot (`command_loop.hpp:21-23`) (:103) | C | As cited |
| 43 | D = 1 is today's timing (:107) | C | `game_session.hpp:82-83` ("runs at the end of the next tick"); `world.cpp:1001-1015` |
| 44 | ADR-0030 `:42-45`: AI commands apply with the same delay (:109-110) | C | `docs/decisions/0030-enemy-ai.md:43-44` |
| 45 | `CommandSink` drops terrain edits (`command_sink.cpp:8-12`) (:117) | C | As cited |
| 46 | `FixedStepLoop` caps catch-up at 5 ticks per frame (`fixed_step_loop.hpp:14-28`) (:119) | C | `fixed_step_loop.hpp:23-24`, `:33-38` (the cap is 0.5 s of game time × speed; 5 ticks at x1; excess is dropped) |
| 47 | Queue is empty in `observe` (`command_loop.hpp:26-28`, `world.cpp:1015`) (:120) | C | As cited |
| 48 | `rulesFingerprint` plus a map hash check rules at join (`save_file.cpp:341-367`) (:123) | C | As cited. It covers data files and `kWorldSaveVersion` only, not the sim code (`save_file.hpp:135-137`); see finding M6 |
| 49 | Today's pause sources (`match_screen.hpp:112-125`) (:132) | C | As cited: Key, Hold, Results |
| 50 | Session stops ticking when the local hand is decided (`game_session.cpp:54-66`) (:139) | C | `src/game/src/game_session.cpp:54-67` |
| 51 | Full hash visits the whole terrain (`world_save.cpp:284`) (:145-146) | C | As cited |
| 52 | Container: header, session, snapshot, log, world, controllers (`save_file.cpp:376-389`) (:166) | C | As cited |
| 53 | AI slots restore through `restoreControllers` (:168) | C | `src/content/src/controller_set.cpp:58-79`; it needs the hand to be `HandController::Ai` in the loaded world (`:65-67`) |
| 54 | Replay viewer runs the log with no controllers (ADR-0030 `:79-81`) (:172) | C | As cited |
| 55 | 12 lobby slots (`KM_Defaults.pas:310-313`) (:178) | C | match-lobby.md:37-38 (also MAX_TEAMS = 6) |
| 56 | Teams set alliances via `World::setAlliance` (`world.hpp:137-146`) (:189) | C | `src/sim/include/kr/sim/world.hpp:136-142`. But `startFog` (`:144-147`) and default goals (`world_assembly.cpp:61-71`) read alliances, so the order matters; see finding M3 |
| 57 | Fair AI fog per ADR-0034 `:56` (:190) | C | `docs/decisions/0034-roadmap-to-1-0.md:56`. It is a recommendation in the "Open, not decided" list (`:52`), not a decision |
| 58 | Variant append-only (`command.hpp:266-267`) (:204) | C | As cited |
| 59 | Reconnect loads with `World::visit(LoadArchive)` (`world_save.cpp:529-550`) (:211) | C | As cited. The load builds on a `World` that already holds the same rules (`:532-534`), so the peer must assemble the match first |
| 60 | Host checkpoint ADR-0030 `:102-107` (:212) | C | As cited |
| 61 | No platform `#if` in `src/sim` (:217) | C | grep: none in sim, ai, content, data, core |
| 62 | The server needs only `data/` and `packs/defines.krpk` (:220-221) | W | It also needs the map files (`.map`, `.dat`, `.txt` read by `assembleMatch`, `match_assembly.cpp:63-98`); `data/unlocks` and `data/events` sit under `data/` (`world_assembly.hpp:85-86`) |
| 63 | The sim validates ownership and refuses walks into black fog (`group_order.cpp:471-475`, `:491-495`, `world_commands.cpp:25-31`) (:226-227) | W | Ownership confirmed. The black-fog refusal applies only to `OrderSource::Player` (`group_order.cpp:490-495`): an AI-controlled hand may still walk into the black, so "AI sees only its fog" (:278) is not fully true |
| 64 | Inconsistency list (:285-293) | W | All confirmed except ADR-0030 `:55`, which does not mention equipping (`:61` holds both equipping and the 108-tick mayor). Also: overview `:52` already records `content`→`ai`, so only ADR-0030 is stale |
| 65 | Phases 7 and 8 per ADR-0034 `:21-22` (:4) | C | As cited. `:22` also says "Relay server later"; see finding m1 |
| 66 | Remake pause only with ≤ 1 human (`KM_Game.pas:1643-1685`) (:131) | C | match-network.md:15-19 |
| 67 | Remake speed host-only (`KM_Game.pas:1649`) (:136) | C | match-network.md:20-23. Omitted: Remake also blocks the host while more than one human plays (`IsMPGameSpeedChangeAllowed`, `:1658-1685`); see finding M8 |
| 68 | Remake removes closed locations' assets (:190-191) | U | Marked *unverified* by the note itself; not in our research notes |
| 69 | Hash cost unmeasured (:146) | U | No benchmark exists (recon sim-core §4) |
| 70 | Linux build of asset pipeline and `install_dir` (:219-220) | U | Never built (recon server-build §5) |

(Rows 66-67 are Remake facts checked against research. They are counted as confirmed, so 57 + 8 + 3 covers rows 1-65
and 68-70, with 66-67 inside the confirmed count. Wrong: 11, 18, 29, 32, 40, 62, 63, 64.)

## 2. Findings

### Major

**M1 Command feedback disappears for intents in flight.** `multiplayer.md:97-110`, `:132-134`. Every "show the click
at once" view reads `World::pendingCommands()`: `pendingHouse`, `PendingPlans`, `pendingUnitChoice`,
`pendingWareDistribution` (`src/game/include/kr/game/pending_view.hpp:16-23`, `:42-48`, `:79-84`;
`src/game/src/pending_view.cpp:16`, `:29`, `:145`). Under the design an intent is not in the world queue until its
bundle arrives: D ticks later (up to 32 ticks, 3.2 s, in network play), and during active pause it is held at the
host. Failure: house-panel toggles flick back for up to 3.2 s. Active-pause ghosts (#59) never show. The placement
query no longer refuses a second plan on a tile already planned in flight, so the player can queue two overlapping
plans. Fix: the client keeps its unacknowledged intents (stamped with its own hand, keyed by `clientSeq`). The
pending views take `std::span<const sim::IssuedCommand>` = world queue + local in-flight intents, instead of reading
`world.pendingCommands()` directly (constructor of `PendingPlans`, `pending_view.hpp:51`, and the three free
functions). An intent leaves the local list when its bundle is enqueued. State this in the "Command path" section and
in slices 7.3 and 7.5.

**M2 The shared solo world loses per-tick presentation input.** `multiplayer.md:66-68`, `:121`. `GameSession`
does per-tick work after each `tick()`: collecting `lastEvents()`, falling trees, `m_seenView.syncDirty`, and
`m_terrainRenderer.update` with `lastTerrainDirty()` (`src/game/src/game_session.cpp:103-126`). Both are overwritten
by the next tick (`src/sim/include/kr/sim/world.hpp:717-721`). If the host ticks the shared world on its own, every
tick it runs between client hooks loses its dirty rect and events. Failure: stale terrain, missing notices and voices,
trees that never fall. Fix: the host runs each tick through `runCommandTick` with an `observe`-stage per-tick
callback that `GameSession`'s presentation step subscribes to (today's `simulateTick` body after `runCommandTick`).
Specify that in solo the host never runs a tick without calling it. Put this in slice 7.3.

**M3 Teams applied after `buildWorld` give wrong goals and fog.** `multiplayer.md:187-190`. `addDefaultGoals` runs
inside `buildWorld` and adds a Victory goal against every hand that is `Enemy` *at that moment*
(`src/content/src/world_assembly.cpp:61-71`, `:516-518`). `startFog` needs alliances in place for allied sharing
(`world.hpp:144-147`, `world_assembly.cpp:525`). Failure: if `assembleMatch` calls `World::setAlliance` after
`buildWorld`, team-mates get Victory goals over each other, so no team can win, and the initial fog stamps are not
shared. Fix: carry teams (and slot kinds) into `OriginalMap`/`buildWorld` input. Set alliances before
`populateWorld`/`addDefaultGoals`/`startFog` (`world_assembly.cpp:504-525`). Pin it with a `tests/content`
assembly test: a two-team MP map has no Victory goal between allies.

**M4 Empty locations block victory.** `multiplayer.md:190-191`. Today every location in the `.dat` is populated, and
`addDefaultGoals` adds Victory over every placed enemy (`handPlaced`, `world_assembly.cpp:62-69`). A location with
no slot stays a `Human` hand with its start assets. Failure: 2 players on a 6-location map must destroy 4 unmanned
bases before anyone wins. The note defers this to "the lobby research slice". It cannot wait: 7.1 ships default
goals. Fix: decide in 7.1, by default dropping the assets of locations without a filled slot before `buildWorld`
(then `handPlaced` is false and no goal names them). Add a research item to confirm Remake's rule, and an owner
question only if Remake differs.

**M5 AI slots are passive on most MP maps, not just build maps.** `multiplayer.md:38-40`, Q3 `:259-261`, slice 7.9.
Only 47 of 216 MP maps have `SET_AI_DEFENSE` and 51 have AI attack lines (scan of the frozen install's `MapsMP`).
`ClassicController` with an empty `AiSetup` fills no positions and launches no attacks
(`classic_controller.hpp:57-75`). Failure: the Q3 rationale ("AI-vs-AI runs and lobby testing need them") and slice
7.9's AI-vs-AI runs yield stalemates that test only determinism. Fix: restate the consequence (passive on maps
without `SET_AI_*` lines). Have the lobby flag maps whose AI locations carry AI lines. Let 7.9 pick such maps (or
scenario files with `players[].ai`) and state its goal as a determinism soak.

**M6 The join check does not cover sim code.** `multiplayer.md:123`, `:186`. `rulesFingerprint` hashes data files
and `kWorldSaveVersion` only; "the sim's code constants are covered only by that version"
(`src/content/include/kr/content/save_file.hpp:135-137`). Failure: two builds with the same world version but a
changed sim rule pass the check and desync on the first divergent tick. Remake refuses a different `GAME_REVISION`
(match-network.md:74-75). Fix: `MatchStart` and the join handshake also compare a protocol version and the exact build
id (`core` `version.hpp`, the same id `SaveHeader::buildId` stores, `save_file.hpp:38`); a mismatch refuses the join.
Add it to the Security section.

**M7 The AI's input delay in network play is an observable deviation that is not listed.** `multiplayer.md:107-110`.
Remake's AI runs inside the tick on every client and calls entity methods directly, with no input delay
(simulation.md:180). Ours gets D, adaptive 2-32 ticks. Failure: AI retaliation (the every-tick response) lags by up to
3.2 s and varies with ping, so the same AI plays differently in solo and in MP. ADR-0030 `:43-44` accepted "the
same delay" for humans and AI but did not weigh network D. Fix: add to "Proposed deviations": "AI commands in network
play carry the match's input delay (Remake: none)", with the recommendation and the owner's approval. Optionally,
note the alternative (AI on every peer) and why ADR-0030 option A rejects it.

**M8 Host privileges on a dedicated server are undefined.** `multiplayer.md:130-137`, `:183-184`, `:236-237`.
Pause, speed, map choice, slot kinds, kick, start and the 15-s drop button are "host" rights. On a dedicated server
the host is not a player. Remake's speed rule also blocks the host while more than one human is connected or
undefeated (match-network.md:20-21, `IsMPGameSpeedChangeAllowed`); the note's Speed paragraph omits it. Failure: on
a dedicated server nobody can start or configure a match; in MP the note lets the host change speed when Remake does
not. Fix: introduce a "room owner" (Remake: the first human, passed on when they leave, match-network.md:52-53) who
holds the lobby and drop rights. Copy Remake's ≤ 1-human gate for speed as for pause.

**M9 Scheduler invariants are missing: adaptive D can schedule into the past.** `multiplayer.md:107-108`. "`T =
hostTick + D`" with D re-evaluated every 40 ticks: when D shrinks, T can fall at or below a bundle already sealed and
sent. Failure: either a sealed bundle is changed after a client ticked it (desync) or the intent is lost. Fix: state
the invariants. Bundles are immutable once sealed. The host keeps a sealed horizon S, and an intent goes to
`max(hostTick + D, S + 1)`. D changes move only the sealing lead. Bundles are sealed in tick order with no gaps. Pin
it with a unit test of the scheduler (late intent, D shrink, pause and resume): the sealed stream is gap-free and
never rewritten.

**M10 Saves and reconnect snapshots lose scheduled commands.** `multiplayer.md:165-169`, `:210-211`. The world save
holds only the queue for the next tick (`world_save.cpp:510-526`). Bundles sealed for later ticks (up to D-1) and
intents held during active pause live in the host's scheduler. Failure: a host save, or a snapshot plus "bundles
since", taken while bundles T+1..T+D are sealed drops or double-applies them; a loaded MP save silently loses up
to 3.2 s of orders, AI orders included. Also, a client's per-machine autosave (`match_screen.cpp:554-560`, recon
sim-core §6) has no controllers in network play, so loading it gives silent AI hands. Fix: (a) the host saves only
at a drained point (stop sealing, let every peer reach S, then save, as Remake's save-return waits for all clients,
match-end.md:127-130), or the container gains a "sealed bundles" block (container version bump). (b) A reconnect
sends the snapshot of tick k plus every sealed bundle with key ≥ k. (c) Client autosave is off in network matches.
Pin (b) with a test: load the snapshot of tick k, run the bundles, and get the same hash as the continuous run.

### Minor

- **m1 Phase 8 scope vs the roadmap.** `multiplayer.md:236-238` puts a dedicated server executable in phase 8, and
  slice 7.9 adds a `server` target in phase 7. `docs/decisions/0034-roadmap-to-1-0.md:22` says "LAN/IP ... Relay
  server later". Fix: list it as a scope change for the owner and amend ADR-0034 in the same ADR as the modules.
- **m2 Bundle numbering.** `multiplayer.md:102-105`. The log key is `tickCount()` before the tick that applies it
  (`save_file.cpp:372`, `command_loop.cpp:29-31`). "Bundle T ... in `preTick` of tick T" is off by one under either
  reading. Fix: define the bundle key as the log key. Pin it in 7.3: the encoded bundle stream equals the command log
  entry by entry, and empty bundles are skipped in the log.
- **m3 Map hash scope.** `multiplayer.md:123`, `:186`. `assembleMatch` reads the `.map`, the sibling `.dat` and the
  `.txt` (`match_assembly.cpp:63-98`). Fix: the map hash covers all three (and any per-mission `data/events` or
  `data/unlocks` file it loads).
- **m4 `DefeatHand` stamping and message.** `multiplayer.md:203-205`. Fix: specify the hand field `kNoHand` with
  the target in the payload (it sorts last, `world.cpp:1001-1003`). The host is its only source. Remake's disconnect
  defeat suppresses the defeat message (`AI.Defeat(False)`, match-end.md:57-62), so the system line for a drop should
  follow Remake or be listed as a deviation.
- **m5 Pause latency.** `multiplayer.md:130`. With bundles sealed ahead, a pause takes effect after the sealed
  horizon. Fix: in solo the host seals bundle T just before ticking it, so P stops before the next tick as today.
- **m6 Fair-fog AI is still exempt from the black-fog walk gate.** `group_order.cpp:490-495`. Fix: say so in the
  deviation (:278), or gate on the hand's knows-all flag instead of `OrderSource` in a later sim slice.
- **m7 Hash history at the host.** `multiplayer.md:147`. Clients report tick T hashes after the host has moved on.
  Fix: the host keeps a ring of its own hashes (key → hash) at least D + timeout ticks deep and compares on arrival.
- **m8 Remake lobby flags not covered.** `multiplayer.md:177-181`. `BlockTeamSelection`, `BlockColorSelection` and
  Coop (match-lobby.md:60-62) are Observable. Fix: the lobby honours them, or the note lists them as deferred.
- **m9 Q10 is resolved.** GCC 15.2.0 with `std::format` already in use (row 40). Fix: drop the `fmt` branch; keep
  "close ADR-0001's spdlog item".
- **m10 Moving `controller_set` to `host` touches tests.** `tests/content/scenario_files_test.cpp:36-37`, `:70`,
  `controller_save_test.cpp:80-122`, `mission_determinism_test.cpp:427-507`, `match_assembly_test.cpp:153-156` use
  `makeControllers`/`controllerSource`. ADR-0030 `:50-51` wants headless scenario runs to drive the AI. Fix: slice
  7.4 names the test move (link `host` in those tests, or keep the adapter in a module tests can reach).
- **m11 Slice 7.1 is wide and blocked.** `multiplayer.md:244`. It spans content, menu and cmake plus the results →
  lobby loop, and it depends on Q4 (which maps, licence: ADR-0033 `:14-16`, plus a `MapsMP/` provenance row next to
  ADR-0035 `:32-34`'s `Maps/` row) and on M3/M4. Fix: split it into 7.1a (assembly from slots, MP maps copied, assembly
  test; content, cmake) and 7.1b (lobby page, back to lobby; menu, game). Each keeps main green; 7.3 replaces direct
  enqueue with D = 1, so it keeps solo timing.
- **m12 Fact fixes.** Rows 11, 29, 32, 62, 64: correct the path, the line, "new rows" (only `host`, `server`), the
  server's file list, and the ADR-0030 `:55` citation.
- **m13 Defeat check start rule.** Remake checks goals only once every hand placed its first storehouse
  (match-end.md:45-46). The note does not say whether our every-tick judging (#58) has that gate. *Uncertain*: not
  checked in our goal code. Fix: verify before 7.8.

## 3. What to pin with tests (critical only)

- Determinism: same `MatchStart` + bundle stream → same state hash as the direct path and as the log replay (7.3);
  the Linux/Windows hash every 10 ticks (phase 8 gate).
- Formats: round-trip and malformed-input rejection for the `net` messages (intent, bundle, `MatchStart`, lobby
  snapshot), like `decodeCommands`.
- Game-data transformation: MP map assembly from slots: controllers, `fogKnowsAll` off for lobby AI, alliances
  before goals (M3), no goals on empty locations (M4), default goals per Remake's map flags.
- Save/load: MP save with the slot list (container version bump) and, per M10, the drained-save or sealed-bundle
  rule; reconnect snapshot + bundles = continuous hash.
- Scheduler stream invariants (M9).
- Remake numbers to take from data, not tests: delay 2-32 ticks re-evaluated every 40, overlay after `max(10, speed)`
  waits, drop after 15 s, chat cooldown 500 ms, 12 slots, 6 teams.
