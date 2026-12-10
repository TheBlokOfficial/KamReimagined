# Attack on a house

Part of the combat architecture. Today's code: `house_attack.cpp` (`updateHouseAttack`, `updateRangedHouseAttack`),
`house_cells.hpp`, `group_order.cpp` (`orderGroupAttackHouse`, `issueGroupAttackHouse`, `checkHouseAttack`,
`takeMemberOrder` branch), `damageHouse` in `world_houses.cpp`. Group side of fights:
[group-fighting.md](group-fighting.md).

## What it does

The group gets one order; every member then attacks the house on its own, with no formation and no slot. Melee strikes
for a fixed damage, shooters stand in a distance band and fire projectiles. The house falls when its damage reaches its
maximum health.

## Group order

- `orderGroupAttackHouse` needs an enemy house the owner knows (fog: [fog-of-war.md](../../../design/fog-of-war.md)); an
  order from `Mission` skips the knowledge test. It clears the offenders and the correction count.
- A remembered house that is already gone (not a mission order): the group walks to its entrance instead, so the hand
  learns of the loss by seeing the footprint empty.
- `issueGroupAttackHouse` sets `order = AttackHouse`, `targetHouse`, clears the unit targets and `orderTileSet`, and
  gives each member a `MemberOrderTask` with pending `AttackHouse`. A member already attacking that house keeps its phase.
- Each `orderDoneEvery` ticks `checkHouseAttack` ends the order (members' tasks cleared, group `None`, no formation)
  when the house is dead or not an enemy's. It never reissues a member's attack.
- After a fight the group's `orderRepeat` issues the attack again while the house lives
  ([group-fighting.md](group-fighting.md)).

## Member (`MemberOrderTask`)

`takeMemberOrder` takes the pending attack: an attack on the house already attacked changes nothing; a walk is given
up through `abandonWalk` ([storm-and-abandon.md](storm-and-abandon.md)); once the action can be interrupted the member
enters phase 0 with `current = AttackHouse`. A walk or a fight taken afterwards ends the attack (`endHouseAttack`, the
only exit that resets phase and house). `updateHouseAttack` runs after the unit's action, so a phase starts in the
tick the previous stay ended. All stays are locked (passers wait, not push) and last at least one tick, since 0 would
mean no limit.

The march is `walkUnitTo(house, reach)`: a route goal "house", reached when the distance to the nearest plan cell
(`houseCells`, squared Euclidean, compared as x100) is within the reach. It is planned again every
`walk.attackHouseRetry` ticks, as a mate may hold the goal cell. The first march starts whenever phase 0 first runs,
however long the member's stay at the order lasted (the start tick is 0 until a march starts).

### Melee phases

| Phase | What happens |
|---|---|
| 0 | march until within `meleeReach`; a march that fell short and ends farther than `meleeCheck` ends the attack |
| 1 | one-tick pause facing the nearest cell unless standing on one |
| 1 / 4 | start the swing: stay `swingTicks`, go to 2 |
| 2 | the strike: stay `recoverTicks`, event `HouseStruck`, `damageHouse(meleeDamage)`; go to 4 |

Melee has no phase 3. The stay is set before the damage, so a strike that destroys the house still ends in its
recovery. Damage ignores attack and defence values.

### Ranged phases

0 marches into the band (too close: stay `rangedTooCloseStay` and end); 1 checks the band, draws the aim delay, adds
the rest of the reload counted from the last shot of any kind, turns to the entrance, holds frame 0; 2 draws (the
slinger splits it in two for its sound, phase 3); 4 fires a projectile at the house, records `lastShotTick`, waits the
cycle, back to 1 without marching. A shot that cannot fly still ends the cycle. Flight and damage of the projectile:
[../fight/projectiles.md](../fight/projectiles.md). Range band and aim numbers: `combat.json` `ranged`.

## Damage and destruction

`damageHouse(house, amount, hand)`: capped at the maximum health (a Done house `houseMaxHealth`, a Wood or Stone site
its progress, a Fenced site 0), reports `HouseDamaged` and, for an attacking hand, `HandAttacked`, and destroys at full
damage. A type with no maximum takes damage without limit and stands. Destruction, tile locks, rubble and unit eviction:
[../../economy/houses/lifecycle.md](../../economy/houses/lifecycle.md).

## Invariants

- Phase, tick and house are set and cleared together (`endHouseAttack`); a load rejects a phase above the last.
- A house freed during the tick ends every attack on it at the next `updateHouseAttack` (the handle fails to resolve).

## Deviations from Remake

None numbered in force. ADR-0011 deviations #18 (reissue an ended attack) and #19 (a too-close shooter steps back)
were withdrawn, so behaviour is r16397: a shooter inside the minimum range stands and drops the task, and nothing gives
it again. A melee pause of one tick in phase 1 follows the research's more exact reading.

## Gaps

Proposed, not built (combat.md section 7, neutral): reissue an attack that ended by distance (K2); step back to the
minimum range (K3); the slinger's reload cycle clamped against a short animation (K10).
Enemy warriors interrupt a melee attack (and the group resumes it). During an attack's stay `findEnemy` offers warriors
only; a civilian met on the march starts a fight and the attack resumes after it (`fightEnemy` sets the attack phase to 0
and makes the march due at once). See [../detection/enemy-and-policy.md](../detection/enemy-and-policy.md).

## Tests

`house_attack_ranged_test` (shot timing from the aim, too-close shooter, shooting on with enemies near),
`world_save_test` ("A house attack order is saved, hashed and ends once its house is destroyed", "A melee group
destroys a house phase by phase, the same after a save", "A house type without maxHealth takes damage without
limit"). Scenarios `archers_house_blocked`, `archers_house_close`, `archers_house_crowd`, `result_counters_houses`,
fog attack scenarios. No dedicated test: the route retry, `damageHouse` on a site.
