# Hit points and death

Part of the [combat architecture](../README.md). Code: `unit_death.cpp` (`hit`, `kill`, `regenerateHitPoints`,
`startDying`, `updateDying`, `leaveGroup`), `Unit::hitPoints`, `hpRegenFrom` and `DieTask`/`VanishTask` in
`unit.hpp` ([unit-record.md](../../movement/units/unit-record.md)). Design and ids: [combat.md](../../../design/combat.md)
E10, E11, [ADR-0011](../../../decisions/0011-combat.md) pkt 9, 10. Numbers: `restorePace` in
`assets_src/units/combat.json` `hitPoints`; maximum hit points, and the Die frame count per direction
(`UnitCombatTraits::dieCount`), come from `unit.dat` through the unit definitions ([data-files.md](../data-files.md)).

## Hit points

`Unit::hitPoints` starts at the type's maximum when the unit is inserted (`insertUnit`), which also sets
`hpRegenFrom` to the current tick. Every unit has hit points: warriors, citizens and animals.

- **`hit(id, amount, hand)`.** Ignores a missing or dead id. When the unit is at full health, `hpRegenFrom` is set to the
  tick (the regeneration phase starts at the first blow on a healthy unit); a blow on a hurt unit leaves the phase
  alone. `hitPoints = max(hitPoints - amount, 0)`; reaching 0 on a unit not already dying calls `kill`. The callers
  are the melee strike (`damagePerHit`, [melee.md](../fight/melee.md)) and the landing of a projectile
  ([projectiles.md](../fight/projectiles.md)); both pass the attacker's hand. House damage is not here
  ([lifecycle.md](../../economy/houses/lifecycle.md)).
- **Regeneration.** `regenerateHitPoints` runs at the start of `World::tick`, before the groups and units, so a hit's
  result in a tick never depends on slot order. A unit that is not dying and is below its maximum gets +1 when
  `tick > hpRegenFrom` and `(tick - hpRegenFrom) % restorePace == 0`. `restorePace` 0 turns regeneration off. One point
  per `restorePace` ticks from the first blow at full health; a corpse never regenerates.
- No hit-point bar exists in the simulation or the game: Remake draws none for units
  ([combat-ui-hp-owner.md](../../../research/kam-remake/combat-ui-hp-owner.md)). Presentation is D7.

## Death

`kill(id, hand)` is the one way a unit dies. It does nothing for a missing, already dead or dying unit. Callers: `hit`,
hunger (`starve`, hand `kNoHand`) and a fish shoal's end (hand `kNoHand`). In order, in the tick of the kill:

1. Emits `UnitDied` (unit, type, owner, `killerHand`, the tile the corpse will hold: `unit.next`), before any
   `GroupDied`.
2. For an owned unit: the type's `quantity` drops now, not when the corpse goes; `warriorsLost` or `citizensLost` rises;
   any hand's kill (an ally's or the own hand's too) raises `unitsKilled` of the killer hand
   ([statistics.md](../../economy/statistics.md)).
3. Leaves its group (below).
4. Releases the worker slot, the delivery (a carried piece is lost), the build assignment, the food demand and the inn
   slot, so a house sees no dying worker. See the economy files for each.
5. Branches on the unit:
   - **Animal**: a locked stay and `VanishTask`; its first update in the next tick frees the tile and emits
     `UnitRemoved`.
   - **Exchanging**: `DieTask{PendingExchange}`, since the exchange step is the partner's too. `isDeadOrDying` is true at
     once; `updateDying` finishes the step, then runs `startDying`.
   - **Otherwise** `startDying`: releases the fight vertex, sets a locked `StayAction` with the Die animation
     and `DieTask{Animating, startTick = tick}`. When the type has no Die frames for its direction
     (`dieTicks == 0`) the unit is removed in the same tick.

`updateDying` (called first in the unit's update) does nothing in the tick `startTick`, whatever the killer's slot, and
removes the corpse in the tick `startTick + dieTicks`: `removeUnit` frees the tile in the corpse's own update and emits
`UnitRemoved`. Until then the corpse holds its tile, and `isDeadOrDying` makes it invalid as a target, a candidate for
a hit and a member of anything. `removeUnit` also serves a unit that leaves without dying (an eviction with no room).

## Leaving the group (`leaveGroup`)

The unit is removed from `members` at the kill tick. An emptied group emits `GroupDied` and is killed (swept later).
A dead flag bearer (index 0) hands the flag to the nearest living member by squared tile distance from where he fell,
the lowest index winning a tie, by swapping him to index 0 ([combat-tiebreaks.md](../../../research/kam-remake/combat-tiebreaks.md)
Q1). Then `unitsPerRow` is cut to the new size and the slots are reassigned; when the gate allows (`repeatAfterMemberDied`:
the group is not in a fight) the group repeats its order unforced, as in Remake's `OrderRepeat(False)`, otherwise
only the slots are assigned. Group orders and `OrderRepeat` live in
[orders-and-member-task.md](../../movement/groups/orders-and-member-task.md).

## Invariants

- A dying or dead unit is never hit, targeted or counted in a group; its tile stays occupied until the removal tick.
- The tick of the kill is the same for the statistic, the event and the group, whatever the order of units in the tick.
- `kill` is idempotent. A corpse removed in `startDying` still emitted `UnitDied` first.
- `hpRegenFrom` and the dying phase are saved with the unit, so a save during a death or a regeneration continues like
  the original run.

## Deviations from Remake

None numbered. Regeneration is a phase from `hpRegenFrom`, not a per-tick counter (the counter's phase would depend on
update order); the observable rate is the same.

## Gaps

- Proposed, not built: a hit-point bar over a unit (Remake has none; it would be a deviation needing the owner's
  decision).
- Mission goals and fog read the events and counters this file lists; their rules are outside this tree.

## Tests

`combat_hp_test`: a save during dying and regeneration continues with equal hashes; a death in a group is deterministic;
the corpse frees its tile exactly `dieTicks` after the kill; the flag goes to the nearest member; `UnitDied` before
`GroupDied`; `UnitRemoved` for a corpse and for a death without Die frames. `combat_life_anchor_test`: regeneration by
`restorePace` from a hit at full health, a hit below full health not moving the phase, pace 0 and no revival of a
corpse; a group shrinks with each death; removal timing in any slot order; group help and march resume after a death.
Scenario `result_counters_melee`: `warriorsLost` and `unitsKilled` after a fight. `animal_test` covers an animal's
`VanishTask`. No dedicated test: a death during an exchange step (`PendingExchange`), an ally's kill in the statistics.
