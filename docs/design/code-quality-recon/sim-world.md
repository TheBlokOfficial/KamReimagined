# Code-quality recon: sim `World`

Scope: `src/sim/include/kr/sim/world.hpp` (1308 lines), `src/sim/src/world.cpp` (2399). Evidence by Grep and range reads; I did not read the other sim files in depth.

## 1. What World is

World is a god object: one class with 3 `private:`-free regions (public API 70-620, private methods 621-1265, 45 data members 1266-1363). It declares roughly 110 public and 230 private members. Every subsystem's state is a member of it and every subsystem's logic is a World member function.

**Public API (world.hpp)**
- Construction and definitions: 72-113 (ctor takes 11 args). Definition getters 190-235, 395-400.
- Command intake: `enqueue` 117-122. Hand controller, alliance, house lock, unit choice, ware distribution (per-hand settings): 124-169, all stored in World.
- Tick: `tick()` 184, `tickCount`, `seed`.
- Terrain, trees, fields: 190-232 (felling, planting, field registry).
- Houses and plans: 234-333 (queries, place/remove plan, repair, demolish, scenario setup `add*Wares`, `setBeastAges`, `placeRecruit`, `setHouseTerms`, `setMarketTrade`).
- Logistics: 335-362 (`offeredWares`, `openDemand`, `openDelivery`, `closeDelivery`, `foodDemands`).
- Worker, builder and house-entry links: 364-393.
- Units and walking: 395-478 (queries, `walkUnit*`, `abandonWalk`, `getOutOfTheWay`, `jamAt`).
- Group orders: 480-522. Spawning: 527-548. Combat: 550-589 (`hit`, `kill`, `damageHouse`, `destroyHouse`, `fireProjectile`).
- Outputs: snapshots 591-598, dirty report 602, events 606. Save and hash: `visit` 616, `hashState` 619.

**Private methods by subsystem (world.hpp)**
- Command `apply` overloads and plan index: 629-720.
- School and barracks: 727-745, 764-785, 653-657.
- Trees and fields growth: 747-760.
- Logistics core: 786-880 (carriers, builder bookings, food demand, target search, demand counters).
- Groups, order and combat: 882-964.
- Unit phase, eating, go-home, work planners (woodcutter, stone, fish, farm, wine), build task (dig, hit, field work): 966-1132.
- Walking, interactions (12 `InteractionResult` rows), animals, death, projectiles: 1134-1264.

**Data members (1266-1363)**
- Definitions, never saved: 11 members (1268-1287).
- Pools: houses, units, groups, projectiles, deliveries, house plans, field plans (1289-1296).
- Per-hand arrays: 8 (controllers, enemies, unlocks, locks, choices, distribution, stats, 1299-1312).
- Terrain, jam, trees, fallingTrees, fields, wheels (1266, 1313-1341).
- Pending commands, dirty, events, snapshots, caches, pathfinder, lane cache, plan index (1317-1363).
- Flat, with no per-system grouping.

**Is it a facade that everything reads and mutates?** Yes. The 334 `World::` definitions across 32 files (world.cpp 101) all have full access to every member. Example: `completeSite` (world.cpp:705) touches houses, terrain locks, unit-unlock and demand; `destroyHouse` (1848-2010, ~160 lines) touches terrain, units, plans, deliveries, hand stats and events. Severity high for navigation and token cost, medium for correctness (the "only writer" invariants in comments, e.g. 279, 350, 364, 527, are enforced by convention only).

## 2. How per-system files relate to World

- Dominant pattern: **World member functions defined in other .cpp files**. Counts of `World::` definitions: world.cpp 101, group_order 30, unit_interaction 29, unit_walk 22, plan 16, house_work 15, build_field 11, school 12, tree_growth 10, inn 10, market 9, unit_death 9, barracks 8, animal_steer 7, combat_fight 6, citizen_home 5, others 1-5. The header comments name the owning file (e.g. 632, 640, 652, 727, 747), but nothing enforces it; a subsystem's methods are scattered in the one giant class declaration.
- Second pattern, already good: **free functions over `const World&`**, read-only queries: `combat_detect.cpp` (`findEnemy`), `combat_policy.cpp` (`isEnemy`, `fightCycle`), `group_combat.cpp` (`memberInFight`, `pruneOffenders`), `house_work.cpp` (`houseAnimation`, `trainingPhase`), `world_save.cpp` (`saveWorld`, `loadWorld`, `worldSchemaFingerprint`), `build_query.hpp`. Also pure modules with no World dependency: `pathfinder`, `occupancy`, `jam_meter`, `passability`, `walk_connect`, `terrain`, `pool`, `snapshot`, `group_order_gate`.
- No `friend` access in world.hpp (only comparison `friend`s at 60 and 706). Not needed, since private methods are in the class.
- Private headers in `src/sim/src`: `ware_slot.hpp`, `logistics_cost.hpp` (includes world.hpp).
- **Tick order is explicit and good** (world.cpp:2136-2202): regenerate HP, falling trees, tree growth, field growth, groups, units, houses, schools, projectiles, apply pending commands, sweep dead slots, passability update (dirty rect), builder assignment, logistics (only if dirty), debug asserts, snapshot capture. ADR-0002 point 2 phases are cited. Inside `updateUnit` the order is a chain (eat, go-home, work, deliver, build) documented only in comments (989, 1007, 1010, 1013), not in a table.
- **State ownership is not explicit.** Nothing says which subsystem may write `m_houses` slots, `m_units` task fields or terrain. Cross-writes are routine: logistics changes unit tasks (`closeDelivery` frees the carrier's DeliverTask, 357), plan removal drops builders (800), house destruction evicts units (567-578). These are real couplings (a house, a unit and a delivery are one invariant), so some are legitimate. The `workerLinksHold`, `builderLinksHold`, `deliveriesMatchHouses` asserts (world.cpp:2191-2196) are the safety net.
- `world.cpp` itself mixes unrelated things: unit creation and groups (561-680), house insert and site completion (681-775), ware adders (777-830), logistics reservations (840-1150), command `apply`s for market and delivery settings (1214-1390), field registry (1435-1520), worker and entry (1526-1770), house damage/destroy (1770-2010), per-hand settings (2013-2134), tick (2136), terrain edit commands (2210-2250), serialization `visitFields` (2251-2499).

## 3. Header cost

- world.hpp includes 28 `kr/` headers (3-31): 4 from `data`, 24 from `sim`, including `unit.hpp`, `house.hpp`, `group.hpp`, `plan.hpp`, `snapshot.hpp`, `pathfinder.hpp`. It has everything by value, so these cannot be forward-declared.
- Included by **99 files**: ~34 in `src/sim` (every per-system .cpp), ~12 in `src/game`, 1 in `src/render` (`terrain_appearance.hpp`, header-level), ~50 in `tests`. Several public headers include it (`build_query.hpp`, `scenario*.hpp`, `world_assembly.hpp`, `group_*.hpp`, `house_panel.hpp`, `unit_sprites.hpp`), so a change to any private member or any of the 28 headers recompiles most of sim, game and tests. Severity medium (build time, and the compile unit is the whole world).
- To change one subsystem an agent reads: the relevant 150-1000 line .cpp (house_work 1147, group_order 976, unit_interaction 919, unit_walk 525), plus the matching private block in the 1308-line header (must find it by comment search; no per-system header), plus world.cpp pieces for creation/destroy/links. In practice 60-100 KB before any edit. Severity high for agent token cost.
- Public API doc comments are long (many 6-15 line paragraphs); they are valuable spec, but make the header ~60% comment, so skim-reading it is costly.

## 4. Target shape

**Already good, keep**
- Explicit, ADR-backed tick order in one function (2136-2202); deterministic slot-order iteration (`Pool`, comments 236, 343); per-system RNG streams (`moveRandom`, `combatRandom`, `rng_domain.hpp`); archive-based save and hash from one description (`visit`, 616) plus schema fingerprint; load-time consistency checks; read-only free-function queries; pure leaf modules; `Pool` generation ids; commands applied at end of tick; terrain dirty-rect protocol; scenario tests.

**Direction (incremental, no behaviour change; every step must keep the state hash and schema fingerprint identical, checked by existing save, replay and determinism tests)**
1. **Document before moving** (`docs/architecture/sim-world.md`): tick pipeline table, per-state owner and allowed writers, the invariants (W6, A7, L21) and which file holds each. Cost: small, risk none. Gives agents the missing picture at once.
2. **Group data members into state structs** with the same member order: `Definitions` (1268-1287, const after ctor), `HandState` (1299-1312), `TreeFieldState` (trees, fields, wheels), `PlanState` (pools + index), `LogisticsState` (deliveries, foodDemands, dirty flags), `Caches` (passability, occupancy, snapshots, pathfinder, lane cache). `visitFields` (2251-2499) must keep writing fields in the same order, so saves stay byte-identical. Cost: medium (many `m_` renames, but mechanical); risk low if the fingerprint test stays green.
3. **Per-system headers with a thin `World` friend/accessor**, e.g. `world_logistics.hpp`, `world_units.hpp` (private block grouped): move the private declarations into per-system internal headers in `src/sim/src/` as free functions/struct taking explicit pieces (`LogisticsContext{houses, deliveries, units, events}`) instead of `World&`, starting with the leaf-like systems: tree_growth, field_growth, school, market, inn, projectile. Keep `World` methods as one-line forwarders only if the public API needs them.
4. **Split world.cpp** by responsibility, still as World members first: `world_units.cpp` (561-680, 1526-1770), `world_houses.cpp` (681-775, 1770-2010), `world_logistics.cpp` (840-1150), `world_hands.cpp` (2013-2134), `world_commands.cpp` (1214-1390, 2210-2250), `world_tick.cpp`. Mechanical; gives agents navigable files; risk very low.
5. **Narrow read interface** for game/render: a `WorldView` (const refs to pools, terrain, queries) so outer modules cannot call mutators. The mutators already used outside sim are mostly scenario/mission setup (44 call sites in 9 game files: `scenario.cpp` 17, `original_map.cpp` 10); move these to a `WorldBuilder` (or `world_setup.hpp`) holding `insertBuiltHouse`, `add*Wares`, `setBeastAges`, `placeRecruit`, `setHouseTerms`, `setMarketTrade`, which drops about 15 setup methods from the runtime API.
6. Reduce per-tick cross-writes to events/requests only where cheap; not worth a big redesign (the invariants are tight and tested).

**Determinism and performance notes:** Struct grouping and file splits change nothing at runtime. Free-function systems taking explicit state do not add indirection beyond a struct of references built per tick. Do not introduce containers keyed by hashes or pointers; keep Pool slot order. Avoid virtual system objects in the hot unit loop (updateUnit is the tick's hot path).

**Order and risk:** 1 (docs) then 4 (split files) then 2 (state structs) then 5 (setup/read split) then 3 (per system extraction, one subsystem per slice). Total about 6-8 slices; 4 and 2 are the biggest payoff per cost.

## Real problems vs just size
- Real (high): no per-system boundary, so any change needs the whole class in context; ownership and invariants live in comments. Real (medium): header fan-out of 99 files; public setup/mutator API leaks to UI/game; world.cpp mixes serialization, tick and logistics.
- Just size (low): the 1147-line `house_work.cpp` and the 976-line `group_order.cpp` are cohesive; splitting them is optional. The long doc comments are good spec.
- Not verified: whether the `unit.hpp`/`house.hpp` headers are themselves heavy; exact member counts (approximate from the grep); render/UI callers beyond what `src/game` uses.
