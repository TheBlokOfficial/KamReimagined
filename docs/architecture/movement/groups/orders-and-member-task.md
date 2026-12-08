# Orders and the member task

Part of the [movement architecture](../README.md). Code: `group_order.cpp` (walk, halt, formation, `issueGroupWalk`,
`orderMember`, `takeMemberOrder`, `updateGroups`, `orderRepeat`, `checkOrderDone`), `MemberOrderTask` in `unit.hpp`.
Spec: [ADR-0009](../../../decisions/0009-movement.md) points 4 and 6, research
[unit-group-orders.md](../../../research/kam-remake/unit-group-orders.md). Who may give an order is in
[order-commands.md](order-commands.md); slots in [formations.md](formations.md).

## State

Group: `order` (`None`, `WalkTo`, `AttackUnit`, `AttackHouse`, `Storm`), `orderTile` (a map vertex, kept after the order
ends), `orderKind` (source, or `Halt`), `direction`, `pushbackCount`. Member: `Unit::task` holds a `MemberOrderTask`:
`pending` (`None`, `Walk`, `Fight`, `AttackHouse`, `Storm`), `orderTile` (the member's slot, maybe off the map), `exact`,
`faceDir`, `forced`, `faceAny`, and the fight and house fields owned by [combat](../../combat/README.md).

## Mechanisms

- **Issuing a walk** (`issueGroupWalk`, from walk, halt, formation, repeat). Sets `orderTile`, kind and facing, clears the
  attack targets. If every member is idle, on its slot and facing the order direction, nothing more happens. Else
  `order = WalkTo`, `pushbackCount = 0`, slots are re-assigned and every member gets a `MemberOrderTask` with `pending =
  Walk` (`orderMember`). All members start at once; the group never waits for slower ones.
- **Exact slot.** `exact` holds when the slot is on the map, passable for the member and in the member's walk area
  ([walk-areas.md](../grid/walk-areas.md)); a unit standing on it does not matter. Else the member walks to the closest
  free tile around the slot (`closestTile`, [unit-placement.md](../grid/unit-placement.md)), and its order counts as done
  once it stops.
- **Walk order.** `orderGroupWalk` accepts a vertex on the map (one past the last tile column or row included) and a
  facing in range; the target goes through `reachableWalkTarget`, which moves an unreachable target to the nearest tile of
  the leader's area within 16 tiles (distance, then y, then x), else the order fails. Fog rules on orders (`canOrderWalk`,
  `believesPassable`): [fog-of-war.md](../../../design/fog-of-war.md), not described here.
- **Halt.** Walks the group to the leader's next tile while an order runs (or the order point is unset), else to the last
  order tile; kind `Halt`.
- **Formation** (`orderGroupFormation`). Turns `direction` by `turnSteps` x 45 degrees, changes `unitsPerRow` within
  1..member count, sets `manualFormation`, then repeats the order on the same tile (a standing group halts there).
- **Repeat** (`orderRepeat`). Standing: halt on `orderTile`. Walking: walk there again. Attack on unit or house: attack
  again while the target lives and is an enemy. Storm: never repeated.
- **Taking the order** (`takeMemberOrder`), run for each member each tick after `updateGroups`' checks. A `Walk` is taken
  when the member's action `canInterruptAction`s (with the order's `forced`); a walking member is redirected without
  stopping: it keeps its step and takes the new goal on its next node (`newTarget`), a newer goal replaces a pending one, an
  order to the current goal changes nothing, a pushed walk stops counting as pushed. A walk that agreed to an exchange keeps
  it, the order waits. A member leaving a fight starts a new walk even on its own node. `Fight`, `AttackHouse` and `Storm` are
  also taken here (a fight only on a node, with no range check): see [group-fighting.md](../../combat/groups/group-fighting.md),
  [house-attack.md](../../combat/groups/house-attack.md), [storm-and-abandon.md](../../combat/groups/storm-and-abandon.md).
- **Group update** (`updateGroups`, before the units, so a member takes an order and walks in one tick). Per group: forget a
  dead target, hunger check, fight check every `fightCheckEvery` ticks, then every `orderDoneEvery` ticks of `tick - bornTick`
  and not while fighting: `followTarget` (attack unit), `checkHouseAttack` (attack house) or `checkOrderDone`; then every
  member takes its order.
- **Order done** (`checkOrderDone`, `WalkTo` only). Per member, in slot order: the order is done when no order is pending and
  the member stands on its slot (or the walk was not exact). A done idle member turns to `faceDir` at once with a
  `turnStay` stay. A member not done that is idle, or whose walk was pushed, is sent to its slot again and `pushbackCount`
  rises; once `pushbackCount` passes `pushbackLimit(members)` = Round(n^1.07 x 2.5) (fixed-point, half to even; numbers in
  `movement.json`) members are given up on. When every member is idle and done or given up on, the group faces `direction`,
  members drop their task and `order = None`.

## Inputs and outputs

In: the commands of [order-commands.md](order-commands.md), mission and event walks, barracks rally. Out: member tasks and
walks; no event.

## Invariants

A member holding a pending order is not idle (`isIdleMember`), so the check neither counts nor re-sends it. `orderTile` is
always on a vertex of the map. The pushback count is per order and saturates. State is saved (member task and group fields),
so a pending goal survives a save.

## Deviations from Remake

Slot assignment, with exact ties, is among the differences #50 in [deviations.md](../../../design/deviations.md) keeps
(#13: [order-commands.md](order-commands.md)). The limit arithmetic is integer, not float.

## Gaps

`kWalkTargetSearchRadius` (16) is a code constant, not in `movement.json`. The blocking of player orders by scripts
(`blockPlayerOrders`) is always false: proposed, not built.

## Tests

`group_order_test`: pushbackLimit, the 7-tick check and arrival turn, give-up after the limit, march into formation and turn,
leader behind its block, formation off the map and on the last vertex column, halt, redirect of a walking, finishing and
pushed member, pending goal across a save, second order replaces a pending one, redirect without a route, reorder from the
counted tile, replay hash and save, load rejects impossible state. Scenarios `march_obstacle`, `march_column_pass`
(known bug, backlog B-002), `march_mountain_detour`, `event_group_walk_timed`.
