# Group in a fight and the attack order on a unit

Part of the combat architecture (contents: the `combat/README.md`, written separately). Today's code:
`group_combat.cpp/.hpp`, `group_order.cpp` (`orderGroupAttackUnit`, `issueGroupAttack`, `updateGroups`, `orderRepeat`,
`followTarget`), `group_order_gate.cpp`, `group_ranged.cpp`. The group record is `Group` in `group.hpp`; the member's
order, `takeMemberOrder` and `checkOrderDone` are in
[../../movement/groups/orders-and-member-task.md](../../movement/groups/orders-and-member-task.md).

## Words

- **Offenders**: `Group::offenders`, the enemy warriors a member picked a fight with, in the order picked, no
  duplicates. A dead one stays until the next prune.
- **In a fight** (`memberInFight`): the member's action is a `FightAction` against a warrior that is alive and not
  dying. A fight with a civilian does not count. `groupInFight` is "some member", `allMembersInFight` "every member".
  Derived from the actions, never saved.
- **Ranged group** (`isRangedGroup`): the flag bearer (`members.front()`) shoots.

## Per group, every tick (`updateGroups`)

Before the units, so a member takes an order and walks in the same tick. In order:

1. A `targetUnit` that is gone, dead or dying is forgotten, a dead `targetGroup` too.
2. The hunger check (economy, [../../economy/people/warrior-feeding.md](../../economy/people/warrior-feeding.md)).
3. Every `fightCheckEvery` ticks counted from `bornTick`: `checkForFight` (prune, then help).
4. Every `orderDoneEvery` ticks from `bornTick`, unless the group is "fighting" (melee: `groupInFight`; ranged:
   `allMembersInFight`): `followTarget` for `AttackUnit`, `checkHouseAttack` for `AttackHouse`
   ([house-attack.md](house-attack.md)), else `checkOrderDone`. A fighting group keeps the formation where the fight put it.
5. `takeMemberOrder` for every member.

The periods are `group` in `movement.json` (see [../../movement/data-files.md](../../movement/data-files.md)); the follow numbers are `fight` in
`combat.json` ([../data-files.md](../data-files.md)).
Fight help draws from a `GroupCombat` stream keyed by seed, group slot and tick, so the result does not depend on
memory order.

## How a fight enters the list

`notePickedFight` adds the enemy when it is a warrior, is not on the list and the list is below `kMaxOffenders`.
It is called by the three places a member picks an enemy: the unit's own enemy check while walking, a fight changing
its opponent, and the storm's tile check. Detection itself is in
[../detection/enemy-and-policy.md](../detection/enemy-and-policy.md).

## Prune (`pruneOffenders`)

- Always removed: dead or dying, and no longer an enemy.
- A melee group with at least one melee offender (decided on the whole list, the dying included) keeps only the ranged
  offenders some member fights now and the melee offenders whose group some member fights now. When no member fights,
  every offender goes at once.
- A ranged group applies only the first rule.
- When the prune removes the last offender, `orderRepeat(forced)` returns the group to its order.

## Help (`checkForFight`)

For each member not in a fight, in member order:

- **Melee**: keeps the offender it already attacks (`attackingUnit`), else draws one from the list. It gets a
  `Walk` to the offender's next tile (not exact, forced). A fight starts by itself when it arrives.
- **Ranged**: of the offenders in range (`withinRangedRange`) the last in the list wins; it gets a pending `Fight`.
  When none was ordered and no member fights, the list is cleared and `orderRepeat` runs.
- A member that never had an order gets one standing on its tile, facing the group's way.

## Attack order on a unit

`orderGroupAttackUnit` refuses a dead or dying target, a non-enemy, and (except from `OrderSource::Mission`) a unit
the owner's fog does not know; fog rules are in [../../../design/fog-of-war.md](../../../design/fog-of-war.md). It clears
the offenders and the correction count (the command clears them, its repeats do not), then `issueGroupAttack`:

- **Melee**: a formation walk to the target's next tile at the order, with the order's facing or the leader's; then
  `order = AttackUnit`, `targetUnit`, `targetGroup` (the target's group, empty for a civilian), no facing (`orderFacing`
  off), every member's `attackingUnit` set and its slot made not exact.
- **Ranged**: a station from `rangedAttackStation` (`group_ranged.cpp`), facing the target; no station ends the order
  silently. Members shoot from the station; the shooting side is in [../fight/ranged.md](../fight/ranged.md).

There is no member-to-enemy assignment: a member fights whatever its own check finds near it.

## Following the target (`followTarget`)

- **Melee**: when the target's next tile differs from `orderTile`, a ticker counts the check; the order is reissued when
  the ticker is a multiple of `max(round_half_even(octile distance leader-target) / followDistanceDivisor, 1)`, so a far
  target is followed less often. The octile distance is integer (`max + followOctileMinor100/100 * min`). Idle members
  go back to their slots and keep heading for the target.
- **Ranged**: only a target out of range of the station is followed, at once.
- **Target gone**: the member of the target's group nearest the leader (squared distance, lower index on a tie) becomes
  the new target; none left ends the order (`None`, members' tasks cleared, no turn).

## `orderRepeat`

`None` halts on `orderTile`; `WalkTo` walks there again; `AttackUnit` attacks again while the target lives;
`AttackHouse` attacks again while the house lives and is an enemy's; `Storm` does nothing (a storm is not resumed).

## Order gate

`acceptsGroupOrder(context, source)`: a melee group in a fight takes no order from a player, AI or script; a ranged
group does; `Mission` always. Storm adds a group-type test and refuses a fight ([storm-and-abandon.md](storm-and-abandon.md)).
`mayOrderGroup` is the command-time check: the order is judged when it runs, so a late order is dropped whole
(deviations #13). The commands are in `movement/groups/order-commands.md`.

## Invariants

- The order of `offenders` and of members decides the help, so both are stable lists, never hashed containers.
- No duplicate offender: a load rejects one (`combat_fight_test`).
- `groupInFight` equals the gate's `inFight`; both come from the actions only.

## Deviations from Remake

- #13: late order rejected whole. #20 (melee fighting a civilian switches to a warrior) was rejected; behaviour is
  Remake's. The ADR-0011 deviations #17 to #19 and #21 to #24 were withdrawn; behaviour is r16397.
  [deviations.md](../../../design/deviations.md)
- The follow distance is integer arithmetic where Remake uses floats.

## Gaps

Proposed, not built (combat.md section 7, neutral): a signal when a ranged attack finds no route (K1); keeping
offenders one period after the last fight instead of forgetting them (K8); leaving a forced fight (K11).
Member death repeats the group's order, unforced, when the group is not in a fight: see [../life/hit-points-and-death.md](../life/hit-points-and-death.md).

## Tests

`group_order_test`: the gate ("order gate follows the Remake rule", "Melee in a fight refuses orders and archers
take them", context reports ranged), command ownership, ranged attack station cases ("A ranged group's attack ..."),
"A group following a walking target gives the same state". `combat_fight_test`: offenders saved, noted in a melee
fight, `MemberOrderTask` fight fields, group help walks and fights through a save. `world_save_test`: "An attack order
marches on the target's next tile". Scenarios `attacking_order_target`, `melee_9v9_pike_scout`,
`melee_9v9_sword_axe`, `archer_retreat`. No dedicated test: `pruneOffenders` rules, `followTarget` period and chain
to the target's group.
