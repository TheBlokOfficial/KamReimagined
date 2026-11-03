# G1 code map: src/sim

main @ c6cb351. Read-only map for ADR-0015 points 3-12 (line numbers of this commit; the brief's ranges had shifted). Format: `path:lines — symbol — role — G1 change`. Paths relative to `src/sim/`.

## House state (pkt 3)
- include/kr/sim/house.hpp:14-34 — `House` — type, owner, x, y, damage — add wareIn/wareOut[4], open/inTransit per input slot, worker, work state, unstaffed counter, exhausted flag, warehouse `stock[28]` u16; extend `visit`.
- src/world.cpp:304-319 — `insertBuiltHouse` — the only house entry — init the new fields from data.
- src/world.cpp:46-66 — `housesMatchTerrain` (load check) — add worker/ware checks.

## Unit, home, inside house (pkt 4)
- include/kr/sim/unit.hpp:454-526 — `Unit`, `Unit::visit` — add `home` (`EntityId<House>`), `insideHouse`; append to `visit`.
- src/world.cpp:212-242 — `createUnit` (only creator; `m_occupancy.place`, snapshot write) — civilian starts without home; assignment through one World method.
- src/occupancy.cpp:13-45 — `UnitOccupancy/VertexOccupancy::rebuild` — skip `insideHouse`, or `occupancyMatchesUnits` (world.cpp:194, called :468) and the load check diverge.
- src/unit_walk.cpp:378-379, src/animal_steer.cpp:152, src/unit_interaction.cpp:782-783 — occupancy writers — entering a house = `clear`, leaving = `place` on a free door tile.
- src/combat_detect.cpp:117-125 — `findEnemy` scans `world.unitAt(tile)` — an inside unit holds no tile, so it is skipped; explicit hook: `isVisible` (src/combat_policy.cpp:26, always true; used combat_detect.cpp:122, combat_fight.cpp:183, projectile.cpp:344) -> `!insideHouse`.
- src/snapshot.cpp:57, world.cpp:471 — `UnitSnapshot::capture` copies every unit — render must not draw an inside one (flag in the entry or filter in `game`).

## Tasks and dispatch (pkt 5)
- include/kr/sim/unit.hpp:275-387 — `UnitTask = variant<NoTask, VanishTask, MemberOrderTask, DieTask>`, saved by index (`visitVariant` :423-441) — append WalkToHome, Work, Delivery tasks (explicit state + tick counter, `visit`, `==`).
- include/kr/sim/unit.hpp:529-531 — `isDeadOrDying` — check whether new tasks need an "uninterruptible" predicate.
- src/unit_walk.cpp:192-288 — `updateUnits` (people by slot, then animals), `updateUnit` — no task dispatch exists: tasks are handled inside the action branches and `updateDying`; add the civilian automaton after `updateHouseAttack` (:268), so a walk made in tick T starts in T+1.
- src/unit_walk.cpp:40-117, include/kr/sim/unit.hpp:112-170 — `walkUnit`, `walkUnitTo`, `startWalkTo`, `WalkAction` — the entry for a task's walk.

## Tick phases (pkt 10)
- src/world.cpp:432-474 — `World::tick` — order: `++m_tick`, events clear, `regenerateHitPoints`, `updateGroups`, `updateUnits`, `updateProjectiles`, commands (`dirty` local), `sweepUnits`, `m_passability.update(dirty)` (:458-463), occupancy assert, snapshot swap (:470). No terrain or buildings phase yet. G1: tree growth before `updateUnits`; house counters after it; logistics after :463, before :470.
- src/animal_steer.cpp:156-161 — `sweepUnits` (units, groups, projectiles, houses) — sweep for deliveries if they use the Dying state.
- include/kr/sim/world.hpp:552-575, :45-48 — members, `kMax*` — add `Pool<Delivery>`, `kMaxDeliveries`, tree map and wheel (derived), changed-flag (not saved).

## Randomness (pkt 6)
- include/kr/sim/rng_domain.hpp:10-19 — `RngDomain`, append-only, last `Projectile = 6` — add Work, Logistics.
- ../core/include/kr/core/random.hpp:46-70 — `RngKey{seed,domain,salt,subject,nonce}`, `RandomStream`; usage pattern src/unit_interaction.cpp:271-285, src/animal_steer.cpp:90.

## Trees (pkt 7)
- include/kr/sim/terrain.hpp:85-194, src/terrain.cpp:50,73-103 — `Terrain` (`m_objects` u8, `kNoObject`, `setTileObject`, `visitFields`) — objects are plain ids, no age; add the sorted `TreeAge` map (visit/hash); a stage change = `setTileObject` + `TerrainDirty`.
- include/kr/sim/passability.hpp:59-83 — `PassabilityRules::allBlocked/diagonalBlocked` — a tree stage can change passability; stages must come from `map_objects.json`, not sim code.
- include/kr/sim/world_event.hpp:29-94 — `WorldEvent` variant — append the tree-felled event.

## Pool<Delivery> (pkt 8)
- include/kr/sim/pool.hpp:31-185 — `Pool<T>`: `create` (LIFO free list), `kill`, `sweep`, `idAt`, `forEachAlive`, `visit` — `T` needs a default constructor and `visit`; free-list order is saved.

## Roads (pkt 11)
- include/kr/sim/passability.hpp:17-27 — `Passability{Walk,Wolf,Fish,Crab}`, `kPassabilityCount = 4`, mask u8 — add `WalkRoad = 4`, count 5.
- src/passability.cpp:113-138 — `computePassability` (`roadLike` :121 already reads `Road`; `lockAllowsUnits` :54) — `WalkRoad` = Walk condition && overlay Road.
- include/kr/sim/walk_connect.hpp:54-107, src/walk_connect.cpp:83-132 — `PassabilityCache`, `relabel` loops over all passabilities, `walkConnectAt` — works for the new value after the constant change; the O(1) connectivity test.
- src/unit_walk.cpp:184-188 — `passabilityOf(UnitType)` — static_cast from `data::UnitPassability`; the mode must come from the task, not the type.
- include/kr/sim/pathfinder.hpp:106-126, src/pathfinder.cpp:156,206 — `RouteQuery.passability` (WalkConnect test + `passable`), `PathView.costs` (`offRoad` unused) — pass `WalkRoad` or `Walk` per query.
- src/unit_walk.cpp:119-146 — `planRoute`, the only `RouteQuery` builder — add the mode parameter; callers unit_walk.cpp:78,106,154, unit_interaction.cpp:574,674, group_lanes.cpp:75, group_ranged.cpp:25.

## Save, hash, destruction (pkt 12, 4, 8)
- include/kr/sim/world_save.hpp:20 — `kWorldSaveVersion = 18` — bump, no migration.
- src/world.cpp:523-585 — `visitFields` (terrain, jam, houses + check, units, groups + `unitsMatchGroups`, cross-checks :563-572, projectiles) — add the delivery pool, the tree map and cross-reference checks after the units.
- src/world.cpp:587-615 — `World::visit`, `hashState` (same `visit` through HashArchive), `rebuildCaches` (:181-192) — rebuild the growth wheel there.
- src/world.cpp:356-393 — `destroyHouse` — pool kill, unlock, ends walks to it — add: release worker (home empty), counters, deliveries from/to the house, exactly once.
- src/unit_death.cpp:28-48, :109-113, src/animal_steer.cpp:146-154 — `kill`, `removeUnit`, `vanish` — add: release the unit's delivery and `house.worker` in `kill` (not `vanish`), so the invariant holds in the Dying tick.

## Footnotes
1. Invariant `house.worker == u <=> u.home == house`: all writers (assignment, `destroyHouse`, `kill`, load) via one World method; check on load and in debug.
2. Risk: `dirty` (world.cpp:443) exists only after `updateUnits`; a growth phase before the units needs its own `TerrainDirty` merged into `m_lastTerrainDirty`, or passability is stale for a tick.
3. Risk: `relabel` is whole-map per passability on any change; +1 passability = +25% flood fill; measure on 1024x1024.
4. `Pool::forEach` must not create entities (pool.hpp:99): the logistics pass collects pairs first, then creates deliveries.
5. Not read: mission import (`game/mission_terrain.cpp`), render and UI consumers; `Passability::*` is also used in game/mission_units.cpp.
