# Combat architecture (`kr::sim`)

**Status.** How combat inside `kr::sim` works today: who counts as an enemy, how a warrior fights in melee and at range,
how projectiles fly, how units lose hit points and die, and how groups fight, storm and attack houses. Each file below
holds one mechanism with its rules, inputs and outputs, invariants, deviations from Remake, gaps and test coverage;
there is no global gap list. Behaviour is bound by [ADR-0011](../../decisions/0011-combat.md) and
[ADR-0009](../../decisions/0009-movement.md). Tick order, state ownership and saves are in [sim.md](../sim.md) and
[saves.md](../saves.md), not repeated.

**Scope.** In: whatever makes a unit hit, shoot, take damage or die, and the group orders that start a fight. Out:
walking, routes, pushing and formations ([../movement/README.md](../movement/README.md)); a house's damage and
destruction as a building ([../economy/houses/lifecycle.md](../economy/houses/lifecycle.md)); barracks recruiting,
hunger and feeding ([../economy/people/](../economy/people/)); fog ([../../design/fog-of-war.md](../../design/fog-of-war.md));
selection, order input, hit bars and sound in `src/game`, which belong to the UI document (D7). Numbers (damage, hit
points, ranges, reload times) live in the data files of [data-files.md](data-files.md), never here. Deviation numbers
refer to [deviations.md](../../design/deviations.md) (Polish, section "Ruch i walka").

**Words.** *Fight action*: the unit's striking or shooting state. *Locked*: a fight the unit cannot leave until it ends.
*Storm*: a group run at an enemy at raised speed. *Approach cell*: a tile next to a house from which a unit hits it.

## Contents

| File | Holds |
|---|---|
| [detection/enemy-and-policy.md](detection/enemy-and-policy.md) | alliances, enemy detection, target choice, soft rules, policy flags |
| [fight/melee.md](fight/melee.md) | `FightAction`, strike order, damage, locked actions, exchange blocking |
| [fight/ranged.md](fight/ranged.md) | ranged fight, range and minimum range, hold for shot, retreat |
| [fight/projectiles.md](fight/projectiles.md) | launch and aim, flight, landing, friendly fire, snapshot |
| [life/hit-points-and-death.md](life/hit-points-and-death.md) | hit points, regeneration, `DieTask`, a dying unit in saves, killed events |
| [groups/group-fighting.md](groups/group-fighting.md) | `GroupOrderKind`, attack order on a unit, follow target, retaliation, member death |
| [groups/house-attack.md](groups/house-attack.md) | attack house order, approach cells, retry, damage, ranged fire on houses |
| [groups/storm-and-abandon.md](groups/storm-and-abandon.md) | storm run, delay by row, speed factor (#27), abandon walk |
| [data-files.md](data-files.md) | `combat.json`, `CombatRules`, unit stats from `unit.dat`, hit point and damage tables |

## Where combat runs in the tick

Phase numbers are those of [sim.md](../sim.md); the order is a contract.

| Phase | Combat work | Function |
|---|---|---|
| 2 | Hit-point regeneration of alive units | `regenerateHitPoints` |
| 6 | Group orders: each member takes its order task, a finished order ends | `updateGroups` |
| 7 | Per unit: enemy check at each tile and on arrival, then the fight, storm or house attack step | `checkForEnemy`, `updateFight`, `updateStorm`, `updateHouseAttack` in `updateUnits` |
| 10 | Projectiles fly and land: hit points and house damage | `updateProjectiles` |
| 11 | `OrderGroup*` commands, validated by the gate | the `apply` overloads in `group_order.cpp` |

Movement is called by combat through the member task of
[../movement/groups/orders-and-member-task.md](../movement/groups/orders-and-member-task.md) (`takeMemberOrder`,
`checkOrderDone`); movement calls combat at `checkForEnemy` and in the interaction (`fightBlocksExchange`,
`enemyBlocksPush`).

## Events out

`UnitDied`, `UnitRemoved`, `GroupDied`, `HouseDamaged`, `HouseDestroyed`, `HouseStruck`, `HandAttacked`, `UnitAttacked`,
`ProjectileFired`, `ProjectileNear`, `RangedAim`. Their fields are in `world_event.hpp`; the UI and audio read them, the
simulation never reads them back.
