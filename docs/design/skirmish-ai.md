# Skirmish AI (phase 12)

Status: **draft**, not reviewed, no ADR. Input: [skirmish-ai research](../research/tech-stack/skirmish-ai.md),
[strategy.md](strategy.md), [ADR-0030](../decisions/0030-enemy-ai.md) and its
[review](reviews/0030-ai-as-player-review.md), [ADR-0041](../decisions/0041-match-loop-and-multiplayer.md),
[ADR-0054](../decisions/0054-scope-of-1-0.md). Signatures under "exists" were read in the code; every other signature is
a proposal. Numbers are starting values for tuning, none measured.

## Direction

**Goal.** A computer player worth playing against in a skirmish, on any map, with no per-map settings.

**Shape.** Layered managers over `sim::PlayerView`: a demand-based economy, a town layout planner, army production,
army control, attack and scouting, coordinated through one blackboard. The first minutes follow a data opening book.
Parameters live in data files and are tuned by AI-against-AI matches. A manager re-plans from the current state, so it
recovers from raids and unfamiliar ground, where a script stalls.

**Fairness.** The AI gives orders through the same `sim::Command` queue, validation and delay as a person
([#82](deviations.md#d82)). No fog, resource or speed cheat: a skirmish hand never gets `setFogKnowsAll`, and it reads
nothing a person at its seat could not see. It passes the same group-order gate as a person.

**Rejected.**
- Scripted build orders with rules: simple and predictable, but breaks on odd terrain and after losses.
- Online plan search or forward simulation: needs a second economy and combat model that drifts from `sim`, and a CPU
  budget the frame thread does not have. A small combat estimator for attack and retreat is the one later exception.
- Resource or speed bonuses, or full map knowledge, as difficulty: a person cannot read or counter them.
- Extending `ClassicController`: it plays `SET_AI_*` data (positions, scripted attacks) and has no economy. Its threat
  response and target choice move to shared helpers.
- Learning during play: not reproducible, and tournaments give the same tuning offline.

## Proposed, waits for the owner

| Proposal | Detail | Recommendation |
|---|---|---|
| Three difficulty levels, by behaviour limits only | Manager periods, reaction delay, commands per tick, economy size cap, attack thresholds, features off (counters, retreat, several fronts). Changes recorded deviation [#10](deviations.md#d10) ("no difficulty levels"), and [#84](deviations.md#d84) needs a level next to its one `AI` slot kind | accept, build last (S17) |
| The AI may rush | A style (opening and weights) is drawn from the match seed; rushing is one style. Without peace time the rush wins (`strategy.md`), so every style also needs early defence | accept; no visible style picker |
| Allied AI, first version | Defends the ally and joins the ally's attacks; no requests, ware sharing or chat | accept |
| Lobby AI slot early | Right after the AI plays a whole match (S8), before strength work | accept |

## Modules

No new module and no new edge ([overview.md](../architecture/overview.md)).

| Module | DEPS (unchanged) | Change |
|---|---|---|
| `sim` | core, data | `PlayerView` reads |
| `data` | core | parameter structs and parsers |
| `ai` | core, data, sim | `SkirmishController` and managers in `src/ai/src/skirmish/` |
| `content` | core, data, sim | skirmish setups in match assembly, parameter loading, scenario vocabulary |
| `host` | core, data, sim, ai, content, net | controller creation, combined restore factory |
| `server` | core, data, sim, ai, content, net, host | headless AI match and result record |
| `menu`, `game`, `net` | as today | `AI` lobby slot |

## Controller, blackboard, managers

**Exists:** `ai::Controller` (`update(const sim::PlayerView&, CommandSink&)`, `kind`, `setupVersion`, `saveSetup`,
`stateVersion`, `saveState`, `restoreState`), `ControllerFactory`, `restoreController`
(`src/ai/include/kr/ai/controller.hpp`), `kClassicControllerKind = 1`, `host::makeControllers`
(`src/host/src/controller_set.cpp`).

**Proposed** (`src/ai/include/kr/ai/skirmish_controller.hpp`, namespace `kr::ai`):

```cpp
inline constexpr std::uint32_t kSkirmishControllerKind = 2;

class SkirmishController final : public Controller {
public:
    SkirmishController(data::AiSkirmishSetup setup, std::shared_ptr<const data::AiSkirmishParams> params);
    // + the Controller overrides
};
```

`data::AiSkirmishSetup` is the stable assignment record: `style`, `level`, `startLocations` (position and team, as the
lobby shows them) and `ownLocation`. Match assembly draws `style` from the match seed, so a controller restarted without
its state keeps it. Start locations come through the setup because `World` does not hold them.

Internal to `ai` (`src/ai/src/skirmish/`):

```cpp
enum class Posture : std::uint8_t { Open, Boom, Defend, Attack };

struct Intent {                 // a sent command not yet visible in the view (ADR-0041 point 10)
    std::uint32_t key = 0;      // what it was meant to achieve
    std::uint32_t deadline = 0; // tick after which it expires and is planned again
};

struct Blackboard {             // saved; each field has one writer
    Posture posture = Posture::Open;               // Strategy
    ArmyTarget army;                               // Strategy: soldiers per minute by group type, size
    std::vector<HouseDemand> houses;               // Economy: type, count, priority
    std::vector<WorkerDemand> workers;             // Economy, Planner, ArmyProduction: append and take
    std::vector<Sighting> sightings;               // Intel: type, tile, hand, tick seen
    std::vector<Threat> threats;                   // Intel
    std::optional<AttackPlan> attack;              // Attack
    std::vector<GroupRole> roles;                  // ArmyControl: group -> Guard, Reserve, Strike, Scout
    std::vector<Intent> intents;                   // all, through issue()
};

struct Context {
    const sim::PlayerView& view;
    const data::AiSkirmishParams& params;
    const data::AiSkirmishSetup& setup;
    Blackboard& board;
    CommandBudget& commands;    // wraps CommandSink; issue() returns false when the tick's budget is spent
};

class Manager {
public:
    virtual ~Manager() = default;
    virtual void run(Context& context) = 0;
    virtual void save(core::BinaryWriter& out) const = 0;
    [[nodiscard]] virtual bool load(core::BinaryReader& in) = 0;
};
```

| Manager | Period (ticks) | Does | Own state besides the blackboard |
|---|---|---|---|
| Intel | events every tick, rescan 50 | sightings with age, threat list | none |
| Strategy | 100 | posture, army target, style weights | posture timers |
| Economy | 100 | house demand, ware distribution, weapon and market orders | stall counters |
| Planner | 50 | placement, roads, fields, plan cap | layout reservations, road queue, search cursor |
| Workforce | 50 | school queue: serfs, builders, house workers, recruits | none |
| ArmyProduction | 27 | composition, equip, rally point | equip clocks |
| ArmyControl | 10 | group roles, threat response, guard posts, feeding orders | group assignments |
| Attack | 27 | strength estimate, assembly, target, retreat | stage, route |
| Scout | 50 | visits start locations, then holds crossings | visit order |
| Upkeep | 50 | repair, demolish exhausted mines | none |

An opening book is a data list of steps (place, train, order, equip) that Planner and Workforce consume before economy
demand takes over. A step already satisfied is skipped, so a controller started mid-match carries on.

**Economy.** Start from the wanted soldiers per minute, walk the recipes (`inputs`, `outputs` in
`assets_src/houses/houses.json`) back to houses per type, add builder, serf and school upkeep, and demand the largest
deficit whose prerequisite (`releasedBy`) is unlocked. Production rates start from the measured counts in
`tools/market_ratios/main.cpp` and are checked against `HandStats` in headless runs. TODO: recipe input amounts and
whether those rates match our sim (not verified).

**Layout.** A walking-distance field from the storehouse; reservations at the start for mines, quarry face, woodland,
a farm block and a military district; candidates scored by road distance to supplier, consumer and store, resource
yield and narrowed passages. A candidate is taken only if the house plan check passes and a road can reach its
entrance. Roads use A* preferring existing road; open plans are capped by the number of builders.

**Attack.** Attack when own strength is at least `k` times the estimate for the target (aged sightings plus an
allowance for the unseen: unseen is never zero), the food level is high and the force is assembled; retreat below a
second threshold. Guards stay home. Strength uses type stats and member counts, not enemy hit points.

## Missing PlayerView reads

**Exists** (`src/sim/include/kr/sim/player_view.hpp`): tick, `isExplored`, `isVisible`, `knowsUnit`, `knowsHouse`,
`isEnemy`, `isAlly`, own units, groups and houses, known enemy units and houses, `houseCellDistance2`, group queries,
`forEachAttackOnOwn`, `unitTypes`, `isBarracks`, `barracksEquips`, `equipCost`, `aiRandom`.

**Proposed**, each limited to what a person sees:

```cpp
[[nodiscard]] std::int32_t mapWidth() const noexcept;   // Terrain::width
[[nodiscard]] std::int32_t mapHeight() const noexcept;  // Terrain::height
// World::playerTile: empty ground on an unexplored tile.
[[nodiscard]] SeenTile tile(TilePos tile) const noexcept;
// World::seenVertex, none while unexplored (seenVertex itself answers live there).
[[nodiscard]] std::optional<SeenVertex> vertex(TilePos vertex) const noexcept;
// Capability bits, 0 while unexplored.
[[nodiscard]] std::uint16_t capabilities(TilePos tile) const noexcept;
// sim::checkHousePlan and canPlanField with WorldBuildInputs for this hand.
[[nodiscard]] HousePlanCheck checkHousePlan(std::uint8_t type, std::int32_t x, std::int32_t y) const noexcept;
[[nodiscard]] bool canPlanField(TilePos tile, PlanKind kind) const noexcept;
[[nodiscard]] std::optional<PlanKind> ownPlanAt(TilePos tile) const noexcept;
[[nodiscard]] EntityId<House> ownHouseAt(TilePos tile) const noexcept;
[[nodiscard]] const data::HouseTypeTable& houseTypes() const noexcept;
[[nodiscard]] bool houseUnlocked(std::uint8_t type) const noexcept;
[[nodiscard]] const HandStats& stats() const noexcept;
[[nodiscard]] HandOutcome outcome() const noexcept;
[[nodiscard]] std::uint8_t wareDistribution(std::size_t row, std::size_t slot) const noexcept;
void forEachHouseStruckOnOwn(const std::function<void(const HouseStruck&)>& visit) const; // attacker only if known
void forEachKnownAllyUnit(const Visitor<Unit>& visit) const;
void forEachKnownAllyHouse(const Visitor<House>& visit) const;
[[nodiscard]] std::optional<KnownHouse> knownHouse(EntityId<House> id) const noexcept; // type, position, hand
```

**Leak to close.** `forEachKnownEnemyHouse` passes the live `const House&` (stocks, orders, school queue), also for a
house only remembered in dynamic fog. The skirmish AI reads enemy houses as `KnownHouse` (remembered look) and enemy
units only for type, hand and position.

**Capability map.** [editor-generator.md](editor-generator.md) "Tile identity" lists house, field, vineyard, iron or
gold mine, road and walkable. The planner also needs stone, coal and tree or plantable ground. It is a per-tile query
without a cache in `sim`; the planner caches only within one run.

No command is missing. Civilians take no move order, so scouting uses warriors.

## Scheduling and CPU budget

Controllers run on the authority only, after each tick, in hand order, on the frame thread (`host::runControllers`).

- A manager is due when `(tick + aiIndex * 7) % period == 0`, `aiIndex` counting AI hands, so hands do not peak together.
- One heavy manager (Economy, Planner, Attack) per hand per tick, in that order; a deferred one stays flagged.
- Caps are counts, never time: 64 placement candidates, 4096 A* nodes and 8 commands per hand per tick. A longer search
  keeps its cursor and continues next tick. Excess commands wait.
- Iteration is by slot or tile index, ties by distance then index; integer or fixed-point only; no hashed-container
  order, wall clock or addresses. Randomness is `view.aiRandom(subject, salt)`, which keeps no state.
- Target, to be measured: all AI hands together under 5 ms in the median tick and 20 ms in the worst (a tick is 100 ms).
  The harness reports it; the AI never reads it. First measure: `soak --bench-hash` with AI hands.

## Save and hash

AI state stays outside the world blob and `World::hashState`, in the existing save container parts
(`content::SavedController`: assignment `{hand, kind, setupVersion, setup}` and state `{kind, version, bytes}`).

- Setup bytes are `AiSkirmishSetup`; state bytes are the blackboard, every manager's state, deferral flags and search
  cursors. Anything affecting a later decision is saved or is a pure function of the current view.
- An unknown state version starts fresh from the setup and the current world.
- `restoreControllers` already requires `HandController::Ai`; the game and server factories must dispatch on `kind`
  (today `ai::classicControllerFactory`).
- A replay runs the logged commands without the AI. Determinism tests compare the command log and a `core::StateHasher`
  hash of `saveState()`.
- Parameter files are not rules data: they stay out of `rulesInputs` (`src/content/src/save_file.cpp`), so tuning does
  not invalidate saves, and clients never need them.

## Parameter files

| File (`assets_src/ai/`) | Content |
|---|---|
| `skirmish.json` | manager periods and caps, production rates, stock and food thresholds, attack and retreat ratios, unseen-army allowance by time, plan cap |
| `openings.json` | named opening books: ordered steps |
| `styles.json` | per style: opening, economy, defence and attack weights, army composition, draw weight |
| `levels.json` | the difficulty limits, if accepted |

Parsed in `data` (`data::AiSkirmishParams`, `parseAiSkirmish`, `readAiSkirmish`, like `data::readAiTactics`), loaded by
`content` beside `ai/tactics.json` and listed for copying in `src/app/CMakeLists.txt`. Integers only, ratios in percent.
An unknown key or missing field is an error. A match uses one parameter set; the harness can give each side its own.

## Strategy rules

| Rule (`strategy.md`) | Manager | Parameters |
|---|---|---|
| Without peace time the rush wins | Strategy, ArmyProduction | early defence size and deadline; rush opening |
| Classic peace time gives one decisive battle | none: peace time is out of scope (ADR-0041 point 5) | - |
| Unknown positions force splitting over passages | Attack | maximum fronts, group size per front, route variation |
| Small scout guards at crossings show time and size of an attack | Scout, Intel | guard size, number of posts |
| Hidden cavalry against archers | ArmyControl, Attack | hold distance beyond enemy sight, trigger on seen archers |
| Pikemen against cavalry | ArmyProduction | counter shift by seen cavalry share. TODO: figures in unit data |

## Tournament harness

**Exists:** `runCommandTick` and `ScenarioRun` run controllers without a window; `KamReimagined-Server soak` plays a
real map with its controllers (`--seed --ticks --hash-every --dynamic-fog --bench-hash --log`,
`src/server/src/soak.cpp`); hand outcomes and `HandStats`; default victory goals in lobby matches.

**Missing:**
- `soak` options to put AI in chosen map locations with a style, level and parameter directory, and to stop at a
  decided outcome.
- A result line per match: map, seed, locations, parameter set, winner, length, score at timeout, first soldier, first
  attack, stall ticks, wares and soldiers over time, refused or expired intents, AI time per tick.
- `tools/ai_tournament.ps1`: maps x seeds x swapped starts, one process per match in parallel, aggregated report.

**Strength.** Paired games with swapped starts against frozen baselines: a passive builder, the S7 rusher and the last
accepted version (frozen as executable plus parameters). About 100 games give a 95 % interval near ±10 points, 400 near
±5. Economy measures (wares per minute, time to first soldier) show regressions with far fewer games. Parameters are
evolved on one map set and confirmed on another.

**Good enough for 1.0** (proposal): beats the S7 rusher and the previous version clearly, and the owner loses some
games to it.

## Tests

- Determinism: two runs with the same seed give the same command log and state hash.
- Save and load mid-match: the loaded run issues the same commands as the continuous one, including mid-search.
- No leak: unexplored tiles, vertices and capabilities read empty; a remembered enemy house gives its remembered look.
- Parsers of the parameter files, and the codec of setup and state.
- Scenario files (`players[].ai` with a skirmish kind): the AI completes its opening by a tick; it issues nothing for a
  lost hand.
- `[slow]`: two AI hands on a small map reach a decided outcome within a tick limit, the loser having soldiers.
- The existing rule that `src/ai` never includes `kr/sim/world.hpp` stays.

## Slices

Read/write are estimated lines. S1-S7 give a whole match, played badly, with the harness early.

| # | Goal | Module | Files | Read/write | Needs |
|---|---|---|---|---|---|
| S1 | Reads for building: map size, tiles, placement, plans, unlocks, stats, outcome, `KnownHouse` | sim | `player_view.hpp/.cpp`, test | 500/250 | - |
| S2 | Setup, parameter structs and parsers, first data files | data | `ai_skirmish.hpp/.cpp`, `assets_src/ai/*.json`, test | 300/250 | - |
| S3 | Controller skeleton, scheduler, save codec; skirmish hands without the fog flag; factory | ai, content, host | `skirmish_controller.*`, `world_assembly.cpp`, `match_assembly.cpp`, `controller_set.cpp` | 600/300 | S1, S2 |
| S4 | Headless AI match with outcome stop and result line | server | `soak.cpp`, `main.cpp` | 350/200 | S3 |
| S5 | Opening book, spiral placement, roads, fields | ai | `skirmish/planner.cpp`, `openings.json`, scenario | 450/300 | S3 |
| S6 | School queue, feeding, repair | ai | `skirmish/workforce.cpp`, `skirmish/upkeep.cpp` | 300/200 | S5 |
| S7 | Weapon orders, equip, one wave at a start location, threat response: **whole match, badly** | ai | `skirmish/army.cpp`, shared threat helpers | 500/300 | S4, S6 |
| S8a | `AI` slot kind: request, assembly, host, protocol version | content, host, net | `match_request.hpp`, `match_assembly.cpp`, `lobby_maps.hpp`, messages | 500/200 | S7 |
| S8b | `AI` row in the lobby | menu, game | lobby screens | 400/200 | S8a |
| S9 | Demand-based economy and recovery after losses | ai | `skirmish/economy.cpp` | 450/300 | S7 |
| S10a | Capability query | sim | `player_view.*`, test | 300/150 | S1 |
| S10b | Layout planner: distance field, reservations, scoring, A* roads | ai | `skirmish/planner.cpp`, `layout.cpp` | 500/300 | S9, S10a |
| S11 | Tournament runner and statistics | server, tools | `ai_tournament.ps1`, `soak.cpp` | 300/250 | S4 |
| S12 | Sightings and scouting | ai | `skirmish/intel.cpp`, `scout.cpp` | 300/300 | S7 |
| S13 | Composition, counters, weapon ratios | ai | `skirmish/army.cpp` | 350/250 | S12 |
| S14 | Attack planner: estimate, assembly, retreat, fronts | ai | `skirmish/attack.cpp` | 400/300 | S12 |
| S15 | Guard posts, watch towers, allied defence and joint attacks | ai, sim | `skirmish/army_control.cpp`, ally reads | 450/300 | S14 |
| S16 | Styles, openings, parameter evolution | ai, tools | `styles.json`, tournament script | 300/250 | S11, S14 |
| S17 | Difficulty levels, if accepted | ai, menu | `levels.json`, lobby | 300/200 | S16, S8b |

S8a may start after S3 if the lobby is free; it becomes playable only with S7. S1 and S2 are independent.

## Open

- Terrain before exploration: the AI plans only on explored ground. TODO: check whether the lobby map preview already
  shows a person more; if so, the same view may be given to the AI.
- Not measured: AI and sim time per tick, tournament throughput.
- ADR work at review: this note extends ADR-0030 with the skirmish controller and the `PlayerView` reads; save-part
  contents and the harness go with it.
