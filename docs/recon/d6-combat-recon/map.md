# D6 "Combat and movement": recon map

Mapping only, for doc-writer agents. Facts come from line counts (Grep count) and the headers and function lists of the
files named; nothing was run. Token estimates: code and tests 13 and 12 tokens per line, Polish prose (ADR, design,
research) 35, English prose 30. They are rough (plus or minus 25%). Function ranges are line ranges inside big files
so a writer reads a range, never the whole file.

## 1. Recommendation: two trees

`docs/architecture/movement/` and `docs/architecture/combat/`, each with its own `README.md`, plus one added line each in
`docs/architecture/README.md` (19 lines; the README agent edits it with a targeted Edit). Reason: movement (grid,
paths, steps, interaction, animals, group orders) is a layer under combat, and a slice that changes pushing must not
open a combat file. Group fighting, storm and house attack sit in `combat/` because they are orders and fights, not
walking. One tree would be ~28 files, past what economy (24 files) shows is browsable.

## 2. Inventory (lines)

### 2.1 Simulation code, `src/sim` (hpp under `include/kr/sim/`, cpp under `src/`)

| Area | Files (lines) |
|---|---|
| Passability, grid | passability.hpp 186, passability.cpp 249, direction.hpp 60, terrain_kind.hpp 49 (bits only) |
| Walk areas | walk_connect.hpp 110, walk_connect.cpp 139, walk_area.hpp 22, walk_area.cpp 97 |
| Occupancy, jam | occupancy.hpp 110, occupancy.cpp 107, jam_meter.hpp 45, jam_meter.cpp 63 |
| Unit placement | placement.hpp 74, placement.cpp 107; `World::canPlaceUnit/createUnit/insertUnit/insertGroup` in world.cpp 180-260 |
| Pathfinder | pathfinder.hpp 151, pathfinder.cpp 260 |
| Walk, routes | unit_walk.cpp 532 (68-250 route goals and planning; 254-395 `updateUnit` mixed with economy; 430-532 `updateWalk`, `startStep`, `stand`), door_walk.hpp 47 (house entry caller side) |
| Interaction | unit_interaction.cpp 803 (181-300 waits; 296-500 push, exchange, dodge, avoid; 496-630 side step, `checkForObstacle`, `markWaiting`; 632-803 exchange, `getOutOfTheWay`, `siteExitTile`, `jamAt`, `walkAside`) |
| Animals | animal_steer.cpp 172 |
| Unit record | unit.hpp 975 (relevant 93-405 actions and `MemberOrderTask`, 760-975 `Unit`), unit.cpp 34, unit_kind.hpp 18, unit_kind.cpp 27, unit_idle.hpp 15, entity_id.hpp 41 |
| Groups | group.hpp 132, group_link.cpp 49, group_split.cpp 158, group_order_gate.hpp 35, group_order_gate.cpp 23, formation_assignment.hpp 54, formation_assignment.cpp 199 |
| Group orders | group_order.cpp 1000 (movement parts: 1-250, 451-800, 947-1000; combat parts: 254-450, 793-947) |
| Combat detect, policy | combat_detect.hpp 51, combat_detect.cpp 204, combat_policy.hpp 83, combat_policy.cpp 104 |
| Fight | combat_fight.hpp 25, combat_fight.cpp 312 |
| Group in fight | group_combat.hpp 20, group_combat.cpp 174, group_ranged.cpp 48 |
| Projectiles | projectile.hpp 55, projectile.cpp 409 |
| Death, hp | unit_death.cpp 199; `regenerateHitPoints` called at world.cpp 977 |
| Storm, abandon | storm.cpp 44, abandon_walk.cpp 27 |
| House attack | house_attack.cpp 226, house_cells.hpp 51 |
| Shared declarations | world.hpp 1563 (never read whole: Grep the member names a file needs), command.hpp 286 (`OrderGroup*` only), world_event.hpp 297 (combat events only), world_save.cpp 566 (group, unit, projectile blocks only, via Grep) |

Excluded though they touch the topic: `fog.cpp` and `player_view.cpp` (fog), `goal.hpp/.cpp` (mission goals, ADR-0025),
`event_state.*` (mission events), `src/game` group_march, group_attack, group_panel, unit_pick, unit_sprites,
projectile_sprites (UI and render, D7), `src/content` mission unit import. Pointers to them are one line.

### 2.2 Data and parsing, `src/data` and `assets_src`

| File | Lines |
|---|---|
| assets_src/units/combat.json 57, movement.json 28, units.json 63 | 148 |
| src/data combat_rules.hpp 153, combat_rules.cpp 406, movement_rules.hpp 140, movement_rules.cpp 238 | 937 |
| src/data unit_types.hpp 223, unit_types.cpp 574, unit_dat.hpp 124, unit_dat.cpp 137 | 1058 (read only the combat and movement fields) |

### 2.3 Tests

Sim: unit_walk_test 478, unit_test 479, pathfinder_test 562, road_route_test 248, passability_test 275,
walk_connect_test 187, walk_area_test 95, interaction_test 1134, push_test 344, jam_meter_test 49, animal_test 509,
group_order_test 1487, formation_assignment_test 207, combat_detect_test 274, combat_policy_test 70, combat_fight_test
554, combat_melee_anchor_test 357, combat_hp_test 225, combat_life_anchor_test 300, projectile_test 331,
projectile_anchor_test 1, house_attack_ranged_test 279, storm_state_test 97, unit_thought_test 59 (economy, skip),
world_save_dying_test 206. Data: combat_rules_test 195, combat_kam_remake_test 57, movement_rules_test 171,
unit_types_test 427, unit_types_kam_remake_test 126, units_kam_remake_test 203, unit_dat_test 159.
Content: mission_units_test 919 (placement through missions, pointer only).

Scenarios (`tests/data/scenarios/`, ~40 lines each, run by tests/content scenario_files_test 346 and
scenario_file_test 1233): march_obstacle, march_column_pass, march_mountain_detour, group_link, group_split,
melee_9v9_pike_scout, melee_9v9_sword_axe, result_counters_melee, warrior_civilian_switch, attacking_order_target,
archer_enemy_too_close, archer_range_edge, archer_retreat, archers_stationary_target, archers_house_blocked,
archers_house_close, archers_house_crowd, event_group_walk_timed. Owned by other trees, cited for evidence only:
fog_* walk/attack scenarios, ai_attack_*, ai_defence_*, barracks_group_*, feed_*, starvation_*.

### 2.4 Documents

| Kind | Files (lines) |
|---|---|
| ADR (Polish) | 0008-units 89, 0009-movement 121, 0011-combat 270, 0014-astar-route-shape 71; 0012 and 0013 are Superseded (mode removed in session 52, history only), 0010 UI skip |
| Design (Polish) | combat.md 598 (E1-E16 mechanisms, sections: E3-E4 lines 139-189, E5-E6 189-233, E7 233-253, E8-E9 253-317, E10-E11 317-349, E12-E13 349-387, E14 387-410, E15 410-428, E16 428-469, data 503-522, open questions 559-598), friendly-fire.md 225, deviations.md 145 (section "Ruch i walka" lines 92-122, #13, #14, #27, #50), alt-movement-mode.md 56 and alt-movement-v2.md 171 (superseded, skip), mechanics-notes.md 24 (no movement content) |
| Research (Polish, `docs/research/kam-remake/`) | pathfinding 318, unit-walk 267 (Q1 step 7-58, Q2 interaction 58-119, Q3 walk start/end 119-164, constants 164-192, update order 192-206, extras 213-260), unit-walk-animation 92, unit-animal-movement 208, unit-group-orders 240, unit-group-walk-start 64, unit-placement 270, terrain-pace 103, combat-alliances 108, combat-warrior 258, combat-fight 373, combat-group 300, combat-projectiles 289, combat-house-attack 244, combat-archer-house-route 88, combat-tiebreaks 83, combat-ui-hp-owner 66; tech-stack/group-movement-algorithms 94 |
| Recon | f164-occupancy-recon/diagnosis 93 and fix-handover 30 (occupancy bug history) |
| Existing architecture | sim.md 193 (tick table, state ownership; read lines 1-60 and 70-130), overview.md 109, saves.md 63 |

## 3. Proposed tree (path, mechanism, main sources, ~lines)

All paths under `docs/architecture/`. Source reading is code only; per-agent totals are in section 4.

### movement/

| File | Mechanism | Main sources |
|---|---|---|
| `README.md` | contents, scope, tick table (phases 6, 7), words, interface for AI | sim.md, this map |
| `grid/passability.md` | passability kinds, per-tile bits, `canStepDiagonal`, `Direction`, dirty update | passability.* 435, direction.hpp 60, passability_test 275 |
| `grid/walk-areas.md` | `WalkConnect` area ids, road areas (4-neighbour), `WalkArea` cost window | walk_connect.* 249, walk_area.* 119, tests 282 |
| `grid/occupancy.md` | `UnitOccupancy`, vertex occupancy, rebuild, invariants (world_check) | occupancy.* 217, world.cpp 150-230, f164 recon 123 |
| `grid/unit-placement.md` | spiral search, `canPlaceUnit`, `closestTile`, `reachableWalkTarget` | placement.* 181, world.cpp 180-260, unit-placement research 270 |
| `pathfinding/astar.md` | search from the unit, heap, costs, route shape, limits | pathfinder.* 411, ADR-0014, pathfinding research 318, pathfinder_test 562, road_route_test 248 |
| `pathfinding/route-goals.md` | `RouteGoal`, `RouteMode`, `walkUnitTo`, house goal, `planRoute`, `takeNewGoal`, door walk | unit_walk.cpp 68-250, door_walk.hpp 47 |
| `walking/step-and-walk-action.md` | `WalkAction`, `startStep`, `updateWalk`, speed, diagonal, `stand`, per-unit update order | unit_walk.cpp 254-532 (economy part skipped), unit-walk Q1, Q3, Q5, unit_walk_test 478 |
| `interaction/obstacles-and-waiting.md` | `checkForObstacle`, status, `waitVertex/Reserved/Animal/Doorway`, `markWaiting`, thresholds | unit_interaction.cpp 181-300, 553-630 |
| `interaction/push-exchange-dodge.md` | push, pushed, exchange, dodge, avoid, side step, `getOutOfTheWay`, site exit | unit_interaction.cpp 296-550, 632-803, push_test 344 |
| `interaction/jam-meter.md` | `m_jam` per tile, decay period, effect on `getOutOfTheWay` and routes | jam_meter.* 108, unit_interaction.cpp 779-790, jam_meter_test 49 |
| `animals/steer.md` | `SteerAction`, `VanishTask`, turn weights, stuck timeout, diagonal rule (#14) | animal_steer.cpp 172, animal_test 509, unit-animal-movement 208 |
| `units/unit-record.md` | `Unit` fields, action and task variants, saved order, `UnitDefinitions`, `InteractionStatus` | unit.hpp 93-405, 760-975, unit.cpp, unit_kind.*, ADR-0008, unit_test 479 |
| `groups/group-record.md` | `Group`, members, flag bearer, link, split, `insertGroup`, slots per row | group.hpp 132, group_link 49, group_split 158 |
| `groups/orders-and-member-task.md` | walk order, halt, `MemberOrderTask`, `takeMemberOrder`, `updateGroups`, `checkOrderDone`, pushback limit | group_order.cpp 1-250, 539-800, 947-1000 |
| `groups/formations.md` | slot assignment (exact and greedy), `groupOffset`, turn and row change | formation_assignment.* 253, tests 207, group-movement-algorithms 94 |
| `groups/order-commands.md` | `OrderGroup*` commands, `mayOrderGroup`, gate, late order rule (#13), `OrderSource` | group_order.cpp 451-537, group_order_gate.* 58, command.hpp excerpt |
| `data-files.md` | movement.json sections and `MovementRules`, units.json movement fields | movement.json 28, movement_rules.* 378, movement_rules_test 171 |

### combat/

| File | Mechanism | Main sources |
|---|---|---|
| `README.md` | contents, scope, tick table (phases 2, 6, 7, 10), events out | sim.md, this map |
| `detection/enemy-and-policy.md` | alliances, enemy detection, target choice, soft rules, policy flags | combat_detect.* 255, combat_policy.* 187, combat-alliances, combat-tiebreaks, combat-warrior Q1-Q2 |
| `fight/melee.md` | `FightAction`, strike order, damage, locked actions, exchange blocking | combat_fight.* 337, combat-fight 373, tests 911 |
| `fight/ranged.md` | ranged `FightAction`, range and minimum range, hold for shot, retreat, ranged group order check | combat_fight.cpp ranged part, group_ranged 48, group_order.cpp 908-947 |
| `fight/projectiles.md` | launch and aim, flight, landing, friendly fire, snapshot | projectile.* 464, combat-projectiles 289, friendly-fire 225, projectile_test 331 |
| `life/hit-points-and-death.md` | hp, regeneration, `DieTask`, dying unit in saves, killed events | unit_death.cpp 199, `regenerateHitPoints`, combat_hp_test, combat_life_anchor_test, world_save_dying_test |
| `groups/group-fighting.md` | `GroupOrderKind`, attack order on a unit, follow target, in-fight predicates, retaliation, member death | group_combat.* 194, group_order.cpp 254-327, 793-908, combat-group §1,§4-§6, combat-warrior Q3-Q5 |
| `groups/house-attack.md` | attack house order, approach cells, retry, damage, `checkHouseAttack`, ranged on houses | house_attack.cpp 226, house_cells.hpp 51, group_order.cpp 327-450, combat-house-attack 244, combat-archer-house-route 88 |
| `groups/storm-and-abandon.md` | storm run, delay by row, speed factor (#27), abandon walk | storm.cpp 44, abandon_walk.cpp 27, group_order.cpp 394-433, storm_state_test 97 |
| `data-files.md` | combat.json, `CombatRules`, unit stats from unit.dat, hp and damage tables | combat.json 57, combat_rules.* 559, unit_dat.* 261, tests 252 |

Placement note: the `combat/groups/` directory holds group-level combat orders; the walk and formation orders stay in
`movement/groups/`. The economy tree already owns groups joining from barracks, hunger and feeding
(`economy/people/`); link by pointer.

## 4. Writer agents and reading sets

Each set below is the agent's whole reading budget; fixed overhead ~40k; the limit is 150k, so the reading set and
the output (about 4 files of 50-120 lines, ~12k) must stay under ~110k. All sets are well under, with room for
Grep-ing `world.hpp`, `command.hpp`, `world_event.hpp`.

| Agent | Files written | Reads (est. tokens) | Total with overhead |
|---|---|---|---|
| W1 grid and animals | `movement/grid/passability.md`, `walk-areas.md`, `occupancy.md`, `unit-placement.md`, `animals/steer.md` | passability+direction 6k, walk areas 5k, their tests 7k, occupancy 3k, world.cpp slices 2k, f164 recon 4k, world_check occupancy Grep 1k, placement 2.5k, unit-placement research 9.5k, animal_steer 2k, animal_test 6k, animal research 7k, ADR-0009 pkt 9 2k, ADR-0004 bits 1k: ~58k | ~110k |
| W2 paths and walking | `pathfinding/astar.md`, `route-goals.md`, `walking/step-and-walk-action.md` | pathfinder 5.4k, pathfinder_test 6.7k, road_route_test 3k, pathfinding research 11k, ADR-0014 2.5k, ADR-0009 4k, unit_walk.cpp 6k, door_walk 0.6k, WalkAction in unit.hpp 2k, unit_walk_test 5.7k, unit-walk research 9k, walk-animation 3k, terrain-pace 3.5k, movement.json: ~63k | ~115k |
| W3 interaction and unit record | `interaction/obstacles-and-waiting.md`, `push-exchange-dodge.md`, `jam-meter.md`, `units/unit-record.md` | unit_interaction 10.4k, jam 1.4k, interaction_test 13.6k, push_test 4.1k, jam test 0.6k, unit-walk Q2 and extras 3.5k, ADR-0009 4k, deviations 1k, unit.hpp 7k, unit.cpp, unit_kind, ADR-0008 3k, unit_test 5.8k, world.hpp Grep 2k: ~58k | ~110k |
| W4 groups and movement data | `groups/group-record.md`, `orders-and-member-task.md`, `formations.md`, `order-commands.md`, `data-files.md` | group.hpp, link, split 4k, gate 0.8k, group_order.cpp movement ranges 7.8k, formation 3.3k, formation_test 2.5k, group_order_test (Grep by area, ~800 of 1487 lines) 10k, 6 scenarios 2.5k, unit-group-orders 8k, group-walk-start 2.2k, group-movement-algorithms 3.3k, ADR-0009 4k, command.hpp excerpt 1k, movement_rules 5k, movement_rules_test 2k, deviations #13 #50 0.5k: ~58k | ~110k |
| W5 detection, melee, ranged | `detection/enemy-and-policy.md`, `fight/melee.md`, `fight/ranged.md` | detect 3.3k, policy 2.4k, detect test 3.3k, policy test 0.8k, alliances 3.8k, tiebreaks 2.9k, combat-warrior 9k, combat.md E3-E7 5k, combat_fight 4.4k, fight test 6.7k, melee anchor test 4.3k, combat-fight research 13k, group_ranged 0.6k, group_order 908-947 0.5k, 5 archer and melee scenarios 2k, ADR-0011 pkt 1-8 (lines 20-110) 3k: ~66k | ~120k |
| W6 projectiles, death, storm | `fight/projectiles.md`, `life/hit-points-and-death.md`, `groups/storm-and-abandon.md` | projectile 6k, projectile_test 4k, combat-projectiles 10k, friendly-fire 8k, combat.md E8-E11, E15 3.5k, unit_death 2.6k, hp test 2.7k, life anchor 3.6k, dying save test 2.5k, ui-hp-owner 2.3k, storm+abandon 1k, storm test 1.2k, group_order 394-433 0.5k, ADR-0011 pkt 9-14 3k, world.cpp regen 0.5k: ~54k | ~105k |
| W7 group combat, house attack, combat data | `groups/group-fighting.md`, `groups/house-attack.md`, `data-files.md` (combat) | group_combat 2.5k, group_order combat ranges 4.5k, group.hpp 1.7k, group_order_test (Grep) 6k, combat-group 10k, combat.md E12-E14, §5 4k, 3 scenarios 1.5k, house_attack 2.9k, house_cells 0.7k, house_attack_ranged_test 3.4k, combat-house-attack 8.5k, archer-house-route 3k, archers_house scenarios 1.5k, economy lifecycle.md (damage pointer) 2k, combat_rules 7k, combat_rules_test + kam_remake 3k, unit_dat 3.4k, ADR-0011 pkt 11-12 and 15 2k: ~68k | ~120k |
| W8 READMEs | `movement/README.md`, `combat/README.md`, targeted Edit of `architecture/README.md` | sim.md 5.5k, overview 3k, economy README 2.6k, architecture README 0.6k, deviations "Ruch i walka" 1k, this map, Grep of member names to verify the tick table: ~20k | ~65k |

Disjointness: every file path appears under exactly one agent. Data-files: movement's with W4, combat's with W7 (same
name, different directories). The only overlapping reads are group.hpp, group_order.cpp (disjoint ranges) and ADR
0009 and 0011 (read-only). W8 can start in parallel (file names above are fixed) but should review the finished
Contents rows afterwards; if a writer renames a file the orchestrator relays it.

Cross-links the writers must keep: movement files point to combat only for `checkForEnemy` (unit_walk.cpp 430) and the
interaction `fightBlocksExchange` and `enemyBlocksPush` (unit_interaction.cpp 688-696); combat/groups files point to
`movement/groups/orders-and-member-task.md` for `takeMemberOrder` and `checkOrderDone`.

## 5. Risks and size notes

- `world.hpp` 1563 and `unit.hpp` 975 are too large to read; writers Grep member names and read ranges only.
- `unit_interaction.cpp` 803 and `group_order.cpp` 1000 are split between agents by line range; no one writes both
  halves of a mechanism: `takeMemberOrder` (622-713) belongs to W4 although it also starts fights.
- Test volume is the heaviest read (`group_order_test` 1487, `interaction_test` 1134): writers Grep the `TEST_CASE`
  names first and read only cases of their mechanism.
- Polish sources: the writers read Polish and write English; terms follow the code (`orderTile`, `FightAction`).
- Several files may exceed 120 lines if the mechanism is dense (`melee`, `step-and-walk-action`, `obstacles-and-waiting`);
  tell writers to split rather than pass ~120 (a split adds a README row, so W8 must be told).

## 6. Questions the code cannot answer

1. **One tree or two?** I recommend two (`movement/`, `combat/`); the owner decides, the layout above depends on it.
2. **Dangling pointer.** deviations.md #50 says the list of the remaining differences is in `sim-differences.md`,
   which does not exist anywhere in the repo; the B12-B14 differences (slot assignment, route without cache, blow
   order) are not found by that label in any ADR or design note (Grep found no `B12`..`B14`). Which document is the
   authority for the combat and movement deviation list; may the new trees carry it and #50 be re-pointed?
3. **Superseded modes.** ADR-0012 and 0013 (alternative and flow movement) are removed; should the trees say so in a
   single "removed" line each (recommended) or keep no trace?
4. **Scope of units.** Do `units/unit-record.md` and the unit data in `units.json`/`unit_dat` belong to D6, or is unit
   definition its own subsystem (ADR-0008, also used by economy: school, barracks)? Recommended: D6 owns the
   `Unit` record and action/task machinery, economy keeps its task structs by pointer.
5. **UI side.** `src/game` group_march, group_attack, group_panel, unit_pick (march preview, attack targeting,
   selection) are left to D7; confirm. Same for the fog rules on orders (`believesPassable`,
   `reachableWalkTarget`, fog-of-war.md "Unreachable target"): pointer to the fog document, not described.
6. **Which design elements are implemented.** combat.md E1-E16 is a design note with open questions (section 8) and
   "Wycinki implementacji" (section 9); the writers must separate what the code does from what the note still
   proposes. Please confirm that combat.md "Miękkie reguły" (section 4) and section 7 "Kandydaci na odstępstwa" are
   either all done or list which are still open, as the code alone cannot show a rule that was decided not to be built.
7. **friendly-fire.md.** It is an analysis plus a proposal ("Propozycja" section 6, "Otwarte" 7); is the strengthened
   variant adopted (deviations list `projectiles.friendlyFire` as set) or still open? The projectile file needs one
   answer.
8. **Animals in combat.** Whether wild animals take part in detection or hits (only wander and vanish are in
   `animal_steer.cpp`) is a gameplay intent question for the owner; writers will state only what the code does.
9. **Test coverage statements.** The CLAUDE.md test rule (critical tests only) means many mechanisms have no unit
   test by design; should the "Test coverage" paragraph of each file say "none by design" or list the gap? Economy
   files should show the form; the writers will follow it unless told otherwise.
10. **Superseded-comment history.** Code comments cite `ADR-0009 pkt N` and `combat.md E15`; the trees will cite these
    ids as pointers (as economy does with `L5`, `P11`), which the CLAUDE.md "no history" comment rule allows only in
    docs. Confirm that is intended.
