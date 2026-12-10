# Formations

Part of the [movement architecture](../README.md). Code: `formation_assignment.hpp/.cpp` (a pure function),
`groupOffset` in `placement.hpp`, `slotOf` and `assignGroupSlots` in `group_order.cpp`. Spec:
[ADR-0009](../../../decisions/0009-movement.md) point 6, slot claim
[ADR-0040](../../../decisions/0040-group-movement-slot-claim-and-lanes.md) point 1, research
[unit-group-orders.md](../../../research/kam-remake/unit-group-orders.md) Q1.

## State

None of its own. The formation is `Group::direction`, `unitsPerRow`, `orderTile` and the order of `members`
([group-record.md](group-record.md)); the player-changed flag is `manualFormation`.

## Mechanisms

- **Slots.** `groupOffset(direction, index, unitsPerRow)` gives the offset of member `index` from the order tile: the leader
  (index 0) stands on it, the rest fill rows of `unitsPerRow` from the left with the front row around the leader, further
  rows behind. The rotation is an integer matrix. `slotOf` adds the offset to `orderTile`; the tile may lie off the map, and
  its member then walks to the closest free tile ([orders-and-member-task.md](orders-and-member-task.md)).
- **Assignment** (`assignGroupSlots`, called when a walk is issued and after a member died in a fight). Members are matched
  to slots from the tile each counts as standing on (`logicalTile`, not the route's start), so a stepping member is judged
  from where it is. The result reorders `members`: the index is the slot.
- **Slot claim** (`assignMembersToSlots`). The leader is left out and keeps slot 0. The approach vector `v` is the sum of
  `orderTile - p` over the other members; when it is zero, or when the claim runs after a member's death (`afterDeath`,
  passed from `leaveGroup` through `orderRepeat` and `issueGroupWalk`, not saved), `v` is the facing vector of `direction`.
  Members claim in turn by projection `p.v`, largest first (ties: smaller signed `p x v`, then lower index); each takes
  the free slot with the largest `s.v` (ties: smallest `|(s - p) x v|`, then lower slot index). Slots on one tile stay
  distinct slots. All arithmetic is int64, cost O(n^2).
- **Turn and row change.** `orderGroupFormation` rotates `direction` and clamps `unitsPerRow`, then re-issues the order, so
  assignment runs again.

## Inputs and outputs

In: member tiles, group direction, row width, order tile. Out: the reordered member list and the slot tiles. No event.

## Invariants

The claim is integer-only and deterministic: no float, no iteration over hashed containers, every tie broken by index.
The leader is never moved off slot 0. A result is a permutation of the members. A translated group of full rows keeps
every member on its own slot.

## Deviations from Remake

Remake minimises the sum of squared distances (Hungarian up to 25 agents, a greedy solver above). The claim by projection
replaces it for every group size, so arrival order decides the slots (deviation #80 in
[deviations.md](../../../design/deviations.md) overrides the slot-assignment part of #50).

## Gaps

Unit types are ignored in the assignment, as in Remake. With a partial last row a step can make `v` square to the
facing, and the lateral tie order then shifts each file by one slot. A reform on the spot claims by the old facing (its
`v`), so the block shifts sideways instead of turning. `manualFormation` is set by a formation command and read only
when a barracks recruit joins (it re-squares an automatic formation, [barracks.md](../../economy/people/barracks.md)).

## Tests

`formation_assignment_test`: translation identity (full rows, widths 1, 5, 9, facings E and NE), leader keeps slot 0, the
facing fallback for a zero approach, slot tiles independent of member order, the claim after a death (a back-row member
fills a front hole, nobody moves over 2 tiles). `group_order_test`: "A group marches into
formation and turns it around the leader", "A reorder assigns a stepping member from the tile it counts as standing on".
