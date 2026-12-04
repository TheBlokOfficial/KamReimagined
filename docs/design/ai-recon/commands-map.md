# AI as a player: commands, gap, state

Pinned to `main` 975770d6386e6cd7780c78d2b51d9b1e69b3d656 (2026-12-04). Input for rewriting ADR-0030
(deviation #10, `docs/design/deviations.md:84-102`). Facts cite code; "Inference" marks my reading.

## 1. Existing commands and their path

**Definition.** `Command` is a `std::variant` of 34 structs, `src/sim/include/kr/sim/command.hpp:262-269`; the index
is part of the codec (`command_codec.hpp`), append-only. `IssuedCommand{hand, command}` at `command.hpp:275`.

**Hand and validation.** `World::enqueue(hand, cmd)` (`world.cpp:816`) only pushes to `m_pending`. At step 11 of
`tick()` the queue is stable-sorted by hand (`world.cpp:994-1007`), then `apply(hand, c)` re-validates each command
(owner == hand, alive, type allows). Group orders need `mayOrderGroup` (`group_order.cpp:471`): owner, alive and
`acceptsGroupOrder(ctx, orderSourceOf(controller))`. `HandController{Human, Ai}` (`group_order_gate.hpp:11`) is saved
state, set by `World::setHandController` (`world.hpp:131`); it only changes the gate (`OrderSource::Ai` vs `Player`).
Any hand may be enqueued for; nothing checks who is the caller.

| Group | Commands (payload) | Fog gate in sim |
|---|---|---|
| Group orders | OrderGroupWalk{group,tile,dir?}, Halt, Formation{turnSteps,rowDelta}, AttackUnit{group,unit}, AttackHouse{group,house}, Storm, Feed, Split{group,single}, Link{group,target} | AttackUnit: target must be seen (`world.hpp:592`, uses `fog().isVisible`); AttackHouse: `knowsHouse` (`world.hpp:598`), gone-but-remembered house becomes a walk; Walk: any unexplored tile ok |
| Plans | PlaceHousePlan{type,x,y}, RemoveHousePlan{tile}, AddFieldPlan{kind Road/Corn/Wine,tile}, RemoveFieldPlan{tile}, SetRepair, DemolishHouse | plans rechecked when visible (`world.hpp:1407`) |
| Production | SetWareOrder{house,slot,delta}, SetWareDistribution{ware,house,value}, SetWoodcutterMode, SetClosedForWorker | none |
| School | SchoolEnqueue{house,unitType,count,moveTo}, SchoolRemove, SchoolMove, SetUnitChoice{School/Barracks,type} | none |
| Barracks | EquipWarriors{house,unitType,count<=100}, SetRallyPoint{house,tile}, SetBarracksRecruitAccept, SetHouseAccept{house,ware,accept,all}, SetHouseTakeOut | rally tile needs `fog().isVisible` (`barracks.cpp:93`) |
| Market, delivery | SetMarketWares, SetMarketAmount, SetDeliveryMode | none |
| Terrain edit | SetVertexHeight, AdjustVertexHeight, SetVertexKind | hand `kNoHand`, editor only |

**Travel from input.** `game_input.cpp` (e.g. :382, :632, :842, :888, :1070, :1083) calls
`GameSession::enqueue(hand, cmd)` (`game_session.hpp:70`) which appends to `m_issued` (voices) and
`World::enqueue`. The scenario script does the same through `issueDueOrders` -> `world.enqueue`
(`scenario_run.cpp:8-34`), called from `ContentScenarioDriver::beforeTick` (`content_scenario_driver.hpp:23`).

**Delay.** There is no delay layer today. A command enqueued between ticks applies at step 11 of the next tick and
acts on units from the tick after (`world.hpp:69-71`, `sim.md:41-43`). `game-map.md:83` plans `T + delay` in `game`
with `net` handing commands over; not built. Inference: the AI "1-2 ticks later" of #10 is this existing latency, plus
any delay queue added with multiplayer.

**Replay record.** `GameSession::simulateTick` (`game_session.cpp:67-77`): `m_driver->beforeTick`, `beforeTick(world)`,
`content::appendCommandLog(world, m_commandLog)` (records `world.pendingCommands()` per tick, `save_file.hpp:63-66`),
`world.tick()`. So every command in the queue at that moment, whatever its source, is logged.

**Where the AI controller would be called.** In `simulateTick` right next to `beforeTick(m_world)` (line 71),
before `appendCommandLog` (line 73): the controller reads `m_world`, calls `m_world.enqueue(hand, cmd)`. The same seam
exists headless in `ScenarioRun::advance` (`scenario_run.cpp:48-53`, `issueDue` before `world.tick()`).
Both loops are separate copies of "issue, then tick".

## 2. Gap per classic AI action (ADR-0030, S1a to S12)

Legend: OK = existing command; NEW = new command; human = a human can also use it.

| AI action (slice) | Existing command | Gap |
|---|---|---|
| Walk group to defence position, return after pursuit (S1b, S2) | OrderGroupWalk | none. AI gate: `OrderSource::Ai` still applies |
| Fill position: re-sort, 1-man split-link, formation (S1a) | OrderGroupSplit, OrderGroupLink, OrderGroupFormation, Walk | none (Link/Split exist as UI commands) |
| Retaliate: attack unit / house (S2) | OrderGroupAttackUnit, AttackHouse | none; fog gate applies (see reads) |
| Attack waves, targets 0 to 3 (S3) | AttackHouse, AttackUnit, Walk | none. Remake "any house" target is a pick by the AI over known houses |
| Attack with `ignoreFog` (S7) | AttackHouse | Gap: human orders are fog-gated; `ignoreFog` (campaign AI knows the map) cannot be expressed. Needs a decision: the AI controller gets the same explored map (`exploreAll`, `world.hpp:151`) per hand, no new command |
| Barracks demand and equipping (S4) | EquipWarriors{house,type,count}, SetRallyPoint | none. Remake's 10-draw type pick moves into the controller (not in sim) |
| Feeding army (S4) | OrderGroupFeed | none |
| Peacetime gate (S4) | none needed | controller logic |
| Mayor: school training citizens, serfs, builders, recruits (S8) | SchoolEnqueue, SetUnitChoice, SchoolRemove | none |
| Gold gate, auto repair (S8) | SetRepair | none |
| Weapon orders to smithies and workshops (S9) | SetWareOrder{house,slot,delta} | none (delta, so the AI needs the current order read) |
| Town build loop, plan cap (S10) | PlaceHousePlan | none; human may place only by what it sees; ADR "bounded placement by seed houses" is controller logic |
| Road to nearest house (S10) | AddFieldPlan{Road,tile} | none |
| Farm and vineyard fields (S11) | AddFieldPlan{Corn/Wine,tile} | none |
| Store ware flow, accept toggles (S11) | SetHouseAccept, SetHouseTakeOut, SetWareDistribution | none |
| Watch towers (S12) | PlaceHousePlan | none |
| Road shortcuts (S12) | AddFieldPlan{Road} | none |
| Demolish blocking plans or houses | RemoveHousePlan, DemolishHouse | none |

**Result.** No missing command for the classic AI by this reading. Missing commands: 0 hard; 1 decision
(fog knowledge for `ignoreFog`, solved by `exploreAll` per hand, not a command). Inference: confirm against the
research (`docs/research/kam-remake/ai-*.md`) that no AI order bypasses the gate (e.g. attacking a house the hand does
not know); I did not re-read these.

**World reads the AI needs and their public queries**

| Read | Public, fog-bound query today |
|---|---|
| Own groups, members, order, owner | `World::groups()`, `units()` (const pools, `world.hpp:483-484`); own data, no fog needed |
| Own houses, type, stock, orders, workers | `houses()` (`world.hpp:305`), `houseTypes()` (`:302`), `handStats(hand)` (`:211`) |
| Enemy unit visible | No `knowsUnit`. Existing: `FogState::isVisible(hand, tile)` (`fog.hpp:148`), used by combat; ADR-0030 asks for `knowsUnit`: missing, to add as a const query |
| Enemy house known | `FogState::knowsHouse(hand,id,house,types)` (`fog.hpp:169`), `seenHouses(hand)` (`:161`), `seenHouseAt` (`:173`) |
| Terrain, objects, roads, fields as seen | `World::seenVertices`/`seenTiles` (`world.hpp:274`, `fog.hpp:181`); `SeenTerrainView` in `game` |
| Explored tile | `FogState::isExplored` (`fog.hpp:141`) |
| Walk reachability | `canOrderWalk(group,tile)` (`world.hpp:580`) |
| Build site validity | the sim validates on apply; no const "can place here" query found (not checked in depth): Inference: likely needs a read query shared with the build cursor (`game/build_cursor.hpp`) |
| Rally tile ok | `canSetRallyPoint` (`barracks.cpp:77`, member of `World`) |
| Threat events (attacks on me) | `World::lastEvents()`, `HandAttacked{owner,kind,tile}` (`world_event.hpp:247`) and `GameSession::frameEvents` per tick; a controller called every tick sees each tick's events if it reads after each `tick()` |
| Hand outcome, tick | `tickCount()` (`world.hpp:244`), HandWon/HandLost events |

The read rule "same fog-bound queries as a human" is not enforced: `World` exposes all pools const. Boundary by
convention or by a narrower `PlayerView` class (decision for the ADR).

## 3. State, save, module placement

**Dependency graph.** `docs/architecture/overview.md:42-56`: `net`, `content` depend on core+sim(+data); `game` on all.
A new module `ai` (deps `core`, `data`, `sim`, read-only world + `Command`) sits beside `content`, below `game`; `game`
and `tools/headless runner` depend on it. A new edge for `game`/`tools` needs the ADR (overview.md:58). It must not
depend on `content` unless the mission `AiSetup` parser lives there: Inference: `content` produces `AiSetup`, passes
it to the controller as plain data (as `game` does for the scenario driver).

**Save.** Container `krsave` (`save_file.hpp:18-74`): header, session, startSnapshot, commandLog, world; version
`kSaveContainerVersion = 1`, `kWorldSaveVersion = 85` (`world_save.hpp:20`). Controller state is not world state, so
it goes into a new block in `SaveFile`/`SaveSession` (container version bump, a keyed block per hand), not into the
world blob. `GameSession::restoreHistory` (`game_session.hpp:128`) is the pattern for restoring a session-side item.
Replay from `startSnapshot` + `commandLog` does not run the AI at all (its commands are in the log): this is the point
of the model, and it removes the "replay re-runs the AI" rule from ADR-0030.

**Fate of ADR-0030's sim-side pieces**

| ADR-0030 piece | Becomes |
|---|---|
| Slot 15c in the tick, outbox at step 11, absent from the command log | Dropped. Commands go through `enqueue`, appear in the command log |
| `AiState` saved and hashed in the world, world save bump | Controller state in the session save block; not hashed (the sim hash covers only world state; the AI is not deterministic by contract, #10) |
| `RngDomain::Ai`, 10-draw pick | Not in sim; the controller owns its own RNG (seeded, saved in its block). Replay does not need it |
| Distance integer function, ordering ties | Optional now; kept only for stable tests of the controller |
| `AiView`, `tools/` include check | `ai` module deps enforce the boundary through CMake; fog-bound reads via `sim` queries (add `knowsUnit`, optionally a narrower view) |
| Scenario `players[].ai` (defence, attacks) | Scenario declares the controller kind and its `AiSetup`; the headless runner builds it |
| `aiAttacksFired` expectation | Observable from the log: count `OrderGroupAttackUnit/House` commands of the hand, or a controller counter exposed to the scenario expectation |
| `HandController::Ai` in world state | Stays, for the `OrderSource::Ai` gate (group-order rules unchanged); set from setup |
| Human-hand set in match setup, `chooseLocalHand` | Same, it decides which hands get a controller (`game`, not in sim) |

**Headless scenario runs (ADR-0017).** `ScenarioRun::advance` (`scenario_run.cpp:48`) runs `issueDue` then `tick()`;
the controller call is inserted between them: `for each controller: controller.update(world, tick); then
world.tick()`. The runner and `GameSession::simulateTick` should share one "issue, then tick" function so both
call the same controllers; today they are copies. Because the AI is not part of the world, scenario expectations must
run with the same controller list: scenario seed + controller RNG seed give a reproducible run. Checking replay
equality there means: record the log with the AI, then replay without it, which is the intended test. `content`
cannot link `ai` without a new edge; the runner (`tools`) or `content` scenario loader takes a controller factory
passed by `game`/tool (dependency injection, no global).

## Headlines

- Missing commands: 0 hard (every classic AI action maps to an existing command); 1 gap: no `knowsUnit` read query.
- Structural: no command delay exists yet (next-tick apply only); issue-then-tick is duplicated in `GameSession` and
  `ScenarioRun` and should be unified before the controller call lands.
- New module `ai` (core, data, sim) beside `content`; its saved state is a new `krsave` block, not world state.
- ADR-0030 pieces dropped: slot 15c, outbox, hashed `AiState`, `RngDomain::Ai`, `tools/` include check.
