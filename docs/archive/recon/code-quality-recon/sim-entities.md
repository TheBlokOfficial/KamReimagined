# Code quality recon: sim entities (units, houses, groups)

Scope: unit.hpp, house.hpp, group.hpp, house_work.cpp, group_order.cpp, unit_interaction.cpp, unit_walk.cpp. World itself excluded. Line numbers from the working tree on `main` (a5deb90). Not verified: `git log` counts (no shell in this slice; run `git log --oneline -- <file> | wc -l` to rank hotspots). Behaviour not run; no test reading.

## 1. Entity model

**Unit** (unit.hpp:828-~960) is one flat struct for every unit kind (citizen, serf, builder, warrior, animal share it), with activity held in two POD variants, which is a sound core. Verified groups:
- Identity/position/step: type, owner, tile, next, step, stepTotal, exchanging, direction, animStep (829-839).
- Vitals: condition, conditionPhase, hitPoints, hpRegenFrom, fishCount (840-842, 846-848, 864).
- Activity: `UnitAction action` (844; variant of 6, line 293: Stay, Walk, Steer, Fight, AbandonWalk, Storm) and `UnitTask task` (845; variant of 10, line 748: NoTask, Vanish, MemberOrder, Die, GoHome, Work, Deliver, Build, Eat, HungryWalk).
- Combat: lastShotTick (851), group (843).
- House link: home, insideHouse, insideOf (854-860), equippedIn, joinsGroupOnExit (865-871).
- Feed order (ADR-0020): foodRequested, deliveryHold (874-877), thought (861).
Task structs are 30-140 lines each in the same header (WorkTask 490-544, BuildTask 631-~700). unit.hpp = definitions table + 6 actions + 10 tasks + Unit + archive code in one 912-line header: size comes from declaring every task and its save schema in one place.

**Problem (medium):** cross-system flags land on Unit itself, not on a task: joinsGroupOnExit/equippedIn (barracks), foodRequested/deliveryHold (feed), insideOf, lastShotTick. They are written "only by World::X" per comments, an invariant held by convention (854-860). Each new mechanic adds 1-3 such fields plus its `visit` lines. WorkTask is itself a mix of indoor cycle and field work: `phase==Field` switches meaning of `step` (reinterpreted as FieldStep via cast, 512; `target` doubles as ore tile, 496). Save-validation then needs conditional checks (527-542).

**House** (house.hpp:98-~300, ~200 lines of fields) is a union of all house types: production (wareIn/Out, reserved*, openDemand), build state, school queue, barracks recruits/rallyPoint, inn eaters, market (6 fields), delivery modes, notAccept/notTakeOut, woodcutterMode, beastAge. Each field is only meaningful for one type and "World checks that only a type with X holds any" (166, 177, 183). House has no behaviour methods. **Problem (medium-high, grows with each house type):** adding a house mechanic = new fields + `visit` + check in World. Direction: optional per-type sub-state (`std::variant<NoExtra, SchoolState, BarracksState, InnState, MarketState>` or one nested struct per role), keeping the shared economy core flat.

**Group** (group.hpp:37-~170) is compact (owner, direction, members, order + target ids, lane vectors, offenders). Low risk; fine.

## 2. Behaviour structure

Every behaviour is a `World::` member, defined across .cpp files; world.hpp has ~218 method declarations (not audited). `World::` definitions per file: unit_interaction 29, group_order 30, unit_walk 22, house_work 15, plus world.cpp 102, plan 16, school 12, inn 10, tree_growth 10 (Grep counts of `World::name(`).

Pattern is consistent at the top and divergent below:
- Good, uniform: each task has a Phase enum plus `updateX(id, unit)` that probes `std::get_if<XTask>(&unit.task)` and returns if not its own. `updateUnit` (unit_walk.cpp:269-386, 118 lines) runs action, then 6 task updaters in fixed order (351-356), then repeats 5 of them after `finishEntry` (376-380). Order is behaviour-critical and written twice by hand; any new task must be added in both lists.
- Divergent: house_work.cpp mixes if-ladders on task->phase (updateWork 771-911, 141 lines, reads/writes House, Terrain, RNG, events, logistics flag) with a `switch (task.fieldStep())` ladder (updateFieldWork 914-~1098, ~185 lines, 11 cases, lambdas `giveUp`/`replan`). unit_interaction.cpp uses a table of rows (`kRows`, 322) with per-rule `InteractionResult` functions (waitVertex, tryPush, tryExchange, tryDodge, ... each 15-50 lines): the cleanest pattern here. group_order.cpp uses one function per order kind plus `switch (group.order)` (orderRepeat 768).
- Longest: updateFieldWork ~185, followTarget (group_order 795-924) ~130, updateWork 141, updateUnit 118, takeMemberOrder (619-716) ~98, updateWalk (unit_walk 451-520) ~70. Deepest nesting (lines indented 7+ levels, Grep of 28+ spaces): group_order 73 lines, house_work 71, unit_interaction 29, unit_walk 10. Depth comes from lambdas/switch inside World members, not from recursion.
- Real size problems vs mere size: unit_walk.cpp (493) and unit_interaction.cpp (867) are cohesive; their size is fine. house_work.cpp and group_order.cpp mix topics (below).

## 3. Coupling and duplication

Includes (verified): all four .cpp files include `kr/sim/world.hpp` plus 4-9 sibling headers (house_work: ore_dig, stone_dig, pathfinder, walk_area, house_animation, rng_domain, ware_slot; group_order: combat_detect, combat_fight, combat_policy, formation_assignment, group_combat, placement, rng_domain; unit_interaction: combat_policy, formation_assignment, rng_domain). Tight coupling is through World, not includes: group_order does 41 `m_houses/m_units/m_groups.get(` calls, house_work 8, unit_interaction 8, unit_walk 5.

Duplication (verified):
- `isIdle(const Unit&)` copied as anonymous-namespace function in citizen_home.cpp:22, build_task.cpp:16, deliver.cpp:22, inn.cpp:28, house_work.cpp:146 (identical body: Stay, ticksLeft==0, not stepping), plus a different variant in group_order.cpp:64. Same drift risk for `opposite`/`directionBetween` (unit_interaction 52-56) vs direction.hpp, not checked.
- RNG key built inline: 25 `RngKey{...}`/`RandomStream random(` sites in 11 files (house_work 7, world 4, inn 3, unit_interaction 3), each 5 lines (house_work 849-854, 890-894). A `World::rngFor(domain, salt, subject)` helper would remove it (deterministic: same key).
- `m_logisticsDirty = true` set manually in 33 places over 12 files (house_work 884; unit_walk 1). A forgotten flag after a ware change is a latent stale-state bug, not seen at once (hidden cross-system mutation).
- Walk-to-house and goal building: `houseGoal`/`startWalkTo`/`routeGoalOf` live in unit_walk.cpp:99-110 and unit_interaction.cpp:556; field work uses `walkUnitTo` directly (house_work 977). Plausibly fine; not a measured duplicate.

Topic mixing in files: house_work.cpp = indoor production + woodcutter/fisher field work + tree/fish search (473-660) + house animation free functions (1100-1130+) + training phase. group_order.cpp = fixed-point log2/exp2 math (33-60), command `apply` overloads (459-500), formation slots, member orders, follow target. unit_interaction.cpp contains build-site helpers (siteExitTile 845, pushOffDugTile 880) and jam accessors (895-905) not interaction.

Hidden cross-system mutations: updateWork writes House (wareIn, wareOut, workState, order, workAnimStart), Terrain (digOre 887), events and logistics flag in one function. `leaveHouse`/`enterHouse` mutate Unit.insideHouse and house.worker invariants from many tasks.

Hotspots by git: not collected (see top).

## 4. Target shape

**Pattern for a new system or task (direction):** one `<system>_task.hpp` in the existing header style declaring its `XTask` (POD, phase enum, `visit`), and one `src/<system>.cpp` holding `World::updateX` as a thin phase switch: each phase is a named static function `phaseName(Ctx&)` of <= 40 lines, with a small `XContext{World&, id, unit, task, house*}` struct built once. Shared micro-helpers (`isIdle`, `rngFor`, `markLogisticsDirty`, `unitAtRest`) go in one internal header `src/sim/src/sim_util.hpp`; per-house-type state moves to `<role>_state.hpp` (school, barracks, inn, market). Dispatch: a single ordered `kTaskUpdaters` list of member pointers used by both calls in updateUnit.

**Split plan (safe order, each step behaviour-preserving, verified by existing determinism and scenario tests):**
1. Extract `sim_util.hpp` (isIdle x5, rngFor, logistics-dirty helper). Low risk, ~0.5 session.
2. Move house animation and training phase out of house_work.cpp to `house_animation.cpp` (header already exists); fieldwork to `field_work.cpp`; leave `house_work.cpp` as indoor cycle. Pure move, ~1 session.
3. Split updateFieldWork per FieldStep and updateWork per phase into named functions. Medium risk (timing-critical order), ~1-2 sessions.
4. group_order.cpp: move math to core or `group_math.hpp`, `apply` overloads to `group_commands.cpp`, followTarget/checkOrderDone to `group_follow.cpp`. ~1 session.
5. unit_interaction.cpp: move siteExitTile/pushOffDugTile/jam to build/jam files. 0.5 session.
6. Single task-updater list in updateUnit. Medium risk; guarded by replay tests.
7. House per-role state (variant or nested structs): changes save format and archive offsets, so a version bump and loader; do last and only if house mechanics keep growing. High risk.

**Already good, keep:** POD variants for Action/Task with append-only indices; Phase enum per task; the interaction rule table in unit_interaction (kRows 322) and one-function-per-rule style; `visit` archive description with invariants checked on load; RNG streams keyed by domain/salt/subject/tick (deterministic); data-driven `HouseEconomy` rather than per-house code; explicit module includes.

**Severity summary:** high (maintenance): House union grows per mechanic; hand-ordered duplicated updater lists (unit_walk.cpp:351-380); 33 manual logistics-dirty sets. Medium: isIdle x5, 25 inline RNG keys, mixed-topic files, WorkTask dual meaning. Low: raw line counts of unit_walk/unit_interaction, Group struct.
