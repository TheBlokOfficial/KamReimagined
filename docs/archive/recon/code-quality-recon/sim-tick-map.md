Pinned to commit b90cfcc (2026-11-20). Current-state map of `kr::sim` tick, systems, state ownership. Facts only. Line numbers in `sim-world.md` are stale (the tick is now at world.cpp:2211, not 2136).

## 1. Tick order

Entry `World::tick()` world.cpp:2211. Commands from above enter by `enqueue` (world.cpp:2088/2092, pushes to `m_pending`) at any time between ticks; they are applied inside the tick (step 11), not at its start.

| # | Call (path:line) | What / order that matters |
|---|---|---|
| 1 | `++m_tick; m_events.clear()` 2212-2213 | Events of the previous tick are dropped here; events from commands of this tick land in this tick's list. |
| 2 | `regenerateHitPoints` unit_death.cpp:63 | All alive units by slot, before anything (ADR-0011 pkt 2). |
| 3 | `updateFallingTrees(dirty)` tree_growth.cpp:215 | Falls end first (Remake order). |
| 4 | `growTrees(dirty)` tree_growth.cpp:166 | Bucket `m_growthWheel[tick % period]`, ascending tile. |
| 5 | `growFields(dirty)` field_growth.cpp:39 | Bucket `m_fieldWheel`, ascending tile. |
| 6 | `updateGroups` group_order.cpp:717 | Groups by slot: forget dead targets, `checkForFight` every `fightEvery` ticks, `followTarget`/`checkHouseAttack`/`checkOrderDone` every `orderDoneEvery` ticks (if not fighting), then each member `takeMemberOrder` in member order. RNG: `GroupCombat` stream per group (key subject=slot, nonce=tick), built inline 732. |
| 7 | `updateUnits` unit_walk.cpp:255 | Pass 1 non-nature units by slot, pass 2 animals (owner `kNatureOwner`) by slot; sequential, immediate tile reservation, so the lower slot wins ties. Sets `m_updating`. Per-unit order below. |
| 8 | `updateHouses` citizen_home.cpp:105 | Houses by slot: `updateDeliveryMode`, unstaffed counter and `HouseUnstaffed` event. Production is NOT here (it runs per worker unit in `updateWork`, step 7). |
| 9 | `updateSchools` school.cpp:148 | Houses by slot: graduate spawns (`spawnInHouse`) when `m_tick - trainingStart >= duration`; `UnitTrained` event. |
| 10 | `updateProjectiles` projectile.cpp:300 | Projectiles by slot; `landProjectile` then `kill`. RNG `Projectile` stream (subject=slot). Shots land after the units that fired them. |
| 11 | pending commands, world.cpp:2232-2243 | `m_pending` in enqueue order via `std::visit` to `apply(hand, c)` or `apply(c, dirty)`; then `m_pending.clear()`; `m_lastTerrainDirty = dirty`. A command issued in tick T acts on units from T+1. |
| 12 | `sweepUnits` animal_steer.cpp:162 | `sweep()` on units, groups, projectiles, houses, deliveries, housePlans, fieldPlans (frees dead slots; generation ids). Name is misleading: sweeps seven pools. |
| 13 | `m_passability.update(dirty rect +1)` 2246-2253 | Only if dirty; sets `m_logisticsDirty = true`. Then `m_tickDirty = {}`. |
| 14 | `updateBuilderAssignment` build_assign.cpp:111 | Every tick; returns early without plans/sites or without idle builders. Units scanned by slot; a hungry idle builder is sent to eat first (`sendToEat`). |
| 15 | `updateLogistics` logistics.cpp:25 | Only if `logisticsDue()` (`m_logisticsDirty || m_logisticsEveryTick`, world.hpp:869); then clears the flag 2258-2261. Order below. |
| 16 | debug asserts 2266-2271 | Occupancy, worker links, builder links, delivery/house reservations; on tick 1 mod `kOccupancyCheckInterval`. |
| 17 | snapshot swap + `capture` 2272-2276 | `m_previousSnapshot`/`m_currentSnapshot` (units, deliveries, houses), `m_projectileSnapshot`; the read side for render. |

**Per-unit order, `updateUnit` unit_walk.cpp:269**: `updateDying` (if DieTask) -> `starve` (condition decay, may set `m_logisticsDirty`) -> `combatRandom(id)` stream -> `checkForEnemy` (every `enemyCheckEvery`) -> arrival `completeStep` -> vertex crossing (animals, diagonal) -> action switch (Stay/Walk/Steer/Fight/Storm/AbandonWalk) -> if not starved: `updateHouseAttack`, `leaveClosedHome`, step-out of foreign house, then tasks `updateHungryWalk`, `updateEat` inn.cpp:48, `updateGoHome` citizen_home.cpp:30, `updateWork` house_work.cpp:771, `updateDeliver` deliver.cpp:34, `updateBuild` build_task.cpp:48 -> `++step/animStep` -> `finishEntry` (if true, repeats the six tasks except build, 376-380) -> `removeUnit` if vanishing. The action runs before the task, so a walk created by a task starts moving next tick (comment 267).

**Logistics pass order, logistics.cpp:90-373**: per owner 0..kMaxPlayers-1: scan units by slot (free carriers; hungry ones go to eat first, `sendToEat` mutates the unit mid-scan; builders with open demand), `m_foodDemands` in unit-id order (warriors), then pairs built by nested `m_houses` loops (source slot, ware 0.., target slot) with builders and warriors pairs after each source's wares; assignment either per carrier in slot order (more possible than carriers) or in rounds (best pair, then nearest carrier). `chooseBest` keys: importance, cost, source slot, demand key, site slot/ware. RNG: `Logistics` domain (pair noise, salt Pass/PassBuilder, subject source<<16|target, nonce tick) and `FoodPreference`. Other draws elsewhere: `Work` (worker choices, `WorkSalt`), `Animal`, `UnitMove`, `Combat`, `StartCondition`, `InnSlot`, `HungryWalk`, `Terrain`. All keyed on (seed, domain, salt, subject, nonce=tick): no draw order dependency between systems (`rng_domain.hpp`).

**Events**: `m_events` (world.hpp:1326) is appended in 12 files (25 sites; most in plan.cpp 6, house_attack 3, unit_death 3, world.cpp 3), at any step including commands; read by the outer layer after `tick()`.

## 2. Systems

Members listed are the clearest ones; "reads" omits the shared definitions (`m_houseTypes`, `m_unitDefinitions`, `m_terrain`, `m_passability`, `m_tick`, `m_seed`) that nearly everyone reads. Heat-map access is heuristic (a write through a `House&`/`Unit&` reference passed on is invisible); I spot-checked tick calls above in source.

| System | Files | Tick entry | Writes (own) | Also reads |
|---|---|---|---|---|
| Terrain growth (trees, fields) | tree_growth, field_growth, terrain_flatten, tree_growth.hpp | steps 3-5 | `m_trees`, `m_fallingTrees`, `m_fields`, `m_growthWheel`, `m_fieldWheel`, `m_tickDirty`, terrain objects | `m_treeRules`, `m_fieldStages`, `m_jam` |
| Groups and orders | group_order, group_lanes, group_combat, group_ranged, formation_assignment | step 6, `takeMemberOrder` | `m_groups`, `m_laneMask`, `m_laneCache`; member `Unit::group/action/task` | `m_units`, `m_houses` |
| Unit movement | unit_walk, unit_interaction, abandon_walk, animal_steer, pathfinder, occupancy, jam_meter, walk_*, passability | step 7 | `Unit::tile/next/step/direction/action/animStep`, `m_occupancy`, `m_vertexOccupancy`, `m_pathfinder` | `m_jam` (read), `m_passability` |
| Combat | combat_fight, combat_detect, combat_policy, storm, house_attack, projectile, unit_death | in 7 (`checkForEnemy`, `updateFight`, `updateStorm`, `updateHouseAttack`), 2, 10 | `Unit::hitPoints/hpRegenFrom/lastShotTick`, `m_projectiles`, `m_handStats` (kills), via `damageHouse`: `House::damage` | `m_groups`, `m_enemies` |
| Unit life (death, hunger) | unit_death, inn (starve in unit_walk) | in 7 | `Unit::condition/conditionPhase`, death tasks, `m_handStats` | |
| Home and workers | citizen_home, house_work (assign/release in world.cpp:1601/1616) | `updateGoHome` in 7; step 8 | `House::worker/workState/unstaffedTicks/closedForWorker`, `Unit::home` | `m_houseEconomy` |
| House production | house_work (1147 lines) | `updateWork` in 7 | `House::wareIn/wareOut/order/lastOrderProduced/orderCompletedShown/exhausted/workAnimStart`, `Unit::task` | `m_wares` |
| Logistics core | logistics, logistics_cost.hpp, delivery_target, world.cpp 840-1150 (reservations, `openDelivery/closeDelivery`) | step 15 | `m_deliveries`, `House::reserved/reservedIn/reservedOut/openDemand/inTransitDemand/stock`, `m_foodDemands`, `m_logisticsDirty` (35 write sites in 12 files) | `m_houses`, `m_units`, `m_wareDistribution` |
| Delivery (carrier task) | deliver, delivery_target | `updateDeliver` in 7 | carrier `Unit::task` (DeliverTask), `Unit::deliveryHold`, `House::wareIn` | `m_deliveries` |
| Construction | plan, build_assign, build_task, build_dig, build_hit, build_field, build_query, terrain_flatten, build_progress.hpp | steps 11 (plan commands), 14, `updateBuild` in 7 | `m_housePlans`, `m_fieldPlans`, `m_planKeys`, `m_planOnTile`, `House::buildState/progress/repair/entranceHadRoad`, builder `Unit::task` | `m_buildWares` |
| Food / inn | inn | `updateEat`, `updateHungryWalk` in 7; `sendToEat` from 14, 15 | `House::stock/eaters` (inn), `Unit::foodRequested`, `Unit::condition` | `m_foodDemands` |
| School / barracks | school, barracks | step 9; `EquipWarriors` command; `joinGroupOnExit` in 7 | `House::schoolQueue/trainingStart/recruits/rallyPoint`, `m_handStats`, new units | `m_unitChoices`, `m_equipCosts` |
| Market | market | `exchangeMarket` from command (market.cpp:175) and deliver.cpp:368 | `House::marketFrom/To/Amount/Out/OutReserved/InFlight` | `m_marketRatios` |
| Hand settings | world.cpp 2013-2134 (+ apply overloads) | step 11 | `m_handControllers`, `m_enemies`, `m_houseUnlocked`, `m_houseLocks`, `m_unitChoices`, `m_distribution` | |
| Plan/house lifecycle | world.cpp (`completeSite` 780, `destroyHouse` 1923, `damageHouse` 1845, `insertBuiltHouse`) | from build_hit/build_task, combat, commands | `m_houses` (8 write sites in 5 files), terrain locks, hand stats | |
| Save / hash | world_save, world.cpp `visitFields`, command_codec | none | none (loads rebuild caches: wheels, occupancy, passability) | all saved state |
| Snapshots | snapshot | step 17 | `m_previous/currentSnapshot`, `m_projectileSnapshot` | units, houses, deliveries |

## 3. State clusters (World members by writer count)

Writers counted from `state_access_members.csv` (files writing; whole `src/`, so `game` and `world.cpp` setup count).

| Cluster | Members | Writers | Note |
|---|---|---|---|
| Definitions, never saved | `m_houseTypes`, `m_unitDefinitions`, `m_passabilityRules`, `m_treeRules`, `m_houseEconomy`, `m_fieldStages`, `m_wares`, `m_marketRatios`, `m_wareDistribution`, `m_serfType`, `m_builderType`, `m_unitChoiceTypes`, `m_buildWares`, `m_equipCosts` | ctor only (0-1 files) | Read by 1-19 files; world.hpp:1272-1292. |
| Terrain + growth, one system | `m_trees`, `m_fallingTrees`, `m_fields`, `m_growthWheel`, `m_fieldWheel` | tree_growth / field_growth (+ `world.cpp` field registry and save) | Cleanest candidate: 1-2 writers each. `m_terrain` itself is read in 20 files, written by terrain commands and growth via `dirty`. |
| Per-hand settings | `m_handControllers`, `m_enemies`, `m_houseUnlocked`, `m_houseLocks`, `m_unitChoices`, `m_distribution` | world.cpp apply only (1 file each) | Read mostly outside sim or by 1-3 files. `m_enemies` read by combat via `isEnemy`. |
| Hand stats | `m_handStats` | 5 files (12 write sites; school.cpp, animal_steer.cpp, world.cpp seen in source, others per heat-map) | Many writers, accounting only. |
| Logistics | `m_deliveries` (3 writer files), `m_foodDemands`, `m_logisticsDirty` (12 files, 35 sites), `m_logisticsEveryTick` | deliveries: world.cpp, deliver, delivery_target | `m_logisticsDirty` is a write-anywhere flag; it is saved and hashed (world.hpp:1330). |
| Plans | `m_housePlans`, `m_fieldPlans`, `m_planKeys`, `m_planOnTile` | plan.cpp (+ sweep) | Read by build_assign, build_task, construction. |
| Units, groups | `m_units` (7 writer files, 9 sites), `m_groups` (2: group_order, unit death via leave) | | `m_units` is the shared hub; `Unit::task` has 14 writer files, `Unit::action` 18, `Unit::tile` 15, `Unit::thought` 9. |
| Houses | `m_houses` (5 writer files) | | Role-specific `House` fields below. |
| Derived caches, not saved | `m_passability` (written only through `update`), `m_occupancy`, `m_vertexOccupancy`, snapshots, `m_pathfinder`, `m_laneMask`, `m_laneCache`, wheels | 1 each | Never hashed (world.hpp:1334). |
| Tick scratch | `m_tickDirty`, `m_lastTerrainDirty`, `m_events`, `m_updating`, `m_pending` | tick, commands | Not saved. Note `m_pending` is neither saved nor hashed in `visit` per the header note (not verified). |

`House` fields by owner (single writing system unless noted): market (`marketFrom/To/Amount/Out/OutReserved/InFlight`, writers market + deliver), school (`schoolQueue`, `trainingStart`), barracks (`recruits`, `rallyPoint`), inn (`eaters`), work (`workState`, `order`, `exhausted`, `workAnimStart`, `lastOrderProduced`, `orderCompletedShown`), construction (`progress`, `repair`, `entranceHadRoad`, `buildState` 4 files), settings via command (`deliveryMode`, `pendingMode`, `modeAt`, `notAccept*`, `notTakeOut`, `closedForWorker`, `woodcutterMode`, `beastAge`), logistics (`reserved*`, `openDemand`, `inTransitDemand`, `stock`). Shared by all: `type`, `owner`, `x`, `y` (written in 10-19 files, mostly creation and scenario setup), `damage` (combat), `worker` (world.cpp link).

## 4. Cross-system calls in mid-tick

| From -> to | Call | Where |
|---|---|---|
| Unit task -> logistics | `closeDelivery`, `openDelivery`, `findNewTarget` (delivery_target) | deliver.cpp:80, 118, 180, 322, 359, 366 |
| Unit task -> market | `exchangeMarket` on arrival of a delivery | deliver.cpp:368 |
| Unit task -> inn | `sendToEat`/`startEat` from deliver, house_work, citizen_home, build_assign, logistics | deliver.cpp:45, house_work.cpp:794, logistics.cpp:95, build_assign.cpp:147 |
| Logistics -> unit | `assignCarrier` sets a unit's DeliverTask during the pass | logistics.cpp:291 |
| Unit/projectile -> house | `damageHouse` -> `destroyHouse` (evicts units, closes deliveries, drops plans) | house_attack.cpp:129, projectile.cpp:377, world.cpp:1845, 1923-1956 |
| Build task -> construction | `completeSite`, `destroyHouse` | build_hit.cpp:193, build_task.cpp:134, 152 |
| Unit task -> homes | `assignWorker`, `releaseWorker` | citizen_home.cpp:144, 199, barracks.cpp:65, unit_death.cpp:44, 131 |
| Unit death -> logistics, group | `closeDelivery`, `releaseWorker`, `leaveGroup` | unit_death.cpp:125, 131 |
| Unit phase -> combat | `checkForEnemy` from the walk, interaction rows and the fight | unit_walk.cpp:284, 292; unit_interaction.cpp:808; combat_fight.cpp:130 |
| School -> units, stats | `spawnInHouse`, `m_handStats` | school.cpp:161, 173 |
| Groups -> unit actions | `takeMemberOrder` issues walk/attack to member units | group_order.cpp:758 |
| Anywhere -> logistics flag | `m_logisticsDirty = true` (35 sites in 12 files) | e.g. unit_walk.cpp:397 |

## 5. Oddities and hazards

- Houses are updated after units (step 8) and schools after that: a home taken this tick counts as staffed (comment citizen_home.cpp:104). Moving house-side work before units changes behaviour.
- Commands apply after the unit phase but before sweep, passability update and the logistics pass: a command that kills or removes things is swept the same tick, and a plan removed by command is visible to `updateBuilderAssignment` of the same tick.
- `sendToEat` mutates unit state from inside the logistics scan and the builder scan (logistics.cpp:95, build_assign.cpp:147): the "assignment" passes are not read-only; a unit sent to eat is excluded from the carrier list only because the scan checks per unit in slot order.
- Hand-order dependence: `updateUnits` runs all people before animals; within a pass the lower slot wins tile ties regardless of hand (unit_walk.cpp:253-254). Slot reuse by `Pool` is part of the determinism contract.
- `m_logisticsDirty` has 35 write sites in 12 files and no single owner; it is saved and hashed, so it is part of the byte-identical requirement; `m_logisticsEveryTick` is not (copied on load, world.cpp:2609).
- `m_events` is cleared at the start of the tick, so events produced by commands enqueued after `tick()` returns but before the next `tick()` are never lost, but anything emitted between ticks by public setup calls is dropped at the next tick start (verify before relying on it).
- `m_tickDirty` accumulates also from public calls between ticks (comment world.hpp:1323), then is reset at step 13: those changes reach the passability cache only at the next tick end.
- `m_handStats` has 12 write sites in 5 files and no owner; hand-stat counts are decremented in `removeUnit` (animal_steer.cpp:157), `kill` and school.
- `sweepUnits` sweeps seven pools; the projectile pool is killed inside `forEachAlive` of its own update (projectile.cpp:304).
- Not verified: save field order (`visitFields`, world.cpp ~2251+), barracks per-tick behaviour (it appears to run only through commands and the recruit's task), whether `m_pending` is part of the hash.
