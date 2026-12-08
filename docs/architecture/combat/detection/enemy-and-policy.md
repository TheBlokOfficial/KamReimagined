# Enemy detection and combat policy

Part of the [combat architecture](../README.md). Code: `combat_detect.cpp`, `combat_policy.cpp`, the hooks
`checkForEnemy` in `unit_walk.cpp` and `notePickedFight` in `group_combat.cpp`. Design:
[combat.md](../../../design/combat.md) E3, E4 and section 4 (the soft rules `S1`-`S23`); research
`combat-alliances.md`, `combat-warrior.md` Q1-Q2, `combat-tiebreaks.md`; [ADR-0011](../../../decisions/0011-combat.md)
pkt 3, 4, 16. Ids (`S9`, `E4`) appear in code comments. Numbers: `assets_src/units/combat.json`, `detect`, `melee` and
`ranged` sections ([data-files.md](../data-files.md)).

## What it does

A unit decides to fight in two places: `checkForEnemy` (starts a fight from a standing or arriving unit) and
`findEnemy` (picks the target). `combat_policy` holds the soft rules, one function each, which the `World` hooks call.

## Mechanisms

- **Alliance.** `World::alliance(hand, other)` reads a bit of the `m_enemies` row of `hand` (its own view; the row
  of `other` need not match). Defaults come from `defaultEnemies()`; `setAlliance` is called by the mission importer
  (`original_map.cpp`) and changes the fog receivers too. `isEnemy` is false whenever either side is `kNatureOwner`.
  There is no neutral relation, as in Remake.
- **When a unit looks (`checkForEnemy`).** Only a group member outside a house, not in a fight with a warrior
  (`memberInFight`), interruptible (`canBeInterrupted`: a walk on a node, not pushed, not exchanging; any other action
  by `canInterruptAction`), allowed by `mayAutoEngage` and, for a ranged unit, `rangedMaySearch`. Called from
  `updateUnit` in two places: every `detect.enemyCheckEvery` ticks (`enemyCheckDue`: `(tick + slot) mod every == 0`,
  so units placed together react in different ticks) and, without that gate, on the tick a walker arrives on a node.
  A fight found there replaces the walk in the same update. It also runs for the victim when attacked
  (`fightEnemy` calls `checkForEnemy(victim)` at once) and for the opponent in the push and exchange hooks
  (`enemyBlocksPush`, see [push-exchange-dodge](../../movement/interaction/push-exchange-dodge.md)).
- **Scan (`findEnemy`).** The square `Round(r + 1)` around the seeker's tile, clipped to the map, row by row (y, then
  x); each target counts on the tile it holds (`Unit::next`). Filters: enemy by `isEnemy`, alive and not dying, not
  inside a house (`isVisible`), the tile visible to the seeker's hand ([fog-of-war.md](../../../design/fog-of-war.md)
  "Queries and gates"; AI hands are bound by it too), and `canFightDiagonal` (`S14`: no fight across a diagonal a unit
  could not step, checked for the target's `next` and `logicalTile()`).
- **Range.** Melee: the target's `PositionF` within the search range of the seeker's whole tile, the diagonal range
  when the target's `next` is a diagonal neighbour, and at least the minimum range. Ranged: the target's tile within
  the minimum and maximum range and inside the 90 degree sector of the seeker's facing (`inSector`: straight facings
  include their axes, diagonal facings are open quadrants). Comparisons are integer squares of Q32.32 values, exact.
- **Choice.** Warriors before civilians (`isWarrior`), then one `below(n)` draw from the stream passed in; no
  candidate draws nothing (`kRandomTargets`, `S8`: no nearest-target branch exists). The stream is `combatRandom`, keyed
  by seed, domain `Combat`, unit slot and tick.
- **Gates of `findEnemy`.** `canInterruptAction` (`S4`, `S5`); a ranged unit that is busy or walking finds none
  (`S9`: archers do not shoot on the march); a member attacking a house with a melee unit returns warriors only during an
  attack's stay; a civilian met on the march starts a fight and the attack resumes after it (`fightEnemy`, `E14`).
- **Storm.** `findStormEnemy` is the melee scan with `stormSearchRange100` in every direction and no lock gate; it is
  used by the storm run ([storm-and-abandon](../groups/storm-and-abandon.md)).
- **Offenders.** A found warrior is added to `Group::offenders` by `notePickedFight` (warriors only, no duplicates, a
  size cap); the group side is in [group-fighting](../groups/group-fighting.md).
- **Soft-rule functions present.** `isEnemy`, `isVisible`, `projectileCannotHit`, `mayAutoEngage` (always true),
  `repeatAfterMemberDied` (`S21`), `isRangedUnit`, `rangedRulesOf`, `fightCycle`, `rangedHouseCycle`,
  `canInterruptAction`, `rangedMaySearch`, `canFightDiagonal`, `passingByRange100` (always 0).

## Inputs and outputs

In: the alliance matrix, passability and vertex occupancy, fog, the unit pool. Out: an `EntityId<Unit>` or none; the
caller starts the fight ([melee](../fight/melee.md), [ranged](../fight/ranged.md)). Detection itself raises no event.
`checkForEnemy` reports to the walk caller that an enemy was seen, so the walk holds for this tick.

## Invariants

- The scan draws from the stream exactly once when it has at least one candidate, never otherwise; the draw order
  depends only on the scan order, not on slots or hashing.
- Fight detection never reads wall-clock time or floats; ranges are integers.
- `isEnemy` is not symmetric; code that needs "hostile either way" must test both directions itself.

## Deviations from Remake

- Check phase `(tick + slot) mod 6` instead of `(UID + age) mod 6`; the delay distribution is the same
  ([combat.md](../../../design/combat.md) E4). No numbered entry in `deviations.md`.
- Deviation [#20](../../../design/deviations.md#d20), melee fighting a civilian switches to a warrior, was rejected:
  behaviour is Remake's.

## Gaps

- Proposed, not built: `S11`, an AI hand's idle melee units attacking passers-by. `passingByRange100` returns 0 for
  every hand.
- The scenario `warrior_civilian_switch` still expects the rejected #20 switch under `knownBug` (B-074).
- Proposed, not built: `S1`, `S2`, `S6`, `S12`, `S13`, `S15`-`S17`, `S20` as named functions
  (`meleeChecksOnArrival`, `periodicEnemyCheck`, `countsAsFight`, `pruneOffender`, `pickOffender`,
  `onRangedAttackNoRoute`, `houseAttackRetry`, `houseAttackerReactsTo`, `rangedAttackForcesTarget`); the behaviours
  exist in `unit_walk.cpp`, `group_combat.cpp`, `group_order.cpp`, `combat_fight.cpp` and `house_attack.cpp`, not in
  `combat_policy`.
- Proposed, not built: the forced-fight deviation (`K11`, leaving a forced fight) would change `mayAutoEngage` and
  `acceptsGroupOrder`; both are fixed to Remake's rule today.
- Animals take no part: `isEnemy` is false for them, so detection never offers one.

## Tests

`combat_detect_test.cpp`: archer sector and range, warrior before civilian, one draw per choice, diagonal blocked by a
tree, the 6-tick phase, a walker not pushing an enemy warrior, deterministic enemy checks between hostile groups.
`combat_policy_test.cpp`: default alliances, one-sided alliance, `setAlliance` bounds, animals never enemies.
`combat_melee_anchor_test.cpp`: melee reach by `PositionF`, even choice between two warriors, reaction of standing and
marching warriors. Scenarios: `melee_9v9_sword_axe`, `melee_9v9_pike_scout`, `result_counters_melee`,
`warrior_civilian_switch`, `archer_enemy_too_close`. Not covered: `findStormEnemy` apart from the storm scenarios, fog
filtering of targets here (fog scenarios own it).
