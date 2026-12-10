# AI as a player: where it runs (P7-R recon)

Pinned to commit `7d590d62` (main's tip, 2026-12-10; read from `.git/refs/heads/main`). The two commits after
`7515954e` (`8ae49542` P7-R docs, `7d590d62` backlog docs) are documentation; the code was read at `7d590d62`.
Read-only recon for the phase 7/8 design (ADR-0034, `status.md` row P7-R). Line numbers refer to this commit.
Remake is not read here.

## 1. Where the AI code lives

**Module `ai`.** `src/ai/` (headers `src/ai/include/kr/ai/`, sources `src/ai/src/`):
- `controller.hpp` / `controller.cpp`: abstract `ai::Controller` (`update`, kind, setup and state save), `Assignment`
  (`hand` + controller), `restoreController`.
- `command_sink.hpp` / `.cpp`: `ai::CommandSink`, the only way a controller acts.
- `classic_controller.hpp` / `.cpp` (about 690 lines): `ClassicController`, the campaign AI; `makeController`,
  `classicControllerFactory`.

**Dependencies.** `src/ai/CMakeLists.txt:2` `DEPS core data sim`; `docs/architecture/overview.md:53` says the same.
Boundary check: `tools/ai_boundary/no_world_include.cmake`, run as ctest `ai.boundary.no_world_include`
(`tools/README.md:38`). It rejects `kr/sim/world.hpp` includes under `src/ai/` (ADR-0030, `decisions/0030-enemy-ai.md:42`).

**Adapter in `content`.** `src/content/src/controller_set.cpp` (`controllerSource`, `makeControllers`,
`saveControllers`, `restoreControllers`) and `src/content/include/kr/content/controller_set.hpp`. `content` lists `ai`
in its `DEPS` (`src/content/CMakeLists.txt:2`; `overview.md:52`). **Deviation from ADR-0030:** the ADR says `content`
does not link `ai` and controllers come in as an injected source (`0030-enemy-ai.md:49-51`). The code does the opposite:
`controller_set.cpp:1` includes `kr/ai/classic_controller.hpp` and `controller_set.cpp:36` builds
`ai::ClassicController` inside `content`. Mission AI parsing is in `content`: `src/content/src/mission_ai.cpp:101`
(`readAiSetups`).

**Game shell.** `game` depends on `ai` (`src/game/CMakeLists.txt:2`). `GameSession` holds the controllers
(`src/game/src/game_session.hpp:65-70`, `:230-232`).

## 2. What the AI reads

**Only a `PlayerView`, never a `World`.** `sim::PlayerView` (`src/sim/include/kr/sim/player_view.hpp:25-96`) holds a
non-owning `const World*` and a hand (`:29`, `:94-95`). The header does not include `world.hpp`; the `.cpp` does
(`src/sim/src/player_view.cpp:6`). The controller gets the view and a sink (`controller.hpp:22`).

**Fog applies to everything outside the hand.** Verified in `src/sim/src/player_view.cpp`:
- Own units, groups and houses: all, by slot order (`:48-70`).
- Enemy units and houses: only those `FogState` says the hand knows, `knowsUnit` / `knowsHouse` (`:72-79`, `:161-168`).
  Allies and animals are not enemies (`:39-41`, `player_view.hpp:42-45`).
- `isVisible`, `isExplored`: `FogState` per hand (`:20-26`).
- Attacks on the hand's units: the attacker's id is empty unless the hand knows it (`player_view.hpp:70-74`).

**Known hidden-information exception.** For mission AI hands the import sets `setFogKnowsAll(hand, true)`
(`src/content/src/world_assembly.cpp:526-532`, reason: "Remake's AI never consults fog"). So a campaign AI sees every
enemy house and unit. A skirmish AI would need its own decision (ADR-0034 `decisions/0034-roadmap-to-1-0.md:56`
recommends "fair by default").

**Randomness is the sim's, stateless.** `PlayerView::aiRandom` (`player_view.cpp:153-159`) builds
`RngKey{seed = world seed, domain = RngDomain::Ai, subject, salt, nonce = tickCount}` (`rng_domain.hpp:36-38`). The
controller keeps no RNG state. This differs from ADR-0030 (`0030-enemy-ai.md:81` "its own seeded RNG"; `:73-74` lists
"its own RNG" in saved state). The code is the reference here.

**Tick and rules data.** `view.tickCount()` (`player_view.cpp:16-18`) sets the cycle phase
(`classic_controller.hpp:20-22`, `classic_controller.cpp:157`). Rules data (`unitTypes`, `equipCost`,
`isBarracks`) comes from `data`, not from the world state (`player_view.hpp:76-84`).

## 3. How the AI acts

**Commands only, through `World::enqueue`.** `CommandSink::issue` (`src/ai/src/command_sink.cpp:7-15`) refuses terrain
edits (`SetVertexHeight`, `AdjustVertexHeight`, `SetVertexKind`, `:8-12`). Otherwise it calls its `Enqueue` callback,
which `controllerSource` binds to `world.enqueue(issued.hand, issued.command)` (`controller_set.cpp:20-23`). That is
`World::enqueue(hand, command)` (`src/sim/src/world.cpp:822-824`), the same queue as the match input path
(`current-state.md` section 4). I did not trace the human input call in full, so "identical path" is verified only on
the queue, not at the call site.

**The sim knows an AI hand by its controller kind.** `HandController::Ai` changes the group-order source
(`src/sim/src/group_order.cpp:474`, `:490`, `:541`; `barracks.cpp:183`). `World::setHandController`
(`world.cpp:826-830`). `OrderSource::Ai` differs from `Player` in the gate (`group_order.cpp:481`).

**Applied one tick later.** Commands queued after tick N wait in `m_pending` and apply at the start of tick N+1, sorted
by hand, then issue order (`world.cpp:1003-1015`). The log entry of N+1 holds them (`command_loop.hpp:38-39`).

**No direct state mutation.** Verified by reading `classic_controller.cpp`: every state write goes through
`sink.issue(...)`, and the only fields written are the controller's own (`m_positionGroups`, `m_responding`, `m_fired`,
`m_started`).

## 4. When it runs, on which thread

**Not in `World::tick`.** It runs after `tick()`, in the same frame loop as the human.

- Each tick: `GameSession::simulateTick` calls `content::runCommandTick` with `.controllers = m_controllers`
  (`src/game/src/game_session.cpp:85-102`). `runCommandTick` order: preTick (scenario driver, human input), log append,
  `world.tick()`, observe, controllers (`src/content/src/command_loop.cpp:12-26`).
- `GameSession::advance` runs the ticks of a frame (`game_session.cpp:47-66`). It is called from the match screen frame
  (recon `current-state.md` section 1, `match_screen.cpp:549-553`).
- Once before the first tick of a new match: `setControllers(..., newMatch)` calls `startCommandLoop`
  (`game_session.cpp:72-78`; `command_loop.cpp:6-10`). Not after a load (`command_loop.hpp:34-35`).

**Thread.** The AI runs on the frame (UI) thread that calls `GameSession::advance`. The only other thread is the asset
loader (`src/game/src/application.cpp:248`); no AI thread exists. ADR-0030 says "a separate thread comes with
multiplayer" (`0030-enemy-ai.md:32`).

**Cadence.**
- Every tick: the response pass `respondToAttacks`, and `leashResponders` when it responded (`classic_controller.cpp:156-160`).
- Cycle: every 27 ticks, staggered by hand, `(tick + hand) % 27 == 0` (`classic_controller.hpp:17-22`,
  `classic_controller.cpp:157`). On the cycle: `fillDefencePositions`, `launchAttacks` (`:161-164`).
- Note: ADR-0030 `:61` also lists the mayor (108 ticks) and equipping; the code has no mayor (`classic_controller.hpp`
  lists no such method). Not verified beyond the header.

**Scenario runs use the same loop.** `ScenarioRun` calls `startCommandLoop` (`src/content/src/scenario_run.cpp:65`), and
`runCommandTick` (`command_loop.hpp:40`) needs no window. So a headless run with AI is already possible in code.

## 5. Save, state hash, determinism

**Not in the world hash.** The controller's parts are a `SavedController` in the container
(`src/content/include/kr/content/save_file.hpp:111-125`: "outside the world blob and its hash"). The save writes them
from `GameSession::savedControllers` (`src/game/src/game_session.cpp:80-83`, `src/game/src/shell.cpp:613`). I did not read
`world_save.cpp` `hashState` (`world_save.cpp:561`) line by line; the comment at `save_file.hpp:124` is the claim.

**In the world hash (inside the sim).** `HandController` per hand (`world.hpp:130-134`, saved at `world_save.cpp:163`).
Pending commands, including the AI's, are saved and hashed (`world.hpp:1538`, "saved and hashed"). The seed is saved and
hashed (`world.hpp:100`).

**Consequence for lockstep.** The AI's decisions after tick N are in the hashed pending queue. The AI's own state
(defence positions, responding flags, fired flags) is not in any hash (`classic_controller.cpp:604-618`). A divergence in
controller state would show up only as a divergence in commands, one tick later.

**Determinism, read from code (not tested across machines).**
- Arithmetic: integer only in `classic_controller.cpp` (`distance2` at `:84-88`, `diagLength100`); I read the file
  and saw no `float` or `double`. Not checked with grep.
- Iteration: `forEachAlive` slot order (`player_view.cpp:49-74`); `std::array` and `std::vector` only in the AI code.
  Ties are broken by list order or lowest hand (`classic_controller.cpp:92-112`).
- Inputs: world state (same if the commands are the same), the tick, the match seed (in the world), and the controller's
  saved state. Given equal inputs, two machines produce equal commands. Equal inputs need equal controller state, and
  the hash does not check that.
- Existing tests: `tests/content/controller_save_test.cpp`, `tests/content/player_view_test.cpp`, `tests/content/scenario_run_test.cpp`
  (names from the grep only; not read).

## 6. How a controller is created and bound today

**Source of the setup.** `Shell::startMatch` (`src/game/src/shell.cpp:732`) takes `setup->aiSetups` (or the scenario's).
Those come from `assembleMatch`, which clears the local hand's AI setup (`src/content/src/match_assembly.cpp:101-105`),
and from `map->aiSetups`, set by `readAiSetups` (`src/content/src/original_map.cpp:302`) or by a scenario
(`src/content/src/scenario_build.cpp:387`). The scenario path clears the local hand again (`shell.cpp:734-739`).

**Creation.** `content::makeControllers(aiSetups, m_assets.sim.aiTactics)` (`shell.cpp:743-746`) builds one
`ai::ClassicController` per non-empty entry (`controller_set.cpp:29-40`). The hand is the array index.

**Binding.** `ai::Assignment{hand, controller}` (`src/ai/include/kr/ai/controller.hpp:51-54`). Each update builds
`PlayerView(world, hand)` and `CommandSink(hand, ...)` (`controller_set.cpp:20-23`). The world side is
`HandController::Ai`, set by the import (`src/content/src/world_assembly.cpp:507-511`).

**Install.** `enterMatch` (`shell.cpp:815-852`) calls `session.setControllers(controllers, !restored)` (`shell.cpp:852`).

**Load.** `Shell::loadMatch` (`shell.cpp:754-765`) calls `restoreControllers` with `classicControllerFactory`. The restore
checks that each saved hand is `HandController::Ai` (`controller_set.cpp:65-67`), then makes the controller from its
saved setup and state (`ai/classic_controller.cpp:679-683`, `ai/controller.cpp:5-18`).

**What a lobby AI slot would need (from the code above).**
1. The match request or setup carries a per-hand kind (human, AI) and, for AI, a controller kind and its setup. Today the
   request has no player list (`content/match_request.hpp:16-33`; recon `current-state.md` section 2).
2. `World::setHandController(hand, Ai)` before the populate step, as `world_assembly.cpp:507-511` does, and a decision on
   fog for that hand (`world_assembly.cpp:526-532`).
3. A controller factory keyed by kind. Today `makeControllers` hard-codes `ClassicController` (`controller_set.cpp:36`).
   `ControllerFactory` (`controller.hpp:39-40`) already takes a kind. A skirmish AI is "another controller behind the same
   interface" (ADR-0030 `:28`).
4. Its setup data. The classic AI needs mission `SET_AI_*` data (defence positions, attacks, `data::AiSetup`). A skirmish
   AI would need its own data; none exists.
5. The same `saveControllers` / `restoreControllers` path already handles any kind (`controller_set.cpp:42-79`).
6. A headless host would not use `GameSession` (it needs `terrainRenderer` and sprites, `shell.cpp:825-826`). It can call
   `content::runCommandTick` with `controllerSource(...)` directly, as `ScenarioRun` does (`scenario_run.cpp:65`).

## 7. Relevant ADRs and what they decide

- **ADR-0030, enemy AI** (`docs/decisions/0030-enemy-ai.md`, Accepted 2026-12-04):
  - "Outside the sim": the AI runs "only where the game authority is (the local host or a dedicated server); other
    peers and replay viewers only receive its commands" (`:31-34`).
  - Same interface: `PlayerView` plus a command sink, never a `World` (`:36-46`).
  - Cadence: after every tick, the cycle of 27 ticks, staggered by hand (`:54-62`). Which hands: the match setup carries
    the human hands; the authority builds one controller per AI hand (`:63-65`).
  - Alternatives rejected: AI as a `sim` system (`:140-142`); AI on every peer, outside the tick (`:143-144`: "one
    authority avoids both" the call-boundary and determinism problems); AI state in the hashed world blob (`:148`).
  - Host checkpoint for host migration: designed, built with multiplayer, deviation #67 (`:102-107`;
    `docs/design/deviations.md:34`).
  - Scope: only S0a to S4 built now; the target AI is a later library (`:124-131`). Status in `status.md`: AI paused to
    phase 12 (`docs/status.md:15`, `:34`; B-065 in `docs/backlog.md:143`).
- **ADR-0002, simulation core** (`docs/decisions/0002-simulation-core.md`): sources are player, network, replay and AI;
  the AI emits commands, it does not mutate (`:38`). Open question Q-E6: "does the AI run on all peers
  (deterministically), or only at the host with commands broadcast?" (`:177`). The hash hierarchy lists `ai` in the
  world hash (`:122`), which conflicts with ADR-0030's rule (controller state outside the hash). This ADR is older.
- **ADR-0034, roadmap** (`docs/decisions/0034-roadmap-to-1-0.md`): phase 7 "the same loop for solo and multiplayer"
  (`:21`); phase 8 lockstep (`:22`); phase 10 autonomous AI through `PlayerView` (`:24`). Open owner questions: networking
  library ENet needs consent (`:53`); AI fair by default, cheats only as a handicap (`:56`).
- **Deviations** (`docs/design/deviations.md`, Polish): #67 multiplayer server, local host as in Remake plus a separate
  dedicated-server build (`:34`); #10 AI (`status.md:15`).
- No ADR on lobby, lockstep or the network yet; `net` is planned, not in `src/` (`overview.md:40`, `:51`).

## 8. Options for multiplayer, with what each needs

| Option | What it needs, given the facts | Fit with ADR-0030 | Risk |
|---|---|---|---|
| **A. AI on the authority (host or dedicated server); its commands go into the stream like a remote human's** | The controller runs after `tick()` on the authority (`game_session.cpp:102`, or `runCommandTick` headless). Its commands must be broadcast with their tick (the log entry form, `command_loop.hpp:38-39`). Peers do not run AI code. Host migration needs the checkpoint (ADR-0030 `:102-107`). A headless server runs `runCommandTick` without `GameSession` (no window). | Matches the decision (`0030-enemy-ai.md:31-34`, `:140-144`). | Needs the authority to be the only source of AI commands, so the hash of pending commands must match on peers. Lag: one tick, as for a human. |
| **B. AI on every peer, run deterministically** | Every peer runs the same controller on the same state and the same controller state. Integer-only and no unordered iteration must hold (read, not tested). The controller state is not hashed (`save_file.hpp:124`), so a divergence is not caught except through commands. Each peer needs the AI code and its setup. | Rejected in ADR-0030 (`:143-144`); Q-E6 open (`0002:177`). | Any float, order or state slip becomes a desync. Matches "one authority avoids both". |
| **C. Hybrid: AI on the authority, peers verify by re-running it** | Option A plus a check: peers re-run the AI for their own copy and compare the commands. Needs the controller state in a hash (today it is not, `classic_controller.cpp:604-618`). | Not in the ADR. | Doubles CPU on peers. Only worth it for a desync diagnosis. |

**Solo play.** Today's path is option "local": the same `GameSession` and controllers run after each tick, no network
(`game_session.cpp:102`). Nothing is needed for solo beyond the lobby data (sections 6, step 1 to 4).

**Dedicated server.** Option A is the one that fits: the server builds the match (`assembleMatch`, same seed and list),
runs the controllers after each tick through `runCommandTick` (`command_loop.hpp:40`), and sends the commands. The
server needs `ai`, `content` and `sim`, not `render` or `ui`. The `game` module (`GameSession`) would stay client-only.

**Facts that would change the choice.** If the owner wants a human to see the same decisions on a replay of a
different hand, that is fine under A (commands are logged). If the owner wants no authority at all (peer-to-peer), only
B works, and it needs a hash over controller state and a decision on Q-E6.

## Unverified or open

- Not read: `world_save.cpp` `hashState` (`:561`), the human input call site, `docs/design/enemy-ai.md`, `reviews/0030-ai-as-player-review.md`,
  `scenario_run.cpp` beyond line 65, `data/ai_setup.hpp`.
- The absence of floats in `ai` is from reading; no grep was run.
- The owner's claim that Remake's AI is built into its simulation was not checked here (Remake is not read for this recon).
  The code side ("separate player") is verified: `ai` is a separate module behind `PlayerView`.
- ADR-0030 says `content` does not link `ai`; the code does (section 1). Decide whether the ADR text or the code is updated.
