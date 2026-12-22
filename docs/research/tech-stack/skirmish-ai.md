# Skirmish AI: research ahead of phase 12

Code cited at `d03b9000`; web sources as read on 2026-12-22. Unmarked statements with a source are facts; **Inf.** marks
my inference or proposal. Line counts are rough estimates, not maps.

## 1. What `src/ai` and `PlayerView` hold today

**Frame, reusable as it is**

| Piece | Where |
|---|---|
| `ai::Controller`: `update(const sim::PlayerView&, CommandSink&)`, `kind`, `saveSetup/saveState/restoreState` | `src/ai/include/kr/ai/controller.hpp:17-36` |
| `ControllerFactory(kind, setupVersion, setup)`, `restoreController`, `Assignment{hand, controller}` | `controller.hpp:39-54` |
| `CommandSink::issue`, refuses only terrain edits | `src/ai/src/command_sink.cpp:7-15` |
| Host side: `runControllers`, save and restore of controllers | `src/host/src/controller_set.cpp:13-87` |
| Command loop: controllers run after each tick and their commands are logged | `src/content/include/kr/content/command_loop.hpp:21-40` |
| Seeded randomness without state: `aiRandom(subject, salt)` | `src/sim/include/kr/sim/player_view.hpp:85-88` |

**Classic-mission AI only:** `ClassicController` (`src/ai/include/kr/ai/classic_controller.hpp:34`): defence
positions, restock, scheduled attacks, leash, 27-tick cycle, all driven by `data::AiSetup` from `SET_AI_*`. The threat
response and "closest known enemy house or unit" (`src/ai/src/classic_controller.cpp:92-135`, `:167-266`) are ideas to
lift into shared helpers. It has **no economy, school, equipping or feeding code**, although `PlayerView` already offers
`isBarracks`, `barracksEquips`, `equipCost` (`player_view.hpp:80-84`). `makeControllers` hard-codes it
(`controller_set.cpp:37-46`), and `MissionAiSetups` is an array of its setup
(`src/content/include/kr/content/original_map.hpp:41`).

**`PlayerView` reads today** (`player_view.hpp:25-96`): tick; `isExplored`, `isVisible`, `knowsUnit`, `knowsHouse`;
`isEnemy`, `isAlly`; own units, groups, houses (whole `const House&`, so stocks and orders are readable); known enemy
units and houses; `houseCellDistance2`; group type, leader tile, `canGroupWalkTo`, `groupInFight`; last tick's attacks
on own units; unit types, equip costs.

**Missing reads** (Inf.: needed by an autonomous AI; each is something a human sees)

| Read | Source to wrap |
|---|---|
| Map size; possible start locations | terrain; map locations |
| Terrain as the hand remembers it (object, deposit, overlay, field, height, kind) | `World::playerTile` (`world.hpp:311`), `SeenTile` (`fog.hpp:78`) |
| Placement: house plan and road/corn/wine validity | `checkHousePlan`, `canPlanField` (`build_query.hpp:84-92`) with `WorldBuildInputs`; they take a `World` today |
| Own plans, house at a tile | `World::plansAt`, `houseAt` (`build_query.hpp:95-98`) |
| Own statistics (produced wares, house counts, losses) | `World::handStats` (`world.hpp:230`) |
| Ware distribution, house unlocks, hand outcomes | `world.hpp:191`, `World::houseUnlocked`, `handOutcome` (`:211`) |
| House-struck, house-completed and similar events | only attacks on units are passed (`player_view.hpp:70-74`) |

**Commands:** none missing. `sim::Command` covers plans, fields, repair, demolish, orders, school, barracks, rally point,
market, distribution, accept and take-out, group orders, split, link, feed (`src/sim/include/kr/sim/command.hpp:288-296`).
Civilians take no move order, so scouting needs warriors.

**Two places where an AI hand is not a human today**
- An imported AI hand gets `setFogKnowsAll` (`src/content/src/world_assembly.cpp:528-532`). A skirmish hand must not.
- `HandController::Ai` gives `OrderSource::Ai`, which skips the `blockPlayerOrders` gate a human's order obeys
  (`src/sim/src/group_order_gate.cpp:7-12`).

**No path to an AI in a skirmish:** `SlotKind` is Human, Open or Closed (`match_request.hpp:18`) and a lobby match
clears AI setups except on computer-only map locations (`match_assembly.cpp:84-90`).

## 2. How strong RTS AIs are built

| AI | Shape | Difficulty | Source |
|---|---|---|---|
| 0 A.D. Petra | Headquarters plus queue manager allocating resources, sub-managers (defence, attack); updates every N turns, staggered; random `aggressive/defensive/cooperative` personality | gather-rate multipliers 0.42 to 1.56 and build-time factors (a cheat), plus population targets | [config.js](https://raw.githubusercontent.com/0ad/0ad/master/binaries/data/mods/public/simulation/ai/petra/config.js), [wiki, old](https://trac.wildfiregames.com/wiki/PetraBot?version=12) |
| OpenRA | Independent data-configured bot modules (base builder, unit builder, squads, repair); four personalities: build limits, fractions, squad sizes | none | [ra/rules/ai.yaml](https://raw.githubusercontent.com/OpenRA/OpenRA/bleed/mods/ra/rules/ai.yaml) |
| Return to the Roots (Settlers II) | Timed planner: wanted-building checks, resource score maps for placement, event-driven job queue, capped work per frame | longer build and attack intervals; hard also checks strength before attacking | [AIPlayerJH.cpp](https://raw.githubusercontent.com/Return-To-The-Roots/s25client/master/libs/s25main/ai/aijh/AIPlayerJH.cpp) |
| Widelands | Rules, then numeric constants evolved by mutation and selection of game runs; no learning in play | not read | [Ai Training](https://www.widelands.org/wiki/Ai%20Training) (search extracts only; page blocks fetch) |
| Remake classic mayor | Demand solver: fixed priority (core, materials, gold, food, weapons), theoretical production rates | none | [ai-town-building.md](../kam-remake/ai-town-building.md) |
| StarCraft bots (UAlbertaBot) | Module hierarchy; build-order search (BOSS, depth-first branch and bound) and combat simulation (SparCraft) | n/a | [wiki](https://github.com/davechurchill/ualbertabot/wiki), [AIIDE 2011](https://www.cs.mun.ca/~dchurchill/publications/pdf/aiide11-bo.pdf), [survey](https://www.cs.mun.ca/~dchurchill/publications/pdf/starcraft_survey.pdf) (not fetched: timeout) |
| AoE2 DE scripts | `defrule` rules and about 300 active strategic numbers | resource behaviour of high levels not verified | [airef](https://airef.github.io/strategic-numbers/sn-index.html) |
| BAR (BARbarian) | C++ AI on CircuitAI; internals not verified | not verified | [CircuitAI](https://github.com/rlcevg/CircuitAI) |

**Three architectures against our needs** (all Inf.). Needs: slow chain economy, fog-fair `PlayerView`, synchronous call
on the frame thread for up to 8 hands, reproducible tournament games, one small team maintaining it.

| Criterion | A. Scripted build orders + rules | B. Managers with demand/utility goals, data parameters | C. Online plan search / forward simulation |
|---|---|---|---|
| Strength | good on known maps, breaks on odd terrain and losses | good and recovers: rebuilds from current state | highest in principle; only as good as the abstract model |
| Variety | one per script | weights, personalities, seed | high |
| Debuggability | best | good with a per-decision reason log | poor |
| Determinism | trivial | easy: integers, fixed order | needs node budgets, never wall-clock |
| CPU per tick | negligible | low if staggered and incremental | high; a `World` copy is out (fog), so a second model to write |
| Tournament tuning | little to tune | many numeric knobs; evolve offline | tunes the model and the search |

**Recommendation: B**, with a data **opening book** (from A) for the first minutes and **offline** parameter tuning by
tournaments (the Widelands idea). **Runner-up: A**, grown into larger scripts. **Deciding reason:** the chain economy is
a flow problem whose demand can be computed from the current state, which survives raids and unfamiliar maps (the two
things scripts fail at); search would need a second economy and combat model that drifts from the sim. A narrow
exception later: a small combat estimator for attack and retreat.

## 3. Recommended design

One `SkirmishController` (a new kind), pure in `ai`, rules and weights in `assets_src/ai/*.json`. Each manager has its
own period and phase so one tick runs at most one heavy one; a command budget per cycle bounds bursts.

| Manager | Period (ticks) | Owns (saved state) |
|---|---|---|
| Intel | every tick events, 50 rescan | last-seen table of enemy groups and houses with age; threat list |
| Strategy | 100 | posture (boom, defend, attack), personality, targets for army and economy |
| Economy | 100 | wanted house counts per type, ware distribution, orders, market |
| Town planner + construction | 50 | layout reservations, open plans, road queue |
| Workforce | 50 | school queue: house workers, serfs, builders, recruits |
| Army production | 27 | composition ratios, weapon orders, equip, rally |
| Army control | 10-27 | group roles (guard, reserve, strike, scout), attack plan |
| Upkeep | 50 | feeding, repair, exhausted-mine demolition |

Save only decisions that cannot be re-derived; re-read the world otherwise, as ADR-0030 "State" already does.

**Town layout on the capability map.** The planned map holds house, field, vineyard, iron or gold mine, road, walkable
([editor-generator.md](../../design/editor-generator.md) "Tile identity"). **It lacks stone and trees/plantable
ground**, which quarry and woodcutter need: add them when it is designed. Plan:
1. Distance field over walkable tiles from the store; recompute only changed rectangles.
2. At start, reserve: mine sites, quarry face, woodland, a farm block (16 corn plans per farm, 10 wine per vineyard in
   Remake), a military district.
3. Score each candidate: road distance to supplier and consumer and to store, resource yield, minus blocked
   reservations and narrowed passages. Accept only if `checkHousePlan` passes and the entrance can be road-connected.
4. Roads: A* that prefers existing road; plan cap tied to builders (Remake: `ceil(workers/4)`).

**Economy by production ratios.** `tools/market_ratios/main.cpp:57-63` already holds Remake's measured output per
building (count over 120 minutes; pig and skin over 180). Per minute: trunk 0.73, stone 3.45, timber 3.25, iron ore 1.33,
gold ore 1.33, coal 1.29, iron 1.82, gold 2.75, wine 1.0, corn 1.15, flour 1.35, bread 2.8, pig and skin 0.47, leather
2.7, sausage 4.25, weapons and armour 1.3-1.7, horse 0.58. These are market-price inputs, not a verified model of our
sim: put the AI's rate table in AI data and check it against `handStats` in headless runs. Method: start from the army
rate wanted (soldiers per minute by type), walk the recipes back to houses per type, add builder and serf upkeep
(timber, stone, gold, food), build the largest deficit whose prerequisite is unlocked. Input counts per recipe are not
in `houses.json`; I did not verify them.

**Army and attack timing** (Inf., with [strategy.md](../../design/strategy.md))
- There is no peace time (deviation #89) and the owner's rule is that without one the rush wins (`strategy.md:7`):
  early defence from start wares comes before the long economy, and the AI needs its own rush opening.
- Composition: a base mix per posture, shifted by what was seen: pikes against cavalry (`strategy.md:18`), cavalry held
  out of sight against archers (`:17`). Strength from `units.json` stats, as ADR-0030 "Tactics".
- Attack when estimated own strength is at least k times the estimate for the target (seen army aged, plus an allowance
  for the unseen), food is high and the group is assembled; retreat below a second threshold. Guards stay home.
- Targets by value: food and weapon houses, weakly held ones first, then store, school, barracks.

**Scouting without cheating.** Intel fills only from `PlayerView`. Cheap groups scout start locations, then stand as
small guards at crossings (`strategy.md:13`). Unseen means "assume the average army for this time", not zero. Because a
human splits forces under fog (`:12`), the AI varies its route and feints from seed.

**Difficulty without cheating.** Levers: decision period and reaction delay, command budget, economy size cap, attack
thresholds, features off (counter composition, retreat, multi-front). No resource, speed or vision bonus at any level.
This contradicts deviation #10 ("no difficulty levels"), see decisions.

## 4. Slices

First a match from start to end, badly; the harness comes with it so every later slice is measured.

| # | Slice | Plays / improves | ~Lines |
|---|---|---|---|
| S1 | Controller kind and factory, no fog flag, `PlayerView` basics (map size, starts, placement, own stats) | skirmish hand exists | 250 |
| S2 | Headless match: two AI hands, stop on outcome or tick limit, one result line | measurable | 250 |
| S3 | Lobby AI slot (deviation #84): request, assembly, menu | the owner can play it | 300 |
| S4 | Fixed opening list, spiral placement, roads, fields, school queue, feeding | builds a town | 400 (two tasks) |
| S5 | Weapon orders, equip, one wave at a start location, threat response | **whole match, badly** | 300 |
| S6 | Demand-based economy and recovery after losses | no stalls | 400 |
| S7 | Capability map and layout planner | fits any map | 500 (two) |
| S8 | Tournament runner, rate and timing statistics | tuning possible | 300 |
| S9 | Intel memory and scouting | stops attacking blind | 300 |
| S10 | Composition, counters, weapon ratios | fights better | 300 |
| S11 | Attack planner: estimate, assembly, retreat, several fronts | real threat | 450 (two) |
| S12 | Defence posts, watch towers, ally cooperation | holds | 350 |
| S13 | Openings and personalities, parameter evolution | variety, strength | 300 |
| S14 | Difficulty levels (if approved) | | 150 |

S3 may follow S5 if phase 10-11 work occupies `menu`. S7 depends on the capability map of the editor and generator.

## 5. Measuring strength

**Exists**
- `runCommandTick` needs no window; `ScenarioRun` runs controllers headless (`src/content/include/kr/content/scenario.hpp:107-133`).
- `KamReimagined-Server soak`: a real map with its controllers, `--seed --ticks --hash-every --dynamic-fog
  --bench-hash --log`, through the same host path as solo (`src/server/src/soak.cpp:71-83`, `:141-249`). It already
  reports median and max tick time, controllers included.
- Command log and replay by commands alone (`command_loop.hpp:42-46`); hand outcome and statistics (`world.hpp:211`,
  `:230`); default victory goals for lobby matches (`match_assembly.cpp:107-111`).

**Missing:** AI on non-mission hands (S1) and slot list in the headless options; stop on decided outcome; result record
(winner, length, army and economy time series, first attack, stalls, AI time per tick, refused commands); batch runner
over maps x seeds x swapped starts, one process per match in parallel; a score for timeouts; aggregation; a replay
viewer (designed in [replays.md](../../design/replays.md), phase 12).

**Method (Inf.).** Keep frozen baselines (a passive builder, the S5 rusher, the last accepted version). A change is
accepted on paired games with swapped starts: about 100 games give a 95 % interval near ±10 points, 400 near ±5. Track
economy metrics too (wares per minute, time to first soldier), which show regressions with far fewer games. Evolve
parameters only on one set of maps and confirm on others. Tick time was not measured here, so tournament throughput is
unknown: a one-hour game is 36 000 ticks; run `soak --bench-hash` with two AIs as the first step of S2.

## 6. Owner decisions

| # | Question | Recommendation |
|---|---|---|
| 1 | Difficulty levels? Deviation #10 says none | Change it: 3 levels by behaviour limits only, built last (S14) |
| 2 | May the AI know anything a human cannot (fog, resources, speed)? | No, at every level |
| 3 | Does the AI know the possible start locations (and who is where)? | What the lobby shows a human: locations and teams |
| 4 | AI group orders skip `blockPlayerOrders`; keep for skirmish AI? | No, same gate as a human |
| 5 | May the AI rush in the first minutes? | Yes, as one of several openings chosen by seed |
| 6 | Visible personalities in the lobby? | No: one `AI` slot (#84), style drawn from the match seed |
| 7 | Allied AI behaviour with a human ally | v1: defends the ally and joins attacks; no other coordination; no chat |
| 8 | Which matches must v1 support? | Build-mode maps first; fight mode later |
| 9 | What makes the AI good enough for 1.0? | It beats the frozen S5 rusher and the previous version clearly, and the owner loses some games to the top level |
| 10 | When can the owner first play against it? | Lobby slot early (S3), before strength work |

**Not verified:** BAR and AoE2 internals, the StarCraft survey text, Widelands pages beyond search extracts, sim tick
cost, recipe input counts, and whether market rates match our sim.
