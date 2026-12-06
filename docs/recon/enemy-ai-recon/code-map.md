# AI recon: code map of `src/` for the enemy AI (deviation #10)

Pinned to commit `24fb8e5` (main, clean). Never updated. Verified by reading the files cited; "not verified" marks gaps
(the slice hit its context budget: unit.hpp field detail, scenario vocabulary and `game_input` mapping were only skimmed).

## 1. How a hand acts on the simulation

**One path.** All state change from outside is a `sim::Command` (`std::variant`, 34 alternatives, append-only because of
the codec) in `src/sim/include/kr/sim/command.hpp:262-269`. It is enqueued with the issuing hand:
`World::enqueue(std::uint8_t hand, const Command&)` (`world.hpp:123`, `world.cpp:814`, pushes `IssuedCommand{hand, cmd}`
onto `m_pending`; `pendingCommands()` `world.hpp:126`). `enqueue(cmd)` without a hand is `kNoHand`=255, for terrain edits
only; group orders without a hand are rejected (`world.hpp:116-118`).

**Commands a hand has** (all validated by `World::apply(hand, cmd)`; an invalid one is silently dropped, no feedback):

| Area | Commands |
|---|---|
| Army | `OrderGroupWalk{group,tile,optional dir}`, `OrderGroupHalt`, `OrderGroupFormation{turnSteps,rowDelta}`, `OrderGroupAttackUnit{group,target}`, `OrderGroupAttackHouse{group,house}`, `OrderGroupStorm`, `OrderGroupFeed`, `OrderGroupSplit{group,single}`, `OrderGroupLink{group,target}` |
| Build | `PlaceHousePlan{type,x,y}`, `RemoveHousePlan{tile}`, `AddFieldPlan{kind Road/Corn/Wine,tile}`, `RemoveFieldPlan`, `SetRepair`, `DemolishHouse` |
| Production | `SetWareOrder{house,slot,delta}` (delta, clamped 0..999), `SetWoodcutterMode`, `SetClosedForWorker` (toggle), `SetWareDistribution{ware,house,value}` |
| People | `SchoolEnqueue{house,unitType,count,moveTo}`, `SchoolRemove`, `SchoolMove`, `SetUnitChoice{School/Barracks,type}`, `EquipWarriors{house,unitType,count<=100}`, `SetRallyPoint{house,tile}`, `SetBarracksRecruitAccept` |
| Trade/stock | `SetMarketWares`, `SetMarketAmount`, `SetDeliveryMode`, `SetHouseAccept`, `SetHouseTakeOut` |

**Tick entry.** Commands apply at tick step 11 (after units and projectiles), in canonical order: by hand, then issue
order, `kNoHand` last (`docs/architecture/sim.md:41-44`). A command issued for tick T acts on units from T+1. Tick order
table: `sim.md:15-34` (groups 6, units 7, houses 8, schools 9, projectiles 10, visibility 10a reserved, commands 11,
sweep 12, passability 13, builder assignment 14, logistics 15, objectives 15a / triggers 15b reserved).

**Where non-human commands already come from beside `sim`.** `game::GameSession::simulateTick` (`game_session.cpp:66-96`)
runs `m_driver->beforeTick(world)`, then the caller's `beforeTick(world)`, then `appendCommandLog(world, log)`, then
`world.tick()`. `ContentScenarioDriver::beforeTick` calls `m_run.issueDue(world)` (`game/src/content_scenario_driver.hpp:23`,
`content/src/scenario_run.cpp:18,30`: `world.enqueue(hand, cmd)` for scripted orders). So an AI is the same shape: a
function `(const World&, hand) -> commands`, run before each tick, enqueuing under its hand. Every command lands in the
log (`content/save_file.hpp:56-72`, codec `sim/command_codec.hpp`), so replay needs no AI re-run if the AI's output is
logged (the AI's own state must still be saved/hashed or recomputable: `sim.md:46-48`). Human input goes through
`game/src/game_input.cpp` -> `GameSession::enqueue(hand, cmd)` (`game_session.hpp:67`), always `m_options.localHand`.

**Module placement.** `overview.md:42-56`: `sim` lists "AI" and "skrypty misji" among its responsibilities (DEPS core,
data); `net` deps core, sim; `content` deps core, data, sim; `game` deps all. `sim.md:46`: "the tick has no AI or network
phase. An AI reads the view between ticks and enqueues for its hand". Three AI constraints from `sim.md:46-48`: every
peer runs the AI at the same tick boundary on synchronised state; commands enter canonical order under the AI's hand;
persistent AI state saved and hashed or recomputable. A new module needs an overview.md edge (ADR); inside `sim` it
needs no edge but must obey sim rules (no float, own RNG).

**Controller flag.** `sim::HandController { Human, Ai }` (`group_order_gate.hpp:11`); `World::setHandController` /
`handController` (`world.hpp:130-132`), saved and hashed, default Human for every hand. It only selects the order
source: `orderSourceOf` -> `OrderSource::Ai` (`group_order_gate.hpp:13`, `group.hpp:18`, `GroupOrderKind::Ai`). The gate
`acceptsGroupOrder` (`group_order_gate.hpp:28`): a melee group in a fight takes no player/AI/script orders, ranged do.
Nobody calls `setHandController(..., Ai)` today (grep: only `world_save.cpp:165`, `world.cpp:819`). `chooseLocalHand`
(`match_assembly.hpp:45`) already filters on `Human`, "only effective once mission hands get AI controllers".
Scenario JSON reserves a `controller` key as "unsupported" (`content/src/scenario_parse_world.cpp:89`).

**Existing AI hooks left in sim.** `passingByRange100(world, hand)` returns 0 for everyone, to be given AI hands by the
AI ADR (`combat_policy.hpp:83-85`, `combat_policy.cpp:104`; rule value `data/combat_rules.hpp:24`, `DetectRules::
passingByRange100` 0..2000, S11: idle AI melee units attack passers-by). `acceptsGroupOrder` AI branch exists.

## 2. Mission loader and AI data

**Raw script.** `data::readMission/parseMission` (`data/include/kr/data/mission_script.hpp:27-71`) gives every `!COMMAND`
with up to 6 int params, unknown commands kept, order preserved. So any `SET_AI_*`, `ADD_ATTACK`, `SET_DEFENCE_*` is
available as raw `MissionCommand` (`name`, `param(i)`); nothing interprets it except the below.

**Parsed (menu pass only), `content/src/map_locations.cpp:31-91`, `map_locations.hpp:25-40`.** `readMapLocations(commands,
locCount)` tracks `SET_CURR_PLAYER`; sets `LocationInfo.canBeHuman` (`SET_HUMAN_PLAYER`, `SET_USER_PLAYER`),
`canBeClassicAI` (`SET_AI_PLAYER`), `canBeAdvancedAI` (`SET_ADVANCED_AI_PLAYER`), colour, and `allied[from][to]`
(`SET_ALLIANCE`). Used by the menu (`menu/src/single_map_page.cpp`) and `map_catalog.cpp` (also `SET_MAX_PLAYER` -> locCount,
`SET_TACTIC` -> fightMode, `map_catalog.cpp:128-131`). It is a menu/lobby fact, never reaches `World`.

**Parsed into the world (`content/src/mission_terrain.cpp:169-271`, result `content/original_map.hpp`).** `SET_CURR_PLAYER`,
`SET_HOUSE`, `SET_STREET/STOCK/FIELD*/WINEFIELD*`, `SET_UNIT`, `SET_GROUP`, `SET_UNIT_BY_STOCK`, `SET_UNIT_FOOD`,
`SET_GROUP_FOOD`, `SEND_GROUP` (a march order of the last group, `original_map.hpp:74,230`), `SET_MAP_COLOR/RGB_COLOR`,
`ADD_GOAL/ADD_LOST_GOAL` (`MissionGoal`, `original_map.hpp:90`), `SET_ALLIANCE` (-> `World::setAlliance`),
`BLOCK_HOUSE/RELEASE_HOUSE/RELEASE_ALL_HOUSES`, `ADD_WARE`, `ADD_WARE_TO_SECOND`, `ADD_WARE_TO_LAST`,
`SET_HOUSE_REPAIR_MODE`. "Other commands are ignored" (`original_map.hpp:223-224`).

**Not parsed at all (verified by grep over `src/`: no hit):** every `SET_AI_*` parameter (build/recruit/defence/attack
settings), `ADD_ATTACK`, `SET_DEFENCE_*`/`ADD_DEFENCE_POSITION`, `SET_AI_*` start-of-AI values, `SET_AUTOBUILD`,
`SET_AUTO_ATTACK`/`SET_AI_CHARACTER`, `CENTER_SCREEN`, `CLEAR_UP`, `SET_NEW_REMAP`, block/release units/trades,
`ENABLE_*`. The per-hand controller is never set from a mission. Nothing is stored for AI settings anywhere: no
`AiSettings` struct, no attack-definition or defence-position list, no field in `World`, `OriginalMap` or save. Names
above are from the Remake research list and were not individually grepped except `SET_AI|DEFENCE|ATTACK|ADD_ATTACK` (no
hit outside the menu pass).

## 3. Army and economy reads available to an AI

All reads are public `const` accessors on `World` (`world.hpp`), iterate by slot (deterministic).

**Pools.** `units()` (`:460`), `groups()` (`:461`), `houses()` (`:282`), `housePlans()` (`:304`), `fieldPlans()` (`:305`),
`deliveries()` (`:402`), `fields()` (`:256`), `trees()` (`:238`). `Pool<T>`: `forEach` (includes dying), `forEachAlive`,
`isAlive(id)`, `get(id)`, `size()`, `slotCount()`, `idAt(slot)` (`pool.hpp:69-125`). `EntityId<T>` = slot + generation.
Spatial: `houseAt(tile)` (`:284`), `unitAt(tile)` (`:467`), `plansAt(tile)` (`:308`), `terrain()`, `passability()`,
`canGroupWalkTo(group, tile)` (`:550`), `closestTile`, `roadConnected(a,b)` (`:489`). No spatial index for "enemies near
tile X" is public: an AI scans `units()`/`houses()` itself.

**Group** (`sim/group.hpp:37-74`): `owner`, `direction`, `unitsPerRow`, `members` (vector of unit ids, `[0]` leader/flag),
`order` (`None/WalkTo/AttackUnit/AttackHouse/Storm`), `orderTile`, `orderKind` (`Player/Ai/Script/Mission/Halt`),
`manualFormation`, `offenders` (enemy warriors that engaged a member, in pick order, dead ones stay until prune),
`targetUnit`, `targetGroup`, `targetHouse`. Formation = row layout from `unitsPerRow`/`direction`; formation changes
only via `OrderGroupFormation`. Group reads: `groupOrderContext(id)` (`world.hpp:227`: ranged, inFight, stormGroup),
`groupInFight(world, group)`, `memberInFight`, `allMembersInFight`, `isRangedGroup` (`group_combat.hpp:12-18`),
`isRangedUnit`, `acceptsStorm`. **A group knows of enemies only through `offenders` (fight contact), `targetUnit`/
`targetHouse`; there is no "enemies seen near" list.** Members individually search with `findEnemy`
(`combat_detect.hpp:35`: tile square scan, melee/ranged ranges, random pick among candidates, warriors before civilians,
fog hook `fullyRevealed` in `combat_policy.hpp:28`, currently always true) every `enemyCheckDue` ticks.
Hostility: `World::alliance(hand, other)` (`:140`, asymmetric), `isEnemy(world, owner, other)` (`combat_policy.hpp:24`,
animals never).

**Unit** (`sim/unit.hpp:824+`): `owner`, `type`, `tile`, `next`, `direction`, `hitPoints`, `condition` (ticks to hunger),
`group`, `home`, `insideHouse/insideOf`, `foodRequested`, tasks (field detail not verified). `unitDefinitions()` gives
stats, step ticks, `houseMaxHealth`, combat traits; `houseTypes()`, `houseEconomy()` give data-driven slots/worker/
`trains`/`equips`/`resident`.

**Economy reads for a hand.**
- `handStats(hand)` (`world.hpp:199`, `hand_stats.hpp:42`): per house type `{quantity, wip, open}`, per unit type
  `{quantity, training}`, plus counters (citizensLost, warriorsLost, unitsKilled, housesBuilt/Lost/Destroyed, warfareProduced,
  `waresProduced[ware]`). The cheap census; `hasHousesOrUnits`.
- Stock: `House::stock[ware]`, `reserved`, `wareIn/wareOut/openDemand` per slot (`house.hpp:98-200`); `offeredWares(house,
  ware)` (`:396`) and `openDemand(house, ware)` (`:400`) are the net-of-reservation reads. A hand's store stock is the sum
  over its `Done` houses of the store type; no per-hand aggregate exists.
- Workers: `idleWorkers(hand, type)` (`:205`, serfs/builders waiting).
- Build rules: `houseUnlocked(hand,type)` (`:153`), `houseLock`, `checkHousePlan(world, WorldBuildInputs{world}, hand, type,
  x, y).valid` and `canPlanField(...)` (`build_query.hpp:75-82`), the exact test the plan command runs (`revealed()` hook
  there is the fog seam; default true). School: `schoolQueue`, `trainingStart`; barracks: `recruits`, `rallyPoint`;
  `unitChoice(hand, chooser)` (`:168`), `wareDistribution(...)`, `canSetRallyPoint(house,tile)` (`:288`).
- Plans: `HousePlan{hand,type,x,y,builder}`, `FieldPlan{hand,kind,tile,builder}` (`plan.hpp`), builder-linked by sim.
- Goals/outcome: `goals(hand)`, `handOutcome(hand)`, charts (`handChart`).
- Events: `lastEvents()` (`:666`, `UnitDied`, `GroupDied`, `HouseDamaged`, `HouseDestroyed`, `HouseStruck`, plan events...;
  `world_event.hpp`), cleared at tick start, not state; an AI may read them between ticks but they must not be its only
  memory (a load drops them).

## Fog-of-war coupling (`docs/design/fog-of-war.md`)

- Fog is not in `sim` yet. `fullyRevealed` (`combat_policy.cpp:21`) and `BuildQueryInputs::revealed` are always-true
  stubs. Design: `isExplored(hand,tile)`, `isVisible(hand,tile)` and last-seen memories (`seenHouses`), read-only,
  allies-aware, slot 10a.
- Fog note says (`fog-of-war.md:88-89`): "Fog binds the AI through the same queries (#12); a mission flag lets campaign AI
  ignore it so scripted attacks still find the player. Wired in the AI ADR."
- Rules the AI inherits: attack orders target only houses the hand knows (visible or remembered); a walk to an unexplored
  tile is always accepted (no probing via refusal); plans on unexplored tiles refused. An AI that scans `units()`/
  `houses()` directly would read through fog, so the AI needs its own "known enemies" view built from the fog queries,
  not raw pool scans.

## Determinism constraints

- No `float`/`double` in state: `core::Fixed` (`core/fixed.hpp`), ints. `RandomStream` (`core/random.hpp:62-87`): Philox
  keyed `RngKey{seed, domain, salt, subject, nonce=tick}`, one u32 per draw, `below/between/chance/unit`; never
  `std::*_distribution`. Domains are append-only (`sim/rng_domain.hpp`, last = `HungryWalk`=13): the AI needs a new
  `RngDomain` (e.g. `Ai`), keyed by hand and tick, so peers and loads draw the same numbers with no stored stream state.
- Iterate pools by slot (`forEach`), never by address or hash order; ties by explicit rule or slot (`sim.md:138-146`).
- No wall-clock time; run at a fixed tick boundary (`tickCount()`), e.g. every N ticks keyed on `tick % N` plus hand.
- Commands enter `m_pending` before `tick()`; the `pendingCommands()` log must be complete before the tick
  (`game_session.cpp:72`). AI state that is not recomputable from the world must be added to the world archive
  (`World::visit`, `world.hpp:676`) and the hash, with a save-version bump.
- Tests: scenario files in `tests/data/scenarios/` (ADR-0017); the scenario parser has no AI vocabulary and rejects
  `controller` (`scenario_parse_world.cpp:89`), so it must be added first.
