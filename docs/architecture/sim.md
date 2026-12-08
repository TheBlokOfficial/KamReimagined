# Simulation architecture (`kr::sim`)

**Status.** The target design of the simulation, binding for every refactor slice and every new `sim` feature. Where
today's code differs, the text says so and the last section lists the gaps. Module rules are in
[overview.md](overview.md), the general simulation rules in [CLAUDE.md](../../CLAUDE.md) "Simulation". The current
tick, systems and state clusters are mapped in sim-tick-map.md
(commit `b90cfcc`); this document builds on that map and does not repeat it.

## Tick order

**The order is behaviour.** Which system runs first decides who wins a tile, when a ware shows up and in which tick a
shot lands, so the order below is a contract. A refactor never reorders it, and saves and state hashes stay
byte-identical across it. A change that needs a different order is a design decision of its own.

| # | Phase | Owner | Reads | Writes |
|---|---|---|---|---|
| 1 | Advance tick, clear events | tick driver | | tick count, event list |
| 2 | Hit-point regeneration | Combat | alive units by slot | unit hit points |
| 3–5 | Falling trees, tree growth, field growth | Terrain growth | growth wheels (bucket `tick % period`, ascending tile), tree and field rules | trees, fields, terrain objects, tick dirty rect |
| 6 | Groups | Groups | groups by slot, units, houses | groups; member orders |
| 7 | Units: people by slot, then animals by slot | Movement, then each task's system | everything | unit state, occupancy; houses, deliveries, terrain through their owners |
| 8 | Houses | Delivery policy, then homes and workers | houses by slot | delivery-mode switch (`updateDeliveryMode`), unstaffed counter |
| 9 | Schools | School | school queues | queues, new units |
| 10 | Projectiles | Combat | projectiles by slot, units, houses | projectiles, hit points, house damage |
| 10a | `updateFog` (ADR-0029) | Visibility | unit and house positions after this tick's movement and shots | per-hand visibility |
| 10b | `recheckPlans` | Construction | plans, per-hand visibility after 10a | invalid plans removed (`PlanRemoved`) |
| 11 | Commands, in canonical order | owner of what each command changes | command queue | through owners' mutating functions; tick dirty rect |
| 12 | Sweep dead slots | registries | | frees slots of all seven pools |
| 13 | Passability update, if dirty | Terrain | tick dirty rect + 1 | passability; marks logistics due |
| 14 | Builder assignment | Construction | plans, sites, idle builders by slot | builder tasks |
| 15 | Logistics pass, if due | Logistics | houses, units, food demands | deliveries, reservations, carrier tasks; clears due flag |
| 15a | *Objectives (future)* | Objectives | settled state of the tick | goal progress, goal and mission-end events |
| 15b | *Triggers (future)* | Triggers | settled state, goal progress | trigger state; actions through command internals |
| 16 | Invariant checks (debug, every N ticks) | | links, reservations, occupancy | |
| 17 | Snapshots | Snapshots | units, houses, deliveries, projectiles | previous and current snapshot |

**Inside a phase.** Step 7 runs per unit: dying, hunger, enemy check, step completion, the action, then the tasks in a
fixed order, repeated after a house entry. The action runs before the task, so a walk a task starts moves next tick.
This order and the logistics pass order (owners, then units, food demands and house pairs by slot) are in
sim-tick-map.md section 1 and belong to the contract.

**Commands.** Commands enter by `enqueue` between ticks and apply at step 11, after units and projectiles: a command
issued for tick T acts on units from T+1, while its removals are swept, its terrain changes reach passability and its
plans are seen by builder assignment and logistics in tick T. This stays. They apply in canonical order: by hand, then
in issue order within a hand, `kNoHand` commands last, because the order in which commands reach the queue differs
between lockstep peers. AI and network commands enter the same queue with the same validation; the tick has no AI or
network phase. An AI reads the view between ticks and enqueues for its hand ([game-map.md](game-map.md)). The AI ADR
keeps three constraints: every peer runs the AI at the same tick boundary on synchronised state, its commands enter the
canonical order under its hand, and its persistent state is saved and hashed or provably recomputable from saved state.

**Terrain after step 13.** No terrain write follows the passability update unless the writer updates passability for
its rect at once, as `refreshFieldWork` does. The tick dirty rect is not saved and a load rebuilds passability in
full, so a rect left for the next tick would make a run loaded between the two ticks diverge from the uninterrupted one.

**Slot 10a and future slots.** Visibility (10a, `World::updateFog`, right after `updateProjectiles`) sees where units and houses stand after this tick's movement and shots, before
commands, which matches commands acting from the next tick; dead units still hold their slots until step 12, so it
skips them itself. Objectives (15a) see the state after commands, sweep, builder assignment and logistics, so a house
destroyed or a unit killed anywhere in the tick counts in that tick. Triggers (15b) run after objectives and see their
result and the tick's events; their actions (spawn, reveal, set goal, message) call the internals commands use, so
they take effect from the next tick like a command, a terrain change they make updates passability for its rect at
once (above), and a goal they change is evaluated next tick.

## State ownership

**`World` is a composition** of system-owned state structs plus two shared registries, units and houses. Every member
has exactly one owner, the only system that writes it; others read it through the view or call the owner. Struct
names are the target, members are today's.

| Struct | Owner | Members today |
|---|---|---|
| `Rules` | none, const, built by `WorldBuilder` | `m_houseTypes`, `m_unitDefinitions`, `m_passabilityRules`, `m_treeRules`, `m_houseEconomy`, `m_fieldStages`, `m_wares`, `m_marketRatios`, `m_wareDistribution`, `m_buildWares`, `m_equipCosts`, unit-type members |
| `TerrainState` | Terrain | `m_terrain`, `m_passability` (cache); others change tiles through Terrain functions that grow the dirty rect, or update passability for their rect at once (`refreshFieldWork`) |
| `GrowthState` | Terrain growth | `m_trees`, `m_fallingTrees`, `m_fields`, growth and field wheels (cache) |
| `MovementState` | Unit movement | `m_jam`; `m_occupancy`, `m_vertexOccupancy`, `m_pathfinder` (caches) |
| `GroupState` | Groups | `m_groups`, `m_laneMask`, `m_laneCache` (cache) |
| `CombatState` | Combat | `m_projectiles` |
| `PlanState` | Construction | `m_housePlans`, `m_fieldPlans`; `m_planKeys`, `m_planOnTile` (tile index, cache) |
| `LogisticsState` | Logistics | `m_deliveries`, `m_foodDemands`, `m_logisticsDirty` (set only through `markLogisticsDirty()`); `m_logisticsEveryTick` is a run option, not saved, carried over a load |
| `HandSettings` | Hand settings | `m_handControllers`, `m_enemies`, `m_houseUnlocked`, `m_houseLocks`, `m_unitChoices`, `m_distribution` |
| `HandStats` | Hand statistics | `m_handStats`, changed only through record functions called where the counted thing happens |
| per-role house state | market, school, barracks, inn, farm, delivery policy | role fields of `House` (step 6 of the former roadmap, in git history) |
| `TickState` | tick driver | `m_tick`, `m_seed`, `m_pending`, `m_events`, `m_tickDirty`, `m_lastTerrainDirty`, `m_updating` |
| `Snapshots` | Snapshots | `m_previousSnapshot`, `m_currentSnapshot`, `m_projectileSnapshot` |

Visibility, objectives and triggers each get their own struct, saved and hashed. Visibility (`FogState`) saves its
`knowsAll` bitmask (an imported AI hand knows every house and unit, ADR-0030; not shared with receivers and not
read by `isVisible`), `explored` planes (one per hand), the source table written at slot 10a and the `seenHouses` records refreshed there
(dynamic mode); the `viewers` counts are rebuilt on load from that saved
table, not from current positions, and a debug check compares the rebuilt copy with the live one.

**Units and houses are shared registries.** `World` owns both pools; creation and removal go through registry
functions (spawn, insert a built house, destroy, sweep). Destroying a house or killing a unit reaches logistics, homes,
groups, construction, statistics and terrain, so it runs through a small lifecycle orchestration, one function per
entity kind, that only calls those owners in a fixed order; the order is part of the contract, and the function holds
no rule of its own, so it does not become a new hub. System fields keep one owner: construction owns `buildState`,
`progress` and `repair`; work owns `workState`, `order` and `exhausted`; logistics owns the economy core (`wareIn`,
`wareOut`, `stock`, reservations, demand counters), and other systems move wares only through logistics functions,
which also mark logistics due; combat owns `House::damage` and unit hit points; homes own `House::worker` and
`Unit::home`. A unit's `task`, `action` and `tile` stay shared because a unit is one actor whose activity passes
between systems: logistics gives a carrier its delivery, a group gives a member its order, combat interrupts, death
and house destruction end any task, and movement advances the action and tile. They get no pretend owner. Instead a
task kind is started and ended only through its owning system's functions, and a system that must end another's task
calls that owner. Identity fields (`type`, `owner`, position) are written at creation.

## System pattern

**A system is its state struct plus free functions called from the tick.** It reads other state through a const
`WorldView` and writes only its own struct and the registry fields it owns. When it must change another system's
state mid-tick, it calls that owner's narrow mutating function, never the field: house destruction closes deliveries
through logistics, logistics and builder assignment send a hungry unit to eat through the inn's `sendToEat`, an
arriving delivery trades through the market. There is no intra-tick message queue between systems, because deferring
a change to a later point in the tick would change timing.

**Derived caches** (passability, occupancy, wheels, lane cache, pathfinder, plan tile index) belong to the system that owns their
source. They are neither saved nor hashed, and that system rebuilds them after load.

**`WorldBuilder`** is the only way to get a populated `World`: maps, missions, scenario setup and loading a save all
go through it, so the runtime API keeps commands, the tick and reads. Setup mutators on `World` today
(`insertBuiltHouse`, `add*Wares`, `setBeastAges`, `placeRecruit`, `setHouseTerms`, `setMarketTrade`) move there.
`WorldView` also serves the layers above, with per-role read views for panels and scenario checks that read many house
fields.

## Save and hash

Each system serialises its own block, and one archive description serves save, load, hash and schema fingerprint as
`visit` does today. The world save visits the blocks in today's fixed order (`World::visitFields`), so the layout
stays byte-identical: tick, seed, logistics due flag; hand settings (controllers, enemies, then per hand its house
unlock mask followed by its house locks, unit choices, distribution); house and unit type counts; hand statistics;
terrain; `m_jam`; trees and falling trees; fields; houses, units, groups; house and field plans; food demands;
deliveries; projectiles. Where this order interleaves systems (the due flag after tick and seed, `m_jam` between
terrain and trees, plans between groups and food demands), a system exposes the segments that order needs until a
format bump regroups them. A new system adds a self-contained block and bumps the format version, so it touches no
other block. Load validation lives with the owner of the data it checks; a cross-system link (worker, builder,
reservation against delivery) is checked by the system that creates it. Caches and tick scratch stay outside save and
hash.

**The pending command queue is saved and hashed.** A load replaces the whole world, so a command queued before a save
must come back with it. The queue is saved in insertion order, because the order within a hand is state, and it goes
through the same visit as the rest of the state, so a save and load that loses a command fails the hash test
([ADR-0024](../decisions/0024-main-menu.md)). A save is valid at any frame, also while paused. The save file, its
versions and the layout fingerprint test are in [saves.md](saves.md).

## Determinism

The CLAUDE.md rules hold, plus two rules to keep:

- Every random draw is keyed by (seed, domain, salt, subject, tick) (`rng_domain.hpp`), so a draw never depends on how
  many draws another system made. A new random choice takes a new domain or salt, never a shared stream. Commands
  consume no RNG ([ADR-0002](../decisions/0002-simulation-core.md)).
- Units, houses and the other pools are iterated in slot order, and `Pool` slot reuse is part of the contract. A tie
  is broken by an explicit rule or slot order, never by hand order or address.

## Events and reads up

Systems append events during the tick, command application included. The list is cleared at the start of the next
tick and never saved, and the layers above read it after `tick()` returns. Inside the sim only triggers read it: at
slot 15b the tick's list is complete and deterministic. No system before the trigger slot reads events and nothing
reads an earlier tick's events, so a load, which brings no events, changes no decision. Otherwise an event is a report:
no sim decision depends on whether anyone listened. Trigger messages and sound cues are events like any other.

## Adding a feature

- **Owner:** which system's struct holds the new state; a new system gets its own struct and files.
- **Slot:** which tick phase runs it and what it sees there; a new phase is first a row in the table above.
- **Save block:** the block it extends or adds, and the format version bump.
- **Hash:** saved state is hashed through the same description; a cache is neither.
- **Load validation:** with the owner of the data.
- **Scenario vocabulary:** behaviour a scenario can express is tested as a scenario file
  ([ADR-0017](../decisions/0017-scenario-expectations.md)); missing words come first.
- **Justify:** a new field in `World`, `House` or `Unit`, a per-kind predicate or a copied sequence needs a reason in
  the brief, since the default is a shared mechanism.

## Where the code is today

Steps named "roadmap step" refer to the code-order list of the former roadmap, in git history.

- `World` is one class with a flat member list and about 334 member functions over 32 files, so every system sees
  and writes everything: step 5 (state structs, `WorldBuilder`, `WorldView`).
- `m_logisticsDirty` is set at 35 sites in 12 files: step 4, first cut. `m_handStats` has 12 write sites in 5 files:
  step 5.
- `world.cpp` mixes the save visitor, invariant checks, delivery ladders, house lifecycle, field registry and command
  applies: step 4, cuts A and B.
- The enter-house sequence is copied in six task files, `isIdle` five times, the door formula about 22 times: step 4.
- Role fields sit in `House`, cross-system flags on `Unit` (`foodRequested`, `deliveryHold`, `joinsGroupOnExit`,
  `equippedIn`), and delivery targets are `isMarket`/`isBarracks` ladders: step 6 (ADR, format change).
- The task updater list in `updateUnit` is written twice by hand: no step in status.md yet.
- Commands apply in canonical order: `tick()` stable-sorts the queue by hand before phase 11.
- A debug assert at the end of `tick()` checks that the tick dirty rect is empty (the step 13 rule).
- `saveWorld` saves the pending queue in insertion order and the hash covers it (ADR-0024), so
  it has no empty-queue precondition.

**To check in the first refactor slice:** whether events emitted by public calls between ticks are dropped at the
next tick start, before any feature relies on them.
