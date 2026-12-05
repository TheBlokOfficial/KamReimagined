# ADR-0030: Enemy AI

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions), after
  design reviews (session 141; [0030-ai-as-player-review.md](../design/reviews/0030-ai-as-player-review.md)); the
  player-visible direction (one AI, posture from mission data, smarter tactics, no difficulty levels) and the
  AI-as-player model (exchangeable controllers, session 147; outside the sim, session 152) are the owner's decisions in
  [deviation #10](../design/deviations.md#d10)

## Context
Phase 5 adds the computer player for the TSK and TPR campaigns. Remake's behaviour is in
[ai-mission-settings.md](../research/kam-remake/ai-mission-settings.md),
[ai-army-behaviour.md](../research/kam-remake/ai-army-behaviour.md),
[ai-town-building.md](../research/kam-remake/ai-town-building.md) and
[ai-no-build.md](../research/kam-remake/ai-no-build.md); our code map in
[ai-recon/code-map.md](../design/ai-recon/code-map.md), the command map in
[ai-recon/commands-map.md](../design/ai-recon/commands-map.md), the per-mission needs in the
[mission matrix](../research/kam-remake/mission-matrix/README.md). The design note [enemy-ai.md](../design/enemy-ai.md)
holds the behaviour detail; its sections "Where the AI runs", "State, save and hash" and "Fog" are superseded by this
ADR. Campaign AI mostly holds positions, attacks, trains and equips: nearly every campaign AI hand has
`SET_AI_NO_BUILD`. Remake computes the AI inside the tick on every client and gives orders that bypass commands; #10
makes the AI a player instead. This ADR fixes where and how the AI runs and the slices; it does not repeat the note.

## Decision
**One AI.** Every computer hand runs the same classic AI; its posture comes from the mission's `SET_AI_*` data. No
difficulty levels. Unit and group mechanics stay as Remake ([#50](../design/deviations.md#d50)); only the orders
change. A later skirmish AI is another controller behind the same interface; the mission or lobby picks the controller
per hand.

**Outside the sim.** A new module `ai` (deps `core`, `data`, `sim`; `game` depends on it) holds the controllers. The
game loop calls them synchronously for now; a separate thread comes with multiplayer. Every AI, the classic campaign
AI included, runs only where the game authority is (the local host or a dedicated server); other peers and replay
viewers only receive its commands. `sim` has no AI system, slot or state.

**Same interface as a human.** A controller reads only through a narrow const `PlayerView` for its hand, a `sim`
public header: own groups, units, houses and hand stats; fog-bound queries on everything else (`isVisible`,
`isExplored`, `knowsHouse`, the new `knowsUnit`, seen houses and seen terrain); fog-filtered enumeration
`forEachKnownEnemyUnit` and `forEachKnownEnemyHouse`; the alliance relation `isEnemy(other)` and `isAlly(other)`;
`canOrderWalk`, `canSetRallyPoint`; the hand's events of the last tick, filtered as under Cadence; the tick count. A
const placement query for house plans is added with S10. The controller API takes a `PlayerView` and a command sink
bound to the hand, never a `World`, and a check in `tools/` rejects `kr/sim/world.hpp` includes under `src/ai/`. A
controller acts only through ordinary player commands: they enter the same queue, command log and (later) network as a
human's, pass the same validation and apply with the same delay. The commands map finds no missing command; any future
need becomes a normal player command a human could also use. `HandController::Ai` stays in world state for the
`OrderSource::Ai` group-order gate and the AI passer-by attack (`passingByRange100`).

**Single command loop.** The "issue commands, then tick" loop, today copied in `GameSession::simulateTick` and
`ScenarioRun::advance`, becomes one function in `content`: scripted orders, command log, `tick()`, then the injected
controllers. Controllers come in as an injected source (a callback built by `game` or the test or tool), so `content`
does not link `ai`, and headless scenario runs drive the AI the same way as the game. The unification lands before any
controller is plugged in.

**Cadence.** The loop runs the controllers once before the first tick and then right after every `tick()`: each folds
that tick's events into its threats and issues its commands, which wait in the pending queue (held by the world save)
and apply at step 11 of the next tick, like a human's. Nothing is read from an earlier tick's events, so a save between
ticks loses nothing. Threats come from `UnitAttacked{victim, victimHand, attacker, attackerHand}`, a world event S2 adds
as a shared mechanism (mission events E5b reuse it), and `HouseStruck`; `PlayerView` passes a hand the events of its own
victims, with the attacker only when `knowsUnit` holds. On a call with a new threat the controller runs that hand's
response pass (at most one per hand per tick), keeping Remake's immediate retaliation up to the one-tick command delay.
On the hand's cycle it runs filling, attacks and equipping (27 ticks) and the mayor (108 ticks), staggered by hand.

**Which hands.** The match setup carries the set of human-controlled hands; `WorldBuilder` sets `HandController::Ai`
on `SET_AI_PLAYER` hands outside it, and `chooseLocalHand` picks from it. The authority builds one controller per
AI hand.

**Mission data.** `content` parses the `SET_AI_*` lines into a per-hand `AiSetup`, a plain struct in `data`, and the
authority hands it to the controller; no runtime mission object. Scenarios declare the controller and its `AiSetup` in
`players[].ai` (defence, attacks).

**State.** Per AI hand the save container holds two parts: a stable assignment record `{hand, controller kind,
AiSetup}`, versioned with the data struct like other container blocks, and an opaque state `{kind, version, bytes}`
holding the rest (defence positions with assigned group and `Holding` / `Responding` state, attacks with `fired`
flags, equip clocks, threats, cycle phase and its own RNG). Neither is in the world blob or hashed; the container
version goes up, the world save version does not. A state of an unknown kind or version is skipped and the controller
starts fresh from its assignment record and the current world; a fresh start after tick 0 marks once-attacks (`TYPE 1`)
whose delay has passed as fired, so they do not fire again at once. Saves therefore do not depend on the AI version.

**Determinism.** The AI is not part of the simulation's determinism: a replay replays the AI's recorded commands from
the command log and never re-runs the AI. A controller is still reproducible, so scenario expectations are stable: no
wall-clock time, no floats in decisions, no hashed-container order, its own seeded RNG. The barracks type pick uses up
to 10 sequential draws of that RNG, as Remake. Distances use one integer function, `max * 100 + min * 41` against
`radius * 100`. Iteration by slot; ties by distance, then position list order, then slot.

**Fog.** `PlayerView`'s `knowsHouse` and `knowsUnit` are the same queries the fog order rules use. Remake's
`ignoreFog` becomes a per-hand knowledge flag in `FogState`: a saved and hashed bitmask, not shared with allies or
other receivers, set by the import on TSK and TPR AI hands. `knowsHouse`, `knowsUnit` and the visibility test of the
attack-unit order honour it, so campaign house attacks stay house attacks; `isVisible` used by combat detection does
not, so the hand's units gain no sight. No new command.

**Tactics.** T1 to T6 of the note replace Remake's retaliation orders; T1 and T3 also govern the victim's own group.
Their numbers and the weights of the unit strength formula (from attack, defence and hit points in `units.json`) live
in `assets_src/ai/tactics.json`. The strength of enemy groups uses type stats and member count, not live hit points a
human cannot see. TODO: check what Remake's UI shows of enemy condition.

**Economy.** Army supply follows Remake exactly: demand from unfilled positions, equip timers, weapon orders, citizens.
Per [ai-no-build.md](../research/kam-remake/ai-no-build.md), `SET_AI_NO_BUILD` stops only house, ware-flow and road
planning; school training, auto repair, army demand, weapon orders, barracks equipping and feeding still run, and with
the flag feeding orders the whole group, not only hungry members (`OrderFood(False, AutoBuild)`). Town building keeps
Remake's cadence, plan cap and advice order and comes last, in stages.

**Host checkpoint.** Designed here, built with multiplayer ([#67](../design/deviations.md#d67)). The host serialises
every controller's state (the same bytes as the save state) with its tick every few seconds and sends it to the peers,
which keep only the latest. When the host drops, the new host restores the controllers from the last checkpoint and
resumes them; the commands they issued since are already in the command log. Because every update re-reads the world,
a checkpoint older than the world costs only repeated decisions; the host also sends one right after a one-time
decision (an attack fired) so it is not repeated.

**Scenario expectations.** AI results are checked on what a human could observe. A per-hand `commands` expectation
over the run's command log takes only `atLeast` N of a kind by a tick, or `none` (a `NO_BUILD` hand issues no
`PlaceHousePlan`); each is paired with a group expectation on the effect (the group holds the `AttackHouse` order, or
stands within a defence position's radius, or the target house is damaged), because a logged command may still be
rejected at apply. The first run records the command log with the AI; the replay check replays the start snapshot plus
the log with no controllers; the save and load checks save and restore the controller parts with the world.

**Amendments to architecture documents.** Edited when the code lands:
- [overview.md](../architecture/overview.md): an `ai` row (core, data, sim); `sim` loses "AI" from its
  responsibilities; `tools/*` may link `content` and `ai` for a headless runner;
- [sim.md](../architecture/sim.md): the AI paragraph says the AI runs only at the authority, after `tick()`, its
  commands are logged like a human's, and its state is saved outside the world and not hashed;
- [game-map.md](../architecture/game-map.md): the `ai` module's open questions point here;
- [fog-of-war.md](../design/fog-of-war.md): the per-hand knowledge flag and what it does and does not affect.

**Scope and the target AI (owner, 2026-12-04).** The project's focus is the target AI built from scratch for skirmish
and procedural maps; the campaigns are a test ground, and nobody may play them through. So only S0a to S4 are built
now. S5 to S12 are not built as specified here: tactics, the mayor and town building are designed later as shared
building blocks of the target AI, and the campaign controller gets them configured from its `AiSetup`. Nothing in S0a
to S4 may constrain that design: the controller interface, `PlayerView`, the command sink, the save parts and the
army-supply blocks (barracks equipping, threat response) are shaped as a general library; what is campaign-only
(`SET_AI_*` import, the defence-position fill rule, the attack schedule, Remake-exact timers) stays in the classic
controller on top of it. The rules of S5 to S12 below remain the behaviour reference for that later design.

**Slices.** Each at most about 300 production lines. The order follows the "playable after" line of the
[mission matrix](../research/kam-remake/mission-matrix/README.md): S3 makes 6 of 34 missions playable, S4 19, and
with mission events E1 to E4 ([ADR-0031](0031-mission-events.md)), which run in parallel worktrees, 26 after S4 and E4.

| # | Goal | Files (area) | Lines |
|---|---|---|---|
| S0a | Single command loop shared by `GameSession` and `ScenarioRun`, controllers after `tick()` and once before the first; harness: the first run records the command log, the replay check replays start snapshot plus log with no controllers; headless | `content` loop, `game` session, `tests/content/scenario_files_test.cpp` and testing helpers | ~250 |
| S0b | `ai` module skeleton (controller interface, hand-bound command sink); `PlayerView` with `knowsUnit`, known-enemy enumeration and alliance queries; assignment record and state parts in the save container, container version bump; save and load checks restore the controller parts; `tools/` include check | `src/ai`, `sim` `PlayerView`, `content` save container, harness, `tools/` | ~300 |
| S1a | Import and first visible slice: human-hand set in match setup, controllers from `SET_AI_PLAYER`; `AiSetup` from `SET_AI_DEFENSE`, `TROUP_PARAM`, start position; 27-tick cycle; campaign AI groups walk to their positions | `data` `AiSetup`, `content` import, `ai`, `game` shell | ~300 |
| S1b | Fill rule with re-sort, 1-man link (no split of larger groups) and formation; distance function; scenario `players[].ai.defence` and group expectations | `ai`, `content` scenario | ~250 |
| S2 | Response: `UnitAttacked` world event and its `PlayerView` filter, threats, response pass on new-threat calls, victim's group and radius retaliation, warrior-only attackers, T2 leash and reservation, release of far fights | `sim` events, `ai` | ~300 |
| S3f | Fog knowledge flag in `FogState` (saved, hashed, not shared), honoured by `knowsHouse`, `knowsUnit` and the attack-unit gate; set by the import on TSK and TPR AI hands; world save version bump | `sim` fog and group orders, `content` import | ~50 |
| S3 | Attacks: parse `SET_AI_ATTACK`/`COPY`/`CLEAR`, pool, firing, group selection, targets 0 to 3 through `PlayerView`; scenario `attacks`, the `commands` expectation paired with group expectations | `content`, `ai`, scenario | ~300 |
| S4 | Barracks equipping: barracks-stock import (`ADD_WEAPON` and non-store `ADD_WARE_TO_LAST` fill the hand's first barracks, skipped today at `mission_terrain.cpp:321-323`), rest of `SET_AI_CHARACTER`, demand, 10-draw type pick on the controller RNG, equip timers, `ARMY_TYPE`, `MAX_SOLDIER`, peacetime gate, feeding (whole group with `NO_BUILD`); seen in a mission whose AI barracks hold weapons | `content` mission terrain and AI parse, `ai` | ~300 |
| S8t | Mayor training and repair (run with `NO_BUILD`): 108-tick cycle, school training of citizens, serfs, builders and recruits, gold gate, auto repair | `ai` | ~250 |
| S9 | Army demand and weapon orders to smithies and workshops | `ai` | ~150 |
| S5 | T1, T4, T5: strength formula, proportional response, neighbour support, `tactics.json` | `ai`, `data`, `assets_src/ai` | ~200 |
| S6 | T3: tower and ranged danger, ranged-only answer to a lone archer | `ai` | ~200 |
| S7 | Fog: attack waits for a known target, attack events through fog, the attacker in `UnitAttacked` only when known | `ai`, `sim` `PlayerView` | ~150 |
| S8b | Rest of the mayor: the `NO_BUILD` gate over house, ware-flow and road planning, builder-death road re-plan | `ai` | ~100 |
| S10 | Town core (only without `NO_BUILD`): build loop, plan cap, Core and Materials advice, School gate, bounded placement by seed houses, road to the nearest house, `PlayerView` placement query; seen with a scenario run through `--scenario` | `ai`, `sim` `PlayerView` | ~300 |
| S11 | Gold, Food and Weaponry advice with unlock prerequisites, farm and vineyard fields, Store ware flow | `ai` | ~300 |
| S12 | Watch towers and road shortcuts | `ai` | ~200 |

## Alternatives considered
- **AI inside the tick as a `sim` system** (this ADR's first version) → every peer must run the same AI on the same
  state, the AI state is saved and hashed, replays re-run the AI and break when it changes, and a host cannot hand the
  AI over; the AI-as-player model has none of these.
- **AI on every peer, outside the tick** → needs the same call boundary everywhere and determinism of the AI code; one
  authority avoids both.
- **AI reads the whole `World`** → it would see through fog and through anything a human cannot; a narrow
  `PlayerView` keeps it to the human's knowledge.
- **AI-only commands for what Remake's AI does directly** → none is needed; a missing order becomes a player command.
- **AI state in the world blob, hashed** → ties saves and determinism to the AI version.
- **`ignoreFog` as `exploreAll`** → explored planes are shared with allies, so allied humans in nine campaign missions
  would see the whole map, and in dynamic fog exploration does not make houses known.
- **Controllers before `tick()`, reading the previous tick's events** → events are not saved, so a save between the
  tick and the call loses threats and the loaded run decides differently.
- **`HandAttacked` as the threat source** → names neither attacker nor victim.
- **Controllers chosen by the local hand** → differ between peers and for a replay viewer of another hand.
- **Response only on the 27-tick cycle** → up to 2.7 s slower than Remake's retaliation, a visible change.
- **Per-type `aiStrength` table** → duplicates `units.json` and drifts from it.
- **Uniform pick among types with demand** → changes Remake's training pace; the 10-draw rule costs nothing.

## Consequences
We gain an AI that uses exactly a human's interface, so it cannot cheat by accident, its commands replay and travel
over the network like a human's, and replays and saves survive AI changes. Campaign missions play out as in Remake
apart from the tactics of #10. We accept a one-tick command delay on every AI order, controller parts in the save
outside the world, a read boundary checked by a script rather than by CMake, and a host checkpoint to build with
multiplayer; town building placement is simpler until Remake's planner scoring is researched. Open owner questions are
in the note; the recommendations are taken until answered. Next: S0a, then the slices above; `overview.md`, `sim.md`,
`game-map.md` and `fog-of-war.md` are edited when the code lands.
