# Melee fight

Part of the [combat architecture](../README.md). Code: `combat_fight.cpp` (`fightEnemy`, `updateFight`, `endFight`,
`holdFightVertex`, `meleeDamage`, `directionTowards`), `FightAction` in `unit.hpp`. Design:
[combat.md](../../../design/combat.md) E5, E6; research `combat-fight.md` §2-§6, §9; [ADR-0011](../../../decisions/0011-combat.md)
pkt 5. Numbers: `assets_src/units/combat.json`, `melee` and `fight` sections; attack, defence and the Work loop length
come from `unit.dat` ([data-files.md](../data-files.md)).

## What it does

A melee unit with an enemy next to it holds a `FightAction` with one opponent. Each tick the action validates the
opponent, turns, swings and, on one step of its Work animation, rolls to hit. The action is locked, so the unit leaves
it only when the fight ends by itself.

## Mechanisms

- **Start (`fightEnemy`).** Called from `checkForEnemy` ([enemy-and-policy](../detection/enemy-and-policy.md)).
  It stores the enemy as `MemberOrderTask::attackingUnit`, faces the enemy at once (`directionTowards` over the two
  `PositionF`), releases any old diagonal vertex, sets `FightAction{opponent}` with `animStep = 0` and `delay` unset,
  tries to hold the vertex of a diagonal opponent, and calls `checkForEnemy` for the victim unless the victim is the unit
  being updated. A member attacking a house ends that attack on meeting a warrior and resumes after a civilian
  ([house-attack](../groups/house-attack.md)).
- **Cycle.** `fightCycle` is the unit's Work frame count in its facing, at least 1; `step = animStep mod cycle`.
  `animStep` is not reset when the unit turns, so the phase survives a change of facing.
- **Per tick, in order.** 1. Validate the opponent (below). 2. On step 0 turn to the opponent. 3. Hold the diagonal
  vertex; an incompatible vertex ends the fight with no new search. 4. On a pause step (`melee.pauseSteps`, except the
  strike step) draw `below(pauseRandom)` once per visit; while it lasts the frame holds and `animStep` does not advance.
  5. On step 1 raise the alert events. 6. `++animStep`. 7. On `melee.strikeStep` strike.
- **Validation each tick.** The fight continues while the opponent is alive, not dying, not in a house, an enemy, at
  integer distance squared 1 to 2 from the fighter's `next` to the opponent's `logicalTile()`, and the diagonal between
  them is steppable. Otherwise the action is unlocked for one call, `findEnemy` runs, and a found enemy replaces the
  opponent (`notePickedFight`); a strike not yet dealt restarts the cycle (`animStep = 0` when `step <= strikeStep`),
  after it the cycle ends as it was. No enemy ends the fight.
- **Damage (`meleeDamage`).** `(attack + attackHorse when the target's group type is mounted) * multiplier / max(defence, 1)`;
  the multiplier is picked by how far the attacker's facing is from facing the target's (0 face to face, 4 from behind),
  table in `melee.directionMultipliers`. The strike is always swung; it hits when the damage is at least
  `below(hitRoll)`. The target's facing is the one of this tick. A hit calls `World::hit(target, damagePerHit, owner)`
  ([hit-points-and-death](../life/hit-points-and-death.md)); a `MeleeStrike` event (attacker, hit, tile) is emitted for
  hit and miss.
- **Alerts.** On step 1 each fight emits `HandAttacked` and `UnitAttacked` for the victim's hand (kind Troops for a
  warrior, Citizens otherwise); against a warrior it also emits the reciprocal pair for the attacker's hand.
- **Diagonal vertex.** A diagonal fight holds the crossed vertex in `VertexOccupancy`
  ([occupancy](../../movement/grid/occupancy.md)); a fight along the opposite diagonal of the same vertex ends at once.
  `endFight` and `fightEnemy` release it; it is saved in `FightAction::vertex` and `vertexKind`.
- **End (`endFight`).** Releases the vertex, turns a member's shooter back to its order's facing (ranged only), and sets
  an unlocked `StayAction` of `fight.afterFightStay` ticks; the unit may engage again at its next check. A melee unit
  keeps its last facing.
- **Locking.** `Unit::isBusy()` is true for a locked fight, so `canInterruptAction` refuses a melee unit a new order or
  search until the fight ends ([combat policy](../detection/enemy-and-policy.md)); a group order waits in
  `MemberOrderTask` ([orders-and-member-task](../../movement/groups/orders-and-member-task.md)).
- **Walkers.** A walker meeting a fighter treats it as busy and goes around; `fightBlocksExchange` is true for a unit with
  a `FightAction`, `enemyBlocksPush` lets an enemy warrior that sees the pusher start its own fight first
  ([push-exchange-dodge](../../movement/interaction/push-exchange-dodge.md)).
- **Randomness.** One stream per unit and tick (`combatRandom`): any search draw, then the pause draws, then the hit roll.

## Inputs and outputs

In: the unit pool, `UnitDefinitions` (stats, combat traits, `combat.melee`), fog, passability, vertex occupancy. Out:
`hit` on the opponent, `MeleeStrike`, `HandAttacked`, `UnitAttacked`, a changed `Group::offenders` list.

## Invariants

- `delay` is -1 or 0..15; `vertexKind` is 0..2; the loader rejects other values.
- A fighter holds at most one vertex, and a held vertex is released on every path that leaves the action.
- A fight with a warrior counts as "in a fight" for its group; a fight with a civilian does not
  ([group-fighting](../groups/group-fighting.md)).
- The state is saved and restored mid-fight; the run continues bit for bit.

## Deviations from Remake

None numbered. The Remake's per-direction `Count(Work)` trap is kept (phase kept across turns). Deviation
[#20](../../../design/deviations.md#d20), a switch from a civilian to an arriving warrior, was rejected: `findEnemy` is
not called during a valid fight, so the warrior is hit unanswered, as in Remake.

## Gaps

- Proposed, not built: leaving a forced fight (`K11`).
- The hold range is the integer reach `1 <= d^2 <= 2` in `inMeleeReach`, not a data key.
- The design asks the import test to warn when a melee type has a Work loop of 5 frames or fewer in some facing; no such
  check was found.
- `fightBlocksExchange` ignores its first argument and exists for a design hook that nothing exercises.

## Tests

`combat_fight_test.cpp`: determinism of two melee fights, save during a melee and a diagonal fight, target change,
`FightAction` load limits, `meleeDamage` from behind, one `UnitAttacked` per step 1. `combat_melee_anchor_test.cpp`:
`meleeDamage` against `unit.dat` numbers, first strike after 5 to 7 ticks (`[slow]`), cycle length and hit rate, turn on
step 0 only. Scenarios: `melee_9v9_sword_axe`, `melee_9v9_pike_scout`, `result_counters_melee`,
`warrior_civilian_switch`. No dedicated test for the held vertex ending a fight without a search.
