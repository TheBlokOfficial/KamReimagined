# Multiplayer and match loop (phases 7 and 8)

Design note; decisions are recorded in [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md). Scope: phase 7 "Match loop" and phase 8 "Lockstep multiplayer" of
[ADR-0034](../decisions/0034-roadmap-to-1-0.md) (`:21-22`), designed as one whole. Fact base, cited rather than repeated:
recon [current-state.md](../recon/match-loop-recon/current-state.md), [ai-player.md](../recon/match-loop-recon/ai-player.md),
[sim-core.md](../recon/match-loop-recon/sim-core.md) (which corrects ai-player.md: commands apply mid-tick N+1),
[server-build.md](../recon/match-loop-recon/server-build.md); Remake research [match-lobby.md](../research/kam-remake/match-lobby.md),
[match-end.md](../research/kam-remake/match-end.md), [match-network.md](../research/kam-remake/match-network.md); tech note
[multiplayer-networking.md](../research/tech-stack/multiplayer-networking.md); review
[multiplayer-review.md](reviews/multiplayer-review.md) (M = major, m = minor finding). Citations are `path:line` at main
`a739466c`; `ref:` points into the Remake reference copy; "recon X §n" points into a recon note. Statements marked
*unverified* were not checked in code.

Owner decisions taken as given: networking is free to design; a headless dedicated server with readable logs plus solo
play as in Remake; the AI stays a player outside the sim; no peacetime (B-088); no start presets, the map defines the
start. Competitive AI is our own AI of phase 10 (`docs/status.md:20`, ADR-0034 `:24`, deviation #10); the classic
controller stays with missions (phase 12, `docs/status.md:22`).

## Facts the design rests on

**Sim is lockstep-ready.** Commands are a `std::variant` of 34 plain value structs with an existing binary codec that
rejects malformed input (`src/sim/include/kr/sim/command.hpp:268-275`, `command_codec.hpp:19-22`). The world
stable-sorts the pending queue by hand alone, `kNoHand` last, and applies it after units, houses and fog
(`src/sim/src/world.cpp:993-1015`), so issue order matters only within one hand. RNG is stateless Philox keyed by seed
and tick (`src/core/include/kr/core/random.hpp:30-62`); no `float`, `double`, `unordered_*`, threads or clock in
`src/sim` or `src/ai` (recon sim-core §4). The state hash is the full save visit, FNV-1a 64, including the pending
queue (`src/sim/src/world_save.cpp:510-526`, `:561-564`). Replay = start snapshot + command log already exists
(`src/content/src/save_file.cpp:369-389`, `command_loop.hpp:42-46`); a log entry's key is `tickCount()` *before* the
tick that applies it (`save_file.cpp:372`, `command_loop.cpp:29-31`).

**The shell is not.** Input enqueues straight into the live world with no target tick (`src/game/src/game_session.hpp:82-87`);
the hand is trusted (`world.cpp:822-824`); pause, speed and the outcome hold are per machine
(`src/game/src/match_screen.hpp:107-127`); tick pacing is the local wall clock (`fixed_step_loop.hpp:14-38`); the
shell assumes one local hand (`localHand`: 148 matches in 19 files of `src/game`); `GameSession` needs a renderer
(`src/game/src/game_session.hpp:57-59`). After each tick `GameSession` consumes per-tick world output that the next
tick overwrites: events, falling trees, the seen-terrain sync and the terrain renderer update
(`src/game/src/game_session.cpp:103-126`, `world.hpp:717-721`). The click feedback (pending houses, plans, unit
choice, ware distribution) reads the world queue (`src/game/src/pending_view.cpp:16`, `:29`, `:145`). The full list is
recon sim-core §8, resolved below.

**Our AI, as it is.** Module `ai` (`core data sim`, `src/ai/CMakeLists.txt:2`) reads only `sim::PlayerView` and acts
only through `CommandSink`, which refuses terrain edits (`src/ai/src/command_sink.cpp:7-15`). It runs after
`World::tick()` in `content::runCommandTick`, on the frame thread (`src/content/src/command_loop.cpp:12-26`). Its state
is saved outside the world blob and not hashed (`src/content/include/kr/content/save_file.hpp:111-125`). The only
controller, `ClassicController` (`src/ai/include/kr/ai/classic_controller.hpp:17-22`, `:57-86`), plays a mission's
`AiSetup` from `SET_AI_*` lines (`src/content/src/mission_ai.cpp:101-154`) and has no economy (no
`PlaceHousePlan|SchoolEnqueue|SetWareOrder|EquipWarriors` in `src/ai`). It is the mission AI, not a skirmish opponent:
of 216 MP maps only 47 have `SET_AI_DEFENSE` and 51 AI attacks (review row 18), so in a skirmish slot it would sit
passive.

**Maps we have.** The build copies only the ten maps of `assets_src/maps.json:2-13` from Remake's `Maps/` folder
(`cmake/KrMaps.cmake:13-37`). Remake's `MapsMP/` in the frozen install holds 216 maps, 159 of them with a `.script`
(review row 21); none is copied. MP map `.dat` files mark every location with `SET_USER_PLAYER`, `SET_AI_PLAYER` and
`SET_ADVANCED_AI_PLAYER` as capability flags (e.g. `MapsMP/Across the Desert/Across the Desert.dat:5-9`). Our code reads
these two ways: `readMapLocations` takes them as capabilities `canBeHuman`/`canBeClassicAI`/`canBeAdvancedAI`
(`src/content/src/map_locations.cpp:61-71`), while `readAiSetups` treats `SET_AI_PLAYER` as "is AI"
(`mission_ai.cpp:127-133`) and `buildWorld` then makes that hand `HandController::Ai` with `setFogKnowsAll`
(`src/content/src/world_assembly.cpp:507-511`, `:528-532`). Loaded through today's path, an MP map makes every hand but
the requested one an all-knowing AI; without `--hand` hand 0 is chosen although it is AI too
(`src/content/src/match_assembly.cpp:21-41`, `:101-108`). Every location in the `.dat` is populated, and default goals
(added only for maps playable as single player, `match_assembly.cpp:93-98`) name every placed enemy at that moment
(`world_assembly.cpp:61-71`, `:516-518`); `startFog` reads alliances too (`world.hpp:144-147`, `world_assembly.cpp:525`).
Remake adds default goals to every MP map that is not special or coop (match-end.md §1). Remake enables only the
locations of non-spectator players plus AI-only locations (`ref:src/game/KM_Game.pas:596-605`), and its parser skips every
line of a disabled location, so no assets are placed for it (`ref:src/mission/KM_MissionScript_Standard.pas:216-245`).

**Goals and the build.** Our goals are judged every tick with no start gate (`src/sim/src/world.cpp:1038`,
`src/sim/src/goal.cpp:134-169`); Remake checks them only once every hand has placed its first storehouse
(match-end.md:45-46). `rulesFingerprint` covers data files and `kWorldSaveVersion`, not sim code
(`save_file.hpp:135-137`); the exact build label (version, commit, dirty flag) is `core::versionLabel()`
(`src/core/include/kr/core/version.hpp:16-18`), while `SaveHeader::buildId` stores only major.minor.patch
(`src/game/src/shell.cpp:149-153`). The compiler is GCC 15.2.0
(`cmake-build-debug/CMakeFiles/4.3.1/CMakeCXXCompiler.cmake:4`), so `std::format` is available; `src` does not use it
yet (the review's claim that it does is wrong).

## Architecture and module placement

**The host.** One component owns a match's authority: the lobby state, the turn scheduler, the controller set, an
authority sim, and logs. It is transport-agnostic: it talks to peers through a `Transport` interface of messages. Solo
= the host in the game process over a loopback transport; dedicated server = the same host in a headless executable
over the network transport; a "host from the game" (#67) = the host in the game process over the network transport.
Clients run the sim and render; they never run AI.

**An AI is a player of the host.** A controller's sink feeds the host's scheduler exactly as a peer's intents do,
stamped with its hand (ADR-0030 `:31-34`, `:43-44`; option A of recon ai-player). In phases 7-8 the controller set holds
only mission controllers (`ClassicController` from a mission's `AiSetup`). Phase 10 adds an `AI` slot kind whose
controller is our own AI; it plugs into the same set and scheduler, so nothing in the host changes.

The phase-10 AI plans from what it observes in `PlayerView`, not from what it sent. A sent command is an intent with a
deadline; an intent not visible in the view after the deadline expires and is re-planned. Nothing is rejected by the
host: a house site taken first by another player simply fails in the sim.

**Room owner.** On a dedicated server the first human owns the room and controls the map, slot kinds, kick and
start. See [Dedicated server](#dedicated-server) for ownership and Drop during a match. In solo and with a host from
the game the room owner is the local player.

**Authority sim.** The host runs its own `sim::World` through `content::runCommandTick` without a window, as
`ScenarioRun` does (`src/content/src/scenario_run.cpp:74`; closure `host content ai sim data net core` has no platform,
render or GL, recon server-build §1). It serves controllers (`src/host/src/controller_set.cpp`), hash comparison, turn
resends on reconnect and server saves. In solo the host shares the client's world (Q8) and is stepped by `GameSession`
on the frame thread: each step is one `runCommandTick` whose `observe` hook runs today's per-tick presentation step
(`game_session.cpp:103-126`); the host never runs a tick without it (M2). On a server the worlds are separate.

**Modules (one ADR).** `net` already has a planned row (`docs/architecture/overview.md:51`, DEPS core, sim); its
responsibilities change. `host` and `server` are new.

| Module | Responsibility | DEPS |
|---|---|---|
| `net` | Wire messages (lobby, intents, turn bundles, hashes, chat) on `BinaryWriter`/`Reader`; `Transport` interface; loopback transport; phase 8: ENet transport, LAN beacon | core, sim (command codec) |
| `host` | Lobby state and rules, turn scheduler, authority sim, controller set, desync check, snapshots, match log | core, data, sim, ai, content, net |
| `server` (executable, `src/server`) | Headless entry: options, data loading via `content::loadSimData`/`loadImportData`, host over ENet, log sinks | host, net, content, core |

`game` gains `host` and `net` (`overview.md:55` says "bez `net`"). `overview.md:57` keeps game modules out of `tools/`
and `:56` lets `app` depend only on `game` and `platform`, so the server is a new app-level target in the same ADR. The
`ai` link moves: `content`'s only `ai` use is `controller_set` (`src/content/src/controller_set.cpp:1`, `:36`); it
moves to `host` and `content` keeps the loop with an injected source (ADR-0030 `:48-52`). Tests that use
`makeControllers`/`controllerSource` move with it (`tests/content/scenario_files_test.cpp:36-37`, `:70`,
`controller_save_test.cpp:80-122`, `mission_determinism_test.cpp:427-507`, `match_assembly_test.cpp:153-156`): they
link `host`, so headless scenario runs still drive the AI (m10).

**What moves out of `game`.** `parseCommandLine`/`ApplicationOptions` live in `game` (`src/game/src/command_line.cpp`,
`application.hpp:25`, `:122`); the server gets its own small parser and shares only `content::MatchRequest`. The data
and pack copy rules (`src/app/CMakeLists.txt:6-106`) move to a CMake function both targets call. `GameSession` keeps
drawing, interpolation, presentation events and the local intent list; the tick driver, command log, start snapshot and
controllers go to `host`.

**Logging.** No logger exists (`src/core/CMakeLists.txt:1-6`; `overview.md:44` claims one). An own logger in `core`:
levels, `std::format` (GCC 15.2.0, above), sinks to stdout and a file, passed explicitly. Server log lines are `key=value`
pairs carrying tick, peer id and event (join, slot change, start, bundle stalls, drop, hash mismatch with tick and both hashes, end).

## Command path

**Intent, not command.** A client sends `Intent{clientSeq, Command}` with no hand. The host stamps the hand from the
peer's slot (never from the message), assigns the key and puts it into that key's bundle. This replaces
`GameSession::enqueue` → `World::enqueue` (`game_session.hpp:82-87`). A controller's sink feeds the same scheduler.

**Feedback for intents in flight (M1).** The client keeps its unacknowledged intents, stamped with its own hand and keyed
by `clientSeq`, until their bundle is enqueued. The pending views take `std::span<const sim::IssuedCommand>` = world
queue + local in-flight intents instead of reading `world.pendingCommands()` (`pending_view.hpp:51` and the three free
functions, `pending_view.cpp:16`, `:29`, `:145`). So house toggles do not flick back, active-pause ghosts (#59) show,
and the placement query refuses a second plan on a tile planned in flight.

**Turn bundle.** One bundle per key: `{key, commands (hand, command) in issue order}`, where the key is the command
log's key, `tickCount()` before the tick that applies it (m2). A client whose world has `tickCount() == k` and holds
bundle k enqueues it in the `preTick` slot (`command_loop.hpp:21-23`) and ticks; without bundle k it waits. Empty
bundles are sent but not logged, so the bundle stream equals the command log entry by entry. Issue order matters only
within a hand (sort by hand, above).

**Scheduler invariants (M9).** Bundles are sealed in key order with no gaps and never change once sealed. The host
keeps the sealed horizon S; an intent gets key `max(hostTick + D, S + 1)`. A change of D moves only how far ahead the
host seals, never a sealed bundle. In solo the host seals bundle k just before ticking it, so pause stops before the
next tick as today (m5).

**Input delay.** Solo over loopback: D = 1, today's timing (`game_session.hpp:82-83`). Network: Remake's adaptive
delay, 2 to 32 ticks, re-evaluated every 40 ticks and on a speed change from the highest remote RTT, with a 50 ms
band before it falls (network-session.md §5 "D in the match"). Controllers' commands take the same path and D
(ADR-0030 `:43-44`). Remake's AI acts inside the tick with no delay (simulation.md:180); in solo ours lags one tick as
ADR-0030 `:162` accepts, in network play D (Q2, M7).

**Collisions of recon sim-core §8, one by one.**

| # | Collision | Resolution |
|---|---|---|
| 1 | Input enters the live world, no target tick | Intents to the host; bundle k enqueued in `preTick` at `tickCount() == k` |
| 2 | Hand trusted; unhanded terrain edits pass | Host stamps the hand; host drops terrain-edit intents from peers as `CommandSink` does (`command_sink.cpp:8-12`); the terrain editor stays a local tool outside matches |
| 3 | Pause, speed, hold per machine | Host-owned shared state (next section) |
| 4 | Pacing is the local clock | Clients tick when their next bundle is present; `FixedStepLoop` keeps smoothing and caps catch-up at 0.5 s of game time × speed, 5 ticks at x1 (`fixed_step_loop.hpp:23-24`, `:33-38`) |
| 5 | No per-tick hash; full hash O(map); includes queue | Hash in the `observe` slot, where the queue is empty (`command_loop.hpp:26-28`, `world.cpp:1015`); cadence below |
| 6 | `GameSession` needs a renderer | Host drives `runCommandTick` directly; `GameSession` becomes presentation, fed per tick (M2) |
| 7 | AI on the frame thread, state unhashed | Controllers only at the host; peers get their commands in bundles; their state needs no hash (ADR-0030 `:31-34`) |
| 8 | Setup outside commands | Superseded for the network by [ADR-0043](../decisions/0043-network-session-stage-8-1.md): the host assembles once and every peer, the host included, starts from the host's start snapshot ([network-session.md](network-session.md)). Originally: every peer runs `assembleMatch` on the same `MatchStart` (request, slots, seed). At join and start the host compares a protocol version, the exact build label `core::versionLabel()` (M6), `rulesFingerprint` (`save_file.cpp:341-367`) and a map hash from the file contents of the `.map`, `.dat` and `.txt` (`content::mapContentHash`, cached per map in `LobbySession`, xor-folded to the wire u32). The libx translation, script, `data/events` and `data/unlocks` files are not hashed; Remake also hashes libx, so a guest with only a different translation still joins here |
| 9 | Single local hand | `Viewpoint` (per-hand views section) |
| 10 | Linux identity unverified | Cross-machine gate before phase 8 network play |
| 11 | Unaudited sim since `35e12fc3` | Risk audit before phase 8 (ADR-0034 Consequences) |

## Shared state: pause, speed, outcome hold

**Pause.** Pause is the host not sealing bundles; the sim never sees it. Remake allows pause only when at most one
human is connected or undefeated (match-network.md §1, `KM_Game.pas:1643-1685`); in a real MP game nobody pauses. Keep
that rule. In solo the host is the one human, so today's pause sources (`match_screen.hpp:112-125`) map to host pause
requests, and active pause (#59) maps to intents the host holds until resume, then schedules for the first resumed
key; their ghosts come from the client's in-flight list (M1). In solo the room owner (the player) requests the pause
as an in-process call to the host; a refused request (more than one human) leaves the game running, and the wire
form of the requests for a remote owner comes in phase 8. A save during a pause still seals the intents in flight.

**Speed.** The bundle cadence is 100 ms / speed. Remake lets the host change speed only while at most one human is
connected or undefeated (match-network.md:20-23, `IsMPGameSpeedChangeAllowed`); we copy that gate, held by the room
owner. In solo F5-F8 work as today.

**Outcome hold.** Today the session stops ticking when the local hand is decided (`game_session.cpp:54-67`). In MP that
would stall everyone. Rule as Remake (match-end.md §1): hold only with one human; in MP the result panel shows and the
game goes on. The hold becomes a host pause request with source Hold.

## Hash and desync

**Cadence.** ADR-0002 `:125` planned a per-tick hash in MP; the full hash visits the whole terrain
(`world_save.cpp:284`) and its cost is *unverified* (no benchmark, recon sim-core §4). Proposal (Q7): clients send the
hash of every 10th tick after the observe step; the host keeps a ring of its own hashes (key → hash) at least D +
drop timeout deep and compares on arrival (m7). On mismatch the host freezes the match, every peer writes a diagnostic
save of that tick, the log records both hashes, and players see "desync" with the file path, not a crash (Remake
crashes, match-network.md §2).

**Hierarchy.** Sub-hashes (terrain chunks, pools) to locate a desync are a later diagnostic; the diagnostic saves already
allow an offline diff.

## Per-hand views and spectators

**Viewpoint.** The shell's `localHand` becomes `Viewpoint{std::optional<hand>}`: a player hand or an all-seeing
spectator. Input is disabled without a hand; fog drawing, notices, messages and results read the viewpoint
(uses listed in recon sim-core §5). The sim already has per-hand fog and no notion of a local hand. Spectators (Remake:
optional, human only, see all, may chat to spectators; match-lobby.md §1, match-network.md §5) are phase 8, after
network play works. A defeated player continuing to watch keeps their hand's viewpoint with input disabled
(Remake "Continue watching", match-end.md §2).

## Save, load and replays

**MP save.** Only the host's sim is authoritative; the host writes the container (header, session, start snapshot,
command log, world, controllers, `save_file.cpp:376-389`) with the lobby slot list added to the session block
(container version bump). The world save holds only the next key's queue (`world_save.cpp:510-526`), while sealed
bundles ahead and intents held in active pause live in the scheduler (M10). So the host saves only at a drained point:
it stops sealing, lets every peer reach S, then saves, as Remake's save-return waits for all clients
(match-end.md:127-130) (Q9). Loading opens the lobby with the save's slots (match-lobby.md §1); humans take their old
slots; controllers come back through `restoreControllers`, which needs the hand to be `HandController::Ai` in the
loaded world (`controller_set.cpp:58-79`). Client autosave (`match_screen.cpp:554-560`) is off in network matches: a
client has no controllers to save. Remake's "return to lobby" save is a vote of the human majority
(match-network.md §3); same, phase 8.

**Replays.** The container already is a replay: start snapshot plus every bundle. A replay viewer runs the log with no
controllers (ADR-0030 `:79-81`), local speed, pause, step, and a viewpoint choice (Remake's replay bar,
match-network.md §4). Every match the host runs writes it at the end; the viewer is phase 8.

## Lobby

**State (host-owned, versioned snapshot broadcast on every change).** Map (catalogue entry + map hash), mission mode
(from the map), fog mode, speed; up to 12 slots (match-lobby.md:37-38) each `{kind Open|Closed|Human, peer, name, start
location or Random, team 0..6, colour, ready}`; spectators (phase 8). Humans take only `canBeHuman` locations (Remake
`ValidateSetup`, match-lobby.md §2). The map's `BlockTeamSelection` and `BlockColorSelection` are honoured
(match-lobby.md:60-62, m8). Phases 7-8 offer no AI slot; the catalogue leaves out coop maps and maps with AI-only
locations, which Remake always fills with AI (`ref:src/game/KM_Game.pas:601-605`). Phase 10 adds the `AI` kind
(locations with an AI flag, our AI, fog per ADR-0034 `:56`).

**Requests (peer → host).** Take slot, set location/team/colour, ready, chat; room owner only: map, slot kinds, kick,
start. The host validates every request against the state and rebroadcasts.

**Start.** The host checks all humans ready and holding the map and build (join check, collision 8), resolves Random
locations with its RNG, draws the seed, broadcasts `MatchStart{MatchRequest, resolved slots, seed}`. The host calls
`assembleMatch` (which gains the slot list) once and sends every peer the packed tick-0 snapshot, which all load with
one function (ADR-0043, [network-session.md](network-session.md) section 9). Slot kinds and teams go into the `buildWorld` input: `SET_*_PLAYER` are
capabilities, not "is AI", for lobby maps; alliances are set before `populateWorld`, `addDefaultGoals` and `startFog`
(`world_assembly.cpp:504-525`), so allies get no Victory goal over each other and share their start fog (M3). Locations
without a filled slot are dropped before `buildWorld`, as Remake's disabled locations (Facts), so no goal names them
(M4). Default goals per Remake for non-special, non-coop maps.

**Solo.** The same lobby page with network off: one human slot, the rest open or closed. Until phase 10 a solo
skirmish has no opponent (Q1). Missions keep their own path and their classic AI.

## Match end and rematch

Per Remake (match-end.md §1-4): default goals survive (Store, School, Barracks, Town Hall on build maps; troops on fight
maps) and victory over every enemy; defeat overrides victory; the defeated hand's assets stay. Our goals are judged
every tick (#58) with no start gate (Facts); Remake waits until every hand has placed its first storehouse, but our game
has no free-placement starts, so we have no such gate. After defeat: "Continue watching" (viewpoint, input off). In MP no
hold; a system line "X was defeated / won" for everyone. Results: the existing results page for the viewpoint's hand in
phase 7; Remake's MP results tabs later. Rematch: "Back to lobby" from results keeps the lobby state with all slots, map and
speed, and the start location each player chose before Start (Random stays Random, so the new seed reshuffles it),
guests not ready, and draws a new seed at the next start (Remake has no rematch button; its MP route back is the vote save).
The network never decides an outcome ([ADR-0044](../decisions/0044-match-outcome-only-from-sim.md); Remake defeats a
dropped player with `gicGamePlayerDefeat`, match-end.md:57-62, we do not). A player who leaves deliberately or is
dropped leaves the turn gate. Their hand stays in the world without orders and keeps its outcome. The host reports it with
`HandLeft{target}` (index 34, host-only, hand `kNoHand`, so it applies after every hand's commands), which only emits the
"has quit" event, on the same tick on every machine. Surrender is `Surrender{}` (index 35, no fields), issued by the
player's own hand: it sets Lost and shows "X was defeated!". Quit in multiplayer sends it, then leaves, so the log reads
"was defeated" then "has quit".

## Reconnect

A timed-out slot becomes Away and stays in the turn gate. The match waits until the player returns or the host drops
them. Drop is available after 15 s of waiting and is final for the match. The same live game process automatically
rejoins its own slot using its rejoin key and keeps its world. The host resends missing sealed turns and the guest
resends intents the host has yet to receive. Play then resumes at the normal pace. See
[ADR-0047](../decisions/0047-match-reconnect.md) and [match-reconnect.md](match-reconnect.md).

Recovery from a crashed or restarted process goes through an MP save and the lobby. If the host is lost, the players
can load a guest's autosave under a new host (Q11). See [ADR-0048](../decisions/0048-mp-save-and-lobby-return.md).

## Dedicated server

Deviation [#101](deviations.md#d101). The server is a build of the host (see Architecture) with no window.

- **One match per process, no rooms.** A server process holds one lobby and one match. Remake's multi-room server (up
  to 16 rooms) is not reproduced, and rooms are removed from every place that offers them today. Several matches mean
  several processes.
- **Room owner.** In the lobby, ownership passes to the next human when the owner leaves. During a match, ownership
  passes to the next Connected human when the owner goes Away or Left. If all remaining humans are Away, the first
  successful return fills the vacancy. A Connected owner keeps ownership when another player returns.
- **Waiting and Drop.** The server accepts Drop only from the current room owner and only for a hand it has waited on
  for at least 15 s. When all remaining humans are Away, the server ends the match as deserted at 60 s unless someone
  returns before the deadline.
- **Announcing.** The server announces itself in the in-game server list. Games created locally by a player announce
  there too. The list has no source today; the LAN beacon (net module) is that source and is best built right after
  the server.
- **Logging.** The server writes its own log lines as `key=value` pairs, with the events listed under Logging.
- **Portability.** Linux and Docker builds are low priority (backlog B-096) but must stay possible: no Windows-only
  API outside the `platform` module, and the server target builds without renderer, UI and audio (see Linux server and
  determinism gate).
- **Out of scope.** Master-server announce, an HTML status page and address bans.

## Linux server and determinism gate

No platform `#if` in `src/sim`, `ai`, `content`, `data` or `core` (review row 61). Before network play: build the server
closure with Linux GCC, run a long mission with its classic AI from the same `MatchStart` on Windows MinGW and on Linux,
and compare the hash every 10 ticks. *Unverified*: Linux build of the asset pipeline and `install_dir` (recon
server-build §5). The server needs `data/` (with `data/unlocks` and `data/events`, `world_assembly.hpp:85-86`),
`packs/defines.krpk` and the map files assembly reads (`.map`, `.dat`, `.txt`, `match_assembly.cpp:63-98`), all
copyable from a Windows build.

## Security basics

The hand is stamped by the host from the connection; terrain edits and `HandLeft` from peers are dropped; intents
decode through the existing codec that rejects malformed input; a different protocol version or build label refuses
the join (M6); the sim still validates ownership at apply (`group_order.cpp:471-475`, `world_commands.cpp:25-31`).
Rate limit per peer and a chat cooldown (Remake 500 ms). No encryption in phase 8 (LAN and IP); tech note §6 for later.
The black-fog walk gate covers only `OrderSource::Player` (`group_order.cpp:490-495`); that matters for fair-fog AI in
phase 10, not here (m6).

## Phase split

**Phase 7 (no network).** MP maps in the catalogue; assembly from Human/Open/Closed slots; the whole multiplayer menu one to one with Remake, solo included;
host in-process over loopback with intents, bundles and the controller set; shared pause/speed/hold; viewpoint; match
end with continue watching and back to lobby; logger; headless host runner (determinism soak on missions, logs).

**Phase 8 (network).** ENet transport and lobby protocol over it, join by IP, LAN beacon, room owner, adaptive delay,
waiting overlay and drop after 15 s, drop → the hand leaves without being defeated (`HandLeft`; surrender is `Surrender`), hash compare and desync handling, chat, dedicated server executable
(Q3), Linux gate, MP save and return to lobby, reconnect, spectators. The replay viewer moved to phase 10
([replays.md](replays.md)).

**Phase 10.** The `AI` slot kind with our AI as a controller in the host's set; no host change.

## Phase 7 slices (first is the thin end-to-end path; main green after each)

| # | Slice | Area |
|---|---|---|
| 7.1a | Assembly from slots: `MatchRequest` gains slots (Human/Open/Closed, location, team); `SET_*_PLAYER` as capabilities; alliances before goals and fog; unfilled locations dropped; Remake default goals; first MP maps copied (Q6); test: two-team map has no Victory goal between allies and none naming a dropped location | content, cmake |
| 7.1b | The whole multiplayer menu one to one with Remake (owner, 2026-12-10): server list, create and join dialogs, lobby with all panels, every widget at Remake's size and position, built against the host's lobby state; controls that need the network (server list, join by IP, other players' chat and ready) are present and filled in phase 8 without UI rework; Multiplayer in the main menu opens the server list as in Remake; results lead back to the lobby. Cut per screen or panel after the widget-table research | menu, game |
| 7.2 | Logger in `core` with sinks; shell warnings move onto it | core, game |
| 7.3 | `net` messages + loopback; `host` scheduler with the invariants; shared world stepped by the session with the per-tick presentation hook; intents replace direct enqueue with an in-flight list for the pending views; D = 1. Tests: same hash as the direct path; bundle stream = command log; scheduler stream gap-free and never rewritten (late intent, D shrink, pause); codec round-trip and malformed input for the messages | net, host, game, content |
| 7.4 | Controller set moves to the host; `content` loses the `ai` link; the controller tests move with it | host, content, tests |
| 7.5 | Shared pause, speed and outcome hold as host requests; active pause through the host with ghosts from in-flight intents | host, game |
| 7.6 | Teams, colours, Random locations, ready, block flags in lobby state | host, menu |
| 7.7 | `Viewpoint` replaces `localHand`; continue watching after defeat | game |
| 7.8 | Dropped: no goal-check gate (our game has no free-placement starts) | - |
| 7.9 | Match end in MP form: system lines, no hold with more than one human, back to lobby keeps slots with a new seed | game, host |
| 7.10 | Headless host runner (`server` target without network): a determinism soak on missions with AI lines, logs, hash every 10 ticks | server, host |

M5 (passive AI on most MP maps) and the skirmish parts of m6 are moot: lobby matches have no AI slot before phase 10.

## Decisions

The owner accepted every recommendation of the open questions (2026-12-10); the decisions and the documentation
corrections are in [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md), the player-visible deviations in
[deviations.md](deviations.md) (#82-#89). The "Q" numbers in the text above are the questions of the review round
(Q1 AI slots, Q2 AI delay, Q3 dedicated server, Q4 ENet fork, Q5 modules, Q6 MP maps, Q7 hash cadence, Q8 shared world,
Q9 drained-point save, Q10 reconnect, Q11 host migration, Q12 map download).
