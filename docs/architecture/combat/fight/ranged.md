# Ranged fight

Part of the [combat architecture](../README.md). Code: `combat_fight.cpp` (`updateFight`, `updateRangedFight`,
`endFight`), `combat_policy.cpp` (`isRangedUnit`, `rangedRulesOf`, `canInterruptAction`, `rangedMaySearch`),
`combat_detect.cpp` (`withinRangedRange`), `group_ranged.cpp` (`rangedAttackStation`, `rangedStationReaches`) and
`holdForShot` in `group_order.cpp`. Design: [combat.md](../../../design/combat.md) E7; research `combat-fight.md` §3.2,
§4, §5, `combat-warrior.md` Q1 and Q4; [ADR-0011](../../../decisions/0011-combat.md) pkt 6, 12. Numbers:
`assets_src/units/combat.json`, `ranged` section ([data-files.md](../data-files.md)); the shooter types are those with
an entry in `ranged.types`.

## What it does

A bowman, crossbowman or rogue (slinger) with an enemy in range holds the same `FightAction` as a melee unit, but its
cycle aims, then launches a [projectile](projectiles.md) instead of striking. A unit counts as ranged when its type
has group type `Ranged` (`isRangedUnit`); `rangedRulesOf` finds its entry in `combat.ranged.types`, and a type without
one ends the fight at once.

## Mechanisms

- **Who searches.** `checkForEnemy` lets a ranged unit search only while idle (an unlocked stay) and facing its order's
  facing (`rangedMaySearch`; a unit without a member order, or one that names no facing after an attack or a storm,
  may face anywhere). `findEnemy` returns none for a ranged unit that is busy or walking, so archers do not shoot on the
  march. Range and sector are in [enemy-and-policy](../detection/enemy-and-policy.md).
- **Aim.** On step 0 of the cycle, when `delay` is unset, it is drawn as `aimMin + below(aimRandom)` per type. While it
  is above 0 it counts down, the frame holds and `animStep` does not advance. A drawn 0 stays 0 until the shot, so a
  later step 0 in the same cycle does not draw again (one draw per cycle; the rogue's case).
- **Aim sound.** On `aimSoundStep` a `RangedAim` event (unit, type) is emitted.
- **Shot.** On `firingStep`: `fireProjectile(id, opponent, projectile)`, `delay` reset, `Unit::lastShotTick = tick`. A
  shot that cannot fly (no intercept, a full pool) still ends the cycle's aim. Flight and landing are in
  [projectiles](projectiles.md); `UnitAttacked` and `HandAttacked` are raised at launch there.
- **Reload.** `fightEnemy` entering a fight within one cycle of `lastShotTick` sets `animStep = (firingStep + since) mod
  cycle`, so leaving and re-entering a fight does not shoot faster.
- **Validation.** As melee, but the opponent must be within the ranged range of the shooter's `next` (minimum and
  maximum, any direction) and its tile visible to the shooter's hand; a ranged enemy is never a neighbour, so the
  melee reach test is skipped. An invalid opponent unlocks the action, runs `findEnemy`, and a new enemy turns the
  shooter at once without resetting `animStep`.
- **Turning.** Only on step 0 of the cycle, or at once on a new target.
- **End.** `endFight` turns a member's shooter back to its order's facing (which lets it search again); an order that
  names no facing leaves it where it is. Then an unlocked stay of `fight.afterFightStay`.
- **Interrupting.** A locked ranged fight is left for a forced group order (`canInterruptAction(forced)`), a melee one
  never is. An unforced order (the group repeating its order after a member died) does not interrupt it.
- **Attack order on a unit.** `issueGroupAttack` for a ranged group first asks `rangedAttackStation`: the leader's own
  tile when the target is already within range, else the end of a planned route to within `ranged.maxRange100` of the
  target's `next`; no route ends the order silently. The members walk to slots around the station facing the target. A
  member already fighting with that facing is not restarted. `holdForShot` then gives each member that is on its slot
  or already in range a standing order facing the target, so it shoots from where it stands. `followTarget` re-issues
  the attack at once when the station no longer reaches the target (`rangedStationReaches`). Order machinery:
  [orders-and-member-task](../../movement/groups/orders-and-member-task.md), [group-fighting](../groups/group-fighting.md).
- **Houses.** A ranged group's attack on a house and the reload of that shot (`rangedHouseCycle`) are in
  [house-attack](../groups/house-attack.md); shooters ignore enemies during it.

## Inputs and outputs

In: `combat.ranged` rules, the Work loop length per facing (`fightCycle`), fog, the order's facing. Out: projectiles,
`RangedAim`, `lastShotTick` (saved), a changed facing.

## Invariants

- `lastShotTick == 0` means no shot yet; it survives a save.
- At most one aim draw per cycle; no draw while a delay is pending.
- A ranged fight ends on its own when the target closes inside the minimum range or leaves the maximum.
- The cycle ends a shot whether or not the projectile was launched.

## Deviations from Remake

None numbered. Departures not in `deviations.md`: the station is computed from the leader's route in one step
(`rangedAttackStation`), and the range test uses integer squared distances. Friendly fire (projectiles hurting own
units) is kept as in Remake ([projectiles](projectiles.md)).

## Gaps

- Proposed, not built: `K1`, a sound or voice when archers give up an attack order for lack of a route; `S15` as a
  named function. Today the order ends silently.
- Proposed, not built: `K3`, a shooter too close to a house stepping back (the house attack waits instead,
  `rangedTooCloseStay`); `K10`, the reload byte wrapping with a short loop.
- Proposed, not built: `S20` `rangedAttackForcesTarget`, an archer's attack order forcing its target; today the order
  is a turn plus a random target.
- Proposed, not built: leaving a forced fight (`K11`) as a deviation; ranged units already leave it by a forced order.
- No code check that a ranged type has a Work loop longer than its firing step.

## Tests

`combat_detect_test.cpp`: archer sector and range. `combat_fight_test.cpp`: a ranged fight is deterministic, `lastShotTick`
survives a save, one `UnitAttacked` per shot. Scenarios: `archer_enemy_too_close`, `archer_range_edge`, `archer_retreat`,
`archers_stationary_target`. No dedicated test for the reload rule, the aim draw per type, or `rangedAttackStation`
beyond the scenarios.
