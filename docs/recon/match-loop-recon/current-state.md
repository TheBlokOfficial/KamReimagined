# Match loop: current state (P7-R recon)

Pinned to commit `7515954e` (main's tip, 2026-12-10). Read-only recon for phase 7 (ADR-0034, `status.md` row P7-R).
Remake behaviour is out of scope here; other researchers cover it. Line numbers refer to this commit.

## 1. Flow today

Frame loop: `Shell::runLoop` reads a `Transition` from the live screen each frame and acts on it.

| Step | Owner | Path:line |
|---|---|---|
| Shell state machine, transitions | `game::Shell` | `src/game/src/shell.cpp:380-460` (`runLoop`) |
| Transition kinds (StartMission, LoadSave, EndMatch, Restart, Quit, ShowError) | `game::Transition` | `src/game/src/transition.hpp:14-26` |
| Main menu, pages, `onMatchEnded` lands on Single Player | `menu::Menu` | `src/menu/include/kr/menu/menu.hpp:127`, page enum `:130-140` |
| Main page buttons (Single Player, Options, Quit) | `menu::MainPage` | `src/menu/include/kr/menu/main_page.hpp:46-69` |
| Single Player page, single map list (hand dropdown, colour, dynamic fog, Start) | `menu::SingleMapPage` | `src/menu/include/kr/menu/single_map_page.hpp:21-51` |
| Campaign pages and win recording (`recordCampaignWin`) | `menu::Menu` | `src/menu/include/kr/menu/menu.hpp:108-117` |
| Menu request carrying a `MatchRequest` | `menu::MenuRequest` | `src/menu/include/kr/menu/main_page.hpp:18-34` |
| Build a match from a request (`assembleMatch`) | `content` | `src/content/src/match_assembly.cpp:43`, header `src/content/include/kr/content/match_assembly.hpp:55` |
| Enter the match (session, controllers, camera) | `Shell::startMatch` → `enterMatch` | `src/game/src/shell.cpp:643-752` |
| Match screen: frame, hold popup, results, menu choices | `game::MatchScreen` | `src/game/src/match_screen.cpp:180-195, 421-520` |
| Session: fixed-step ticks, outcome hold | `game::GameSession` | `src/game/src/game_session.cpp:47-66`, `src/game/include/kr/game/game_session.hpp` (`:74`, `:140-143`) |
| Results and hold popup widgets (`ResultsKind`, `ResultsChoice`, `HoldChoice`) | `game::PanelUi` | `src/game/include/kr/game/panel_ui.hpp:129-136`, `:325` |

Flow, as the code runs it:
1. Menu builds `MenuRequest{StartMission, MatchRequest}` (`main_page.hpp:18-34`). The menu leaves `seed` at 0.
2. `Shell::startMatch` (`shell.cpp:643`): takes `m_menuRequest` (or the command line), stores a `Restart` transition
   for menu matches (`:662-665`), draws the seed (`:667`, `drawMatchSeed` at `:138`), calls `assembleMatch` (`:672`).
3. On success it fills the save template (`:698-714`), builds controllers (`:745`) and calls `enterMatch`.
4. Each frame `MatchScreen` returns `Transition::endMatch(result, toCampaign)` once `m_ended` is set (`match_screen.cpp:194`).
5. `Shell` closes the match; a campaign win records progress (`shell.cpp:406-425`); otherwise the menu goes to Single
   Player (`menu.hpp:127`) or the campaign map.
6. `Restart` (`shell.cpp:426-438`) reuses the stored request with a new seed (`transition.hpp:42-47`) or reloads a save.

Results: an outcome holds the sim (`game_session.cpp:54-66`). The match screen opens the hold popup
(`match_screen.cpp:565-570`); its Results button opens the results page (`:511-513`); the results page's Restart,
Back to Menu and Continue choices set `m_ended` (`:471-488`). Without UI the match ends at the decision (`:568-569`).
Quit (`:463-467`) opens "canceled" results unless decided. Statistics opens the same page as `ResultsKind::Playing`
(`:468-469`).

## 2. How a match is set up today

**Input: `content::MatchRequest`** (`src/content/include/kr/content/match_request.hpp:16-33`): `mapPath` (empty means
generated), generated width, height, terrain seed, match `seed`, optional `hand`, optional flag `color`, `fightMode`,
`dynamicFog`. There is no player list, no team field, no AI-slot field. `match_assembly.md:78` says the same.

**Output: `content::MatchSetup`** (`match_assembly.hpp:21-35`): `world`, `look`, per-hand `playerColors`, `localHand`,
`startTile`, `mapName`, `mapPath`, `mode` (Build or Fight), `aiSetups`, `notes`.

**Steps** (`docs/architecture/content/assembly/match-assembly.md:20-33`):
- No map path: `sim::generateTerrain` with a default 128×128 edge and seed 1 (`match_request.hpp:11-13`). The generated
  world has no mission, goals, houses or units (`match-assembly.md:72`).
- Map path: `loadMapFile` with the mission rules. A mission-only failure keeps the terrain and adds a note.
- Fight mode is one flag (request or any `SET_TACTIC`). It decides the default goals, the chart period and `mode`.
- Default goals only for maps whose `.txt` says playable as single player, not special, not coop (`match-assembly.md:28-29`).
- The local hand is human. A mission's computer hand requested by the player is made human (`match-assembly.md:30-31`).
- `chooseLocalHand` (`match_assembly.hpp:50-51`): requested hand if human, else first human hand, else 0.

**Players, hands, teams.** The sim has `kMaxPlayers` hands. `World::setHandController` (`world.hpp:130-134`): every hand
starts Human. Alliances (`world.hpp:137-146`): every pair of different hands starts Enemy, a hand is Ally to itself;
`setAlliance` is the setter. Not verified: how a mission sets alliances (grep `setAlliance` in `content/`). There is no
team concept beyond the alliance matrix.

**AI players.** Only mission AI exists in the match path. `content::readAiSetups` (`mission_ai.hpp:18-19`) reads
`SET_AI_PLAYER` and related commands per hand. `Shell::startMatch` turns them into controllers with
`makeControllers(aiSetups, tactics)` (`shell.cpp:745`); `controllerSource` queues the controllers' commands through
`world.enqueue` (`match-assembly.md:38-42`). The classic controller exists (`src/ai/src/classic_controller.cpp`). The
AI track is paused to phase 12 (`status.md:15`, `:34`; B-065 in `backlog.md:143`). There is no skirmish AI setup, no
per-slot AI choice and no AI difficulty in the request.

**Starting resources, units, buildings.** Come only from the mission `.map`/`.dat` (`world_assembly`, see
`docs/architecture/content/assembly/world-assembly.md`). Generated worlds start empty. No start preset exists in code
(from zero, developed economy, armies only are absent).

**Seed and RNG.** `World` takes a `seed` (`world.hpp:255`, `m_seed` at `:1498`). All random streams derive from it via
`core::RngKey{.seed = m_seed, ...}` (many sites in `src/sim/src/*.cpp`). The match seed comes from `--seed` or
`drawMatchSeed` (`shell.cpp:667`, `:138`) and is printed to stdout (`:718-719`). Replays rely on it (`status.md` phase 8).

**Game speed.** `FixedStepLoop::advance(elapsedNs, speedTenths)` (`src/game/include/kr/game/fixed_step_loop.hpp:38`)
keeps the 10 Hz tick (`overview.md:67`). Speed keys F5–F8 set `m_speed` (`match_screen.cpp:535-540`); pause is a source
bit set (`PauseSource`, `:200`, `:567`). The speed affects only the game clock.

**Chart period** is set at setup, not by the menu: `world.setChartPeriod(map.fightMode ? kFightChartPeriod :
kBuildChartPeriod)` (`src/content/src/world_assembly.cpp:524`).

## 3. Victory, defeat, objectives, results data

**Where it is decided.** Sim, deterministic. Goals per hand (`sim/include/kr/sim/goal.hpp:14-46`): kinds Victory and
Survive; condition tree of Count, Outcome, Time, All, Any. `World::updateGoals` (`src/sim/src/goal.cpp:134-169`) runs
inside `World::tick` (`src/sim/src/world.cpp:1038`), after the mission events are judged (`world.hpp:209`). Rules:
a Survive goal that fails loses; victory needs at least one Victory goal and all of them holding. Decisions are applied
after all hands are judged, so hand order does not matter (`goal.cpp:131-133`). It emits `HandWon` / `HandLost` events
(`goal.cpp:163-166`). Outcome is saved and hashed (`world.hpp:199-207`, saved at `world_save.cpp:253`). A `load` judges
trees without further checks (`world_save.cpp:266`).

**Mission-goal language and events:** ADR-0025 (`docs/decisions/0025-mission-goals.md`), `docs/design/mission-goals-end.md`,
ADR-0031 (`docs/decisions/0031-mission-events.md`) for events; events are paused to phase 12 (`status.md:35`).

**Results data** (no separate stats module):
- Per hand `HandStats` (`src/sim/include/kr/sim/hand_stats.hpp:15-52`): house and unit counts, `unitsKilled`,
  `citizensTrained`, `warriorsEquipped`, `housesBuilt`, `housesDestroyed`. Saved and hashed; `handStatsHold` checks it
  (`world_check.cpp:202`).
- Per hand `HandChart` (`world.hpp:229-245`): samples on tick 1 and every chart period, after the goals (`goal.cpp:174-180`).
  Build period 150 ticks, fight 30 (`match_screen.cpp:430`).
- `MatchScreen` passes `handStats(localHand)`, the charts and colours to `PanelUi::showResults` (`match_screen.cpp:427-440`).
- Notice log and message logs are shell or sim state; the results page reads them as before (not traced further).

**Campaign link.** Only a campaign win changes progress (`shell.cpp:413-418`, `menu.hpp:114`).

## 4. Command path from UI to sim (for phase 8)

- Input becomes one `sim::Command` per tick: `MatchScreen::phaseSimulation` queues `m_input.commandForTick()` through
  the `queueEdit` callback (`match_screen.cpp:549-553`) into `GameSession::advance`.
- Controllers also enqueue (`match-assembly.md:40-42`, `command_loop` at `match-assembly.md:48-52`). The log entry of
  tick N holds commands queued after N-1 (`match-assembly.md:58`).
- `World::enqueue(hand, command)` is the single path to change state (`overview.md:64`); the log lives in `command_loop`
  and `sim/command_codec.cpp`.
- Match setup does not go through commands: `assembleMatch` builds the `World` directly (`shell.cpp:672-673`). A
  replay or a lockstep start needs the same `MatchRequest` plus seed, which is what `save.header`/`save.session`
  record (see 5). The `net` module does not exist (`overview.md:51`, `:85`).
- Hand controllers are set in setup (`shell.cpp:745` for the AI controllers; `shell.cpp:738` only for a scenario's
  hand). Lockstep will need them in the command stream or in setup; not decided.

## 5. Save and load of match setup

- A menu match saves its setup as the save template (`shell.cpp:698-714`): header `rulesFingerprint`, `mapName`,
  `mapPath` (relative to roots), `mode`, `localHand`; session `playerColors`, `look`, `seed`, `localHand`, `mode`,
  `campaignId`, `campaignMission`. Only menu matches are saved, never `--map` or `--scenario`.
- Load (`shell.cpp:754-`): `content::loadSave` then `restoreControllers` (controllers restored as they were; a failed
  restore fails the load). Results of a decided match do not reopen on load (`backlog.md:113`).
- Sim state that holds match outcome: goals, outcomes, charts, stats, hand controllers, alliances, seed
  (`world.hpp:724-725` comment, `world_save.cpp:160`, `:216-224`). Setup items not in the save: the request's `fightMode`
  and `dynamicFog` are used by assembly; the save keeps `mode` in its session block; the fog mode's path into the save was not traced.
- Save file layout: `src/content/include/kr/content/save_file.hpp` (not read in full here); `docs/architecture/saves.md`
  and `docs/architecture/content/save-file.md` describe it.

## 6. Related ADRs, design, deviations, backlog

- ADR-0034 roadmap: phase 7 scope, and "the same loop for solo and multiplayer" (`0034-roadmap-to-1-0.md:21`); match
  loop first because every pillar plugs into it (`:34`).
- ADR-0025 mission goals, end and results screen (accepted 2026-11-30). ADR-0027 in-game menu and pause sources.
  ADR-0024 main menu (`decisions/README.md`).
- ADR-0030 enemy AI as a player outside the sim (`docs/decisions/0030-enemy-ai.md`): the AI reads only `PlayerView` and
  uses ordinary commands. Constrains any skirmish AI slot.
- ADR-0022 content module: match assembly and command loop live there.
- Design: `docs/design/main-menu.md`, `docs/design/ingame-menu.md`, `docs/design/mission-goals-end.md`,
  `docs/design/scenario-tests.md`, `docs/design/enemy-ai.md`. Recon for results: `docs/recon/results-memo-recon/`.
- Deviations (`docs/design/deviations.md`, Polish): #49 "rozgrywka na mapach proceduralnych" is recorded as kept
  unrealised (`:149`); #68 voice chat with multiplayer (`:151`); #3 map scale up to 1024×1024 is an open proposal
  (`:160`). Nothing on lobby, skirmish, teams or rematch yet.
- Backlog: B-017 (phase 8, pause rules in multiplayer, `backlog.md:53`); B-065 (AI and events paused to phase 12,
  `:143`); B-087 (results chart line smoothing, `:43`); a note on save/results (`:113`).
- Architecture: `net` is planned (lobby and lockstep) and needs a dependency decision (`overview.md:51`, `:85-87`).

## 7. Gaps for phase 7 and slice seams

What phase 7 needs (from ADR-0034 scope), against what exists:

| Need | Exists | Gap |
|---|---|---|
| Lobby with players and teams | none; one local human hand; `MatchRequest` has no player list | new request shape (hand list, team per hand), UI page |
| AI slots | mission AI only | per-slot AI choice; needs AI controller factory for generated worlds |
| Start presets (from zero, developed economy, armies only) | generated world is empty; mission start only | preset builder in content; houses and units placement for generated worlds |
| Match and victory | goals and outcome in sim, hold popup, results | default skirmish goal (survive or destroy); no menu choice of victory condition |
| Results | results page, stats, charts | rematch from a generated match (Restart needs a `MatchRequest`, exists) |
| Rematch | `Transition::restart(request)` (`transition.hpp:42-47`) | works for menu matches; needs the lobby setup to be in the request |
| Same loop solo and multiplayer | local hand only | the request and setup must not assume one human (`match_assembly.md:78`) |

Natural seams (thin end to end first, per the contract's slice order):
1. **Thin path:** a generated skirmish start from the menu with a fixed preset (armies only) and default victory goal,
   ending in the existing results page and a Restart. Touches `menu` (one page), `content` (preset builder), `sim`
   (goal set from data), `game` (transition unchanged). No new module.
2. **Lobby data:** `MatchRequest` gains a player list (hand, human or AI, team); `assembleMatch` builds alliances and
   controllers from it; `chooseLocalHand` keeps its rule. Save header records the list. Needs `sim` save change (opus).
3. **Presets:** developed economy and armies-only start as data files, placing houses and units in `content`.
4. **Victory choice and rematch:** menu toggles victory condition; rematch keeps the lobby request with a new seed.
5. **Multiplayer prep (phase 8):** keep the request and hand list pure data (no `net` types), so a lockstep start
   reuses `assembleMatch` on every machine with the same seed and list.

Questions for the owner: whether skirmish starts use generated worlds or mission-type maps (deviations #49 lists
procedural-map play under accepted directions, `deviations.md:149`), and whether teams are only the alliance matrix or a
team id per hand.

## Unaudited and not checked

Not read: `save_file.hpp`, `command.hpp`, `world_assembly.cpp` beyond line 524, the menu pages' implementation, the
results page layout code, `ai/classic_controller.cpp`, `docs/design/main-menu.md`. Where I give a fact without a line,
it is from the named file's text or a grep hit; the rest is inference from the code above.
