# Simulation and session core for multiplayer (P7-R recon)

Pinned to commit `de63449b` (main's tip, 2026-12-10). Read-only recon of the facts a lockstep multiplayer design rests
on. Builds on `current-state.md` (match flow, setup, save template) and `ai-player.md` (controllers, PlayerView, AI
cadence); facts there are cited, not repeated. Line numbers refer to this commit. Not a design.

## 1. Commands

**Type list.** `sim::Command` is one `std::variant` of 34 plain structs (`src/sim/include/kr/sim/command.hpp:268-275`):
terrain edits `SetVertexHeight`, `AdjustVertexHeight`, `SetVertexKind` (`:24-41`); group orders `OrderGroupWalk`,
`Halt`, `Formation`, `AttackUnit`, `AttackHouse`, `Storm`, `Feed`, `Split`, `Link` (`:46-79`, `:183-186`, `:256-264`);
plans `PlaceHousePlan`, `RemoveHousePlan`, `AddFieldPlan`, `RemoveFieldPlan` (`:83-102`); houses `SetRepair`,
`DemolishHouse`, `SetWareOrder`, `SchoolEnqueue`, `SchoolRemove`, `SchoolMove`, `SetUnitChoice`, `EquipWarriors`,
`SetRallyPoint`, `SetMarketWares`, `SetMarketAmount`, `SetDeliveryMode`, `SetHouseAccept`, `SetBarracksRecruitAccept`,
`SetWareDistribution`, `SetClosedForWorker`, `SetHouseTakeOut`, `SetWoodcutterMode` (`:106-253`). Alternatives are
append-only because the index is in the codec (`:266-267`).

**Data are plain values.** Fields are fixed-width integers, enums, `bool`, `TilePos`, `std::optional<Direction>` and
`EntityId<T>`. `EntityId` is `{u32 slot, u32 generation}`, a value valid on every peer with the same world, not a
pointer; a stale id stops resolving (`src/sim/include/kr/sim/entity_id.hpp:8-26`). No pointers, references or local
handles in any command (read the whole of `command.hpp`; `Group`/`House`/`Unit` are only forward-declared, `:16-18`).

**Serialization exists.** `encodeCommands`/`decodeCommands`: u32 count, per command u8 hand, u8 alternative index,
fields in declaration order; decode rejects malformed input and allocates in proportion to the bytes
(`src/sim/include/kr/sim/command_codec.hpp:12-22`). The header names lockstep as a purpose (`:12`).

**Hand.** `IssuedCommand{u8 hand = kNoHand, Command}` (`command.hpp:277-284`). The hand is not inside the command; it
is passed to `World::enqueue(hand, command)` (`src/sim/src/world.cpp:822-824`). `enqueue(command)` stamps `kNoHand`
(`world.cpp:818-820`). `enqueue` trusts the hand it is given; nothing checks who called it.

**When it takes effect.** Enqueue only appends to `m_pending` (`world.cpp:818-824`). The next `World::tick()` applies
the queue as phase 8, after trees, fields, groups, units, houses, schools, projectiles, fog and plan recheck, and
before the passability update, logistics, goals, events and charts (`world.cpp:972-1042`, commands at `:1001-1015`).
So a command enqueued between tick N and N+1 acts inside tick N+1, mid-tick, not at its start (this corrects
`ai-player.md` section 3, "at the start of tick N+1").

**Ordering.** `stable_sort` by hand, so within a hand enqueue order is kept and `kNoHand` (255) goes last
(`world.cpp:1001-1003`). The order between hands does not depend on arrival order; the order within a hand does.

**Validation.** Every hand command is checked at apply time against the world, and an illegal one is dropped
silently (no reply), e.g. group orders need a living group owned by the hand and the order gate
(`src/sim/src/group_order.cpp:471-475`), a player walk needs explored ground (`:491-495`), plans need
`hand < kMaxPlayers` and a valid site (`src/sim/src/plan.cpp:206-213`, `:327-333`), house commands need ownership
(`src/sim/src/world_commands.cpp:25-31`, `:41-45`). Rejected plans emit `PlanRejected` (`plan.cpp:335-336`). Terrain
edits ignore the hand entirely (`world.hpp:118-125`): any source may send them. The AI sink refuses them
(`ai-player.md` section 3); the human path only sends them with `--terrain-editor` (section 2).

## 2. State changes outside enqueue

| Path | Where | When | Lockstep relevance |
|---|---|---|---|
| Match setup: map load, populate, alliances, locks, houses, units, goals, events, chart period, fog start, `setFogKnowsAll`, `exploreFog` | `src/content/src/original_map.cpp:517-594`, `src/content/src/world_assembly.cpp:118`, `:509`, `:520-539` | before tick 1 | deterministic from `MatchRequest` + seed + data (`current-state.md` 2, 4) |
| Setup also issues group orders directly | `original_map.cpp:594` (`world.orderGroupWalk`) | before tick 1 | same |
| Shell forces a scenario's local hand Human | `src/game/src/shell.cpp:738` | before tick 1 | setup |
| Scenario setup wares, recruits, fields | `src/content/src/scenario_setup.cpp:44-181` | before tick 1 | test/scenario only |
| Scenario scripted kill mid-run | `src/content/src/scenario_run.cpp:17` (`world.kill`) | between ticks | scenario only; not a match path |
| Load | `World::visit` with `LoadArchive` replaces the whole world (`src/sim/src/world_save.cpp:529-550`) | between ticks | resync point |
| Terrain editor | `MatchScreen::phaseSimulation` `queueEdit` → `world.enqueue(*command)` with `kNoHand` (`src/game/src/match_screen.cpp:549-553`), only with `--terrain-editor` (`src/game/src/game_input.hpp:122-123`, `src/game/src/shell.cpp:832`) | preTick | through enqueue, but unhanded |

The `game` module holds the world only as `const sim::World&` (grep of `src/game` for non-const `World&`: only the
`BeforeTick` seam `game_session.hpp:50` and `queueEdit`). No debug or cheat path mutates the world from UI; the F9-F11
keys drive a presentation-only fog animation (`match_screen.cpp:519-532`). Game speed and pause never reach the sim
(section 3). Mission events change state inside `tick()` (`world.cpp:1040`), deterministic.

## 3. Tick loop

- **Fixed step:** `FixedStepLoop`, 100 ms (10 Hz) default, at most 5 ticks per frame, integer-nanosecond accumulator;
  backlog beyond the cap is dropped, so the game slows instead of catching up
  (`src/game/include/kr/game/fixed_step_loop.hpp:14-28`, `:33-38`).
- **Driver:** `MatchScreen::phaseSimulation` → `GameSession::advance(elapsedNs, m_speed, ...)` (`match_screen.cpp:544-562`)
  → `m_loop.advance` → `simulateTick` per tick (`src/game/src/game_session.cpp:47-55`) → `content::runCommandTick`
  (`game_session.cpp:85-102`): preTick, log append, `world.tick()`, observe, controllers
  (`src/content/src/command_loop.cpp:12-26`). Wall time comes from the frame (`frame.elapsedNs`).
- **Speed:** `MatchScreen::m_speed`, tenths, set by F5-F8 (`match_screen.cpp:535-540`, `match_screen.hpp:172`); scales
  only the accumulator. Shell state, not sim state, not saved in the world.
- **Pause:** `m_pauseSources` bitset {Key, Hold, Results} (`match_screen.hpp:112-125`, `:173`); `maySimulate()` is
  "no source set" (`:116`). P toggles Key (`match_screen.cpp:373-375`). Shell state, per machine.
- **Outcome hold:** `advance` stops running ticks once the local hand is Won/Lost (`game_session.cpp:54`, `:60-66`)
  until `releaseOutcome` (`game_session.hpp:141-143`). Local-hand driven.
- **Interpolation:** `FrameSteps.alpha` (presentation only, `fixed_step_loop.hpp:9-12`); the world keeps previous and
  current unit snapshots (`world.hpp:704-707`, captured at `world.cpp:1059-1063`); `--smooth-units` uses them
  (`game_session.cpp:234-248`). Frame and tick are decoupled.

## 4. Determinism

- **State hash:** `World::hashState` = the full save visit through `HashArchive` (`world_save.cpp:561-564`), FNV-1a
  64-bit over canonical little-endian fixed-width values; non-fixed-width types and floats do not compile
  (`src/core/include/kr/core/state_hasher.hpp:13-66`). It covers tick, seed, controllers, alliances, locks, unit
  choices, distribution, stats, newest chart sample, goals and outcomes, mission events, terrain, jam meter, trees,
  houses, units, groups, plans, deliveries, projectiles (`world_save.cpp:157-500`) and the pending command queue
  (`:510-526`). Not covered: AI controller state (`ai-player.md` 5), shell state (speed, pause, notices).
- **Cost:** O(map + entities) per call (whole terrain visited, `world_save.cpp:284`); no per-tick hash runs in
  production code (call sites of `hashState` are tests and the sim itself only). Not measured.
- **Stale comment:** `world.hpp:726-728` says queued commands are not state and a load drops them; the code saves and
  hashes them (`world_save.cpp:510-526`, `world.hpp:1538`). A hash taken while local input is queued differs between
  peers; the `observe` slot (after `tick()`, before controllers, `command_loop.hpp:26-28`) sees an empty queue
  (`world.cpp:1015`).
- **RNG:** stateless Philox4x32-10 keyed by `RngKey{seed, domain, salt, subject, nonce=tick}`, bit-identical on every
  compiler, never stored in state, fixed draw count (`src/core/include/kr/core/random.hpp:30-62`). Domains are
  append-only, 15 so far including `Ai` (`src/sim/include/kr/sim/rng_domain.hpp:10-39`). Seed source:
  `current-state.md` 2.
- **Floats:** none in `src/sim` or `src/ai` (grep `float|double`: no hits). `content` has floats only in the save's
  camera (`src/content/include/kr/content/save_file.hpp:29-31`) and map preview (`src/content/src/map_preview.cpp:374-389`).
- **Containers:** no `unordered_*` or `std::hash` in `src/sim` or `src/ai`. Unstable `std::ranges::sort` calls in sim
  sort plain values or use a total key with the index as tie-break (`src/sim/src/formation_assignment.cpp:100-107`),
  so they do not depend on the library's algorithm. No `chrono`, `<random>`, threads in sim/ai.
- **Platform:** no platform `#if` in `src/sim`. Build is MinGW-GCC with statically linked runtime
  (`CMakeLists.txt:17-18`, CLAUDE.md Build). A Linux build was never made; nothing in sim code was found that would
  differ, but identity across OS/compiler is unverified (no cross-machine run exists).
- **Audit:** last risk audit `35e12fc3` (07.12) covered sim save/hash, determinism hazards in sim, ai, content, data and
  a long mission run with mid-game save/load; everything after it is unaudited, and an audit before phase 8 is agreed
  (`docs/status.md:55-61`). Backlog items on determinism not checked here.

## 5. Per-hand views and the "local" hand

- **Sim:** fog is per hand with alliance sharing (`world.hpp:144-155`, receivers `world.cpp:866-872`); `PlayerView`
  filters by it (`ai-player.md` 2). Nothing in `src/sim` names a local hand (grep `localHand`: no hits in sim). The sim
  distinguishes Human from Ai controllers only for the order source (`group_order.cpp:481`, `:490`; `ai-player.md` 3).
  A player walk into unexplored ground is refused for Human hands (`group_order.cpp:491-495`), an anti-cheat check
  already in sim.
- **Shell:** the local hand is threaded through `game`: 136 uses in 14 files (input 60, sound 20, match screen 16,
  shell 14, house panel 10, ...). Concretely: every player command is stamped `m_options.localHand`
  (`src/game/src/game_input.cpp:370-1086`, e.g. `:827`, `:842`); the drawn fog and seen view are one hand's
  (`game_session.cpp:171-182`, `:195-219`); outcome hold (`game_session.hpp:130-135`); notices filter events by hand
  (`match_screen.cpp:604-627`); messages read `messageLog(localHand)` (`match_screen.cpp:54`, `:597`); results show
  `handStats(localHand)` (`current-state.md` 3). Observer/spectator mode does not exist.

## 6. Save, load, replay

- **Container** (`src/content/src/save_file.cpp:376-389`): magic, container version, header, session, start snapshot,
  command log, world blob, controllers. Header has world version and `rulesFingerprint`; mismatch → `Incompatible`
  (`save_file.cpp:320-337`). `rulesFingerprint` hashes the save version and every rules input file
  (`save_file.cpp:341-367`): a ready-made data-compatibility check for a lobby.
- **Replay:** the session keeps `saveWorld` of the world before tick 1 plus every command applied since
  (`game_session.cpp:32`, `game_session.hpp:145-156`); `appendCommandLog` records the pending queue per tick before it
  is applied (`save_file.cpp:369-374`); `enqueueLoggedCommands` replays it (`command_loop.hpp:42-46`,
  `command_loop.cpp:28-42`). A loaded match carries the history, so later saves replay from tick 0
  (`game_session.hpp:147`). Controllers are not needed for a replay (their commands are in the log).
- **Shell state in the save:** deleted messages and notices (`game_session.hpp:158-168`), camera (`save_file.hpp:29-31`),
  session block (`current-state.md` 5). Speed and pause are not saved (not found in the save structs).
- **Autosave** every `kAutosaveInterval` ticks from `AfterTick` (`match_screen.cpp:554-560`).
- **Size and load time:** not measured; not found in docs read. The log grows with the match and the save holds two
  world blobs (start and current).

## 7. Events upward

`World::lastEvents()`: one `std::variant` list (`src/sim/include/kr/sim/world_event.hpp:290`) of the last tick plus
public calls since; cleared at tick start; not saved or hashed (`world.hpp:717-721`, `world.cpp:974`). The session
gathers all ticks of a frame with their tick numbers (`game_session.cpp:103-106`, `game_session.hpp:178-185`). Events
are global, not per hand: individual events carry a hand or owner field and consumers filter
(`match_screen.cpp:612-627`; `TreeFelled` filtered by the drawn fog, `game_session.cpp:107-114`). Player-command
voices come from `takeIssued`, the local commands only (`game_session.hpp:82-90`).

## 8. What lockstep collides with

1. **Commands go straight into the live world.** UI input calls `GameSession::enqueue` → `World::enqueue` the moment
   it happens (`game_session.hpp:82-87`); there is no target tick on a command. Lockstep needs commands held back and
   released for an agreed tick. The log entry already carries a tick (`save_file.cpp:372`).
2. **Hand is trusted.** `World::enqueue` takes any hand (`world.cpp:822-824`); the sender must not choose it.
   Unhanded terrain edits pass every check (`world.hpp:118-125`).
3. **Pause, speed, outcome hold are per machine** (section 3). The hold stops one peer's ticks when its own hand is
   decided (`game_session.cpp:54`). Pause rules in multiplayer are backlog B-017 (`current-state.md` 6).
4. **Tick pacing is wall-clock per frame** (`fixed_step_loop.hpp:19-24`); no external tick gate exists.
5. **No per-tick hash in production**, the full hash is O(map), and it includes the pending queue (section 4).
6. **`GameSession` needs a renderer** (`game_session.cpp:24-33`); a headless host must use `runCommandTick` directly
   (`ai-player.md` 6). The match screen owns the only call to `advance`.
7. **AI runs on the frame thread**, after `tick()` (`ai-player.md` 4); its state is outside the hash.
8. **Setup outside commands** must be reproduced bit-identically on every peer from the request, seed and data;
   `rulesFingerprint` can check the data.
9. **Single local hand** in the shell (section 5); no spectator.
10. **Linux/other compiler identity unverified**; no cross-machine determinism test.
11. **Unaudited sim changes since `35e12fc3`** (`status.md:57-61`).

No blocker inside `sim` was found: commands are serializable values, the world applies them in canonical order with
validation, RNG and arithmetic are platform-neutral, and the log/replay path exists. The collisions are in the `game`
shell (items 1, 3, 4, 6, 9).

## Unverified

Not read: `world_event.hpp` beyond line 290, `world_save.cpp:300-500` field by field, `save_file.hpp` in full,
`shell.cpp` save/load code, backlog entries on determinism, `docs/architecture/saves.md`. Not measured: hash cost,
save size, load time. The per-file `localHand` counts are grep counts, not reviewed one by one.
