# Order commands and the gate

Part of the [movement architecture](../README.md). Code: `group_order.cpp` (`apply` overloads, `mayOrderGroup`,
`groupOrderContext`), `group_order_gate.hpp/.cpp`, `command.hpp` (`OrderGroup*`), `group.hpp` (`OrderSource`). Spec:
[ADR-0009](../../../decisions/0009-movement.md) point 7; deviation #13 in [deviations.md](../../../design/deviations.md).
What a walk order does after it is accepted: [orders-and-member-task.md](orders-and-member-task.md).

## State

`World` keeps one `HandController` (`Human` or `Ai`) per hand, saved and part of the state hash. `GroupOrderKind` on the
group records what the current or last order came from.

## Mechanisms

- **Commands.** `OrderGroupWalk` (group, vertex, optional facing), `OrderGroupHalt`, `OrderGroupFormation` (turn steps,
  row change), `OrderGroupAttackUnit`, `OrderGroupAttackHouse`, `OrderGroupStorm`, `OrderGroupFeed`, `OrderGroupSplit`,
  `OrderGroupLink`. The hand comes with the queued command (`World::enqueue`); the command never carries a source.
  Commands are only appended to the `Command` variant (the codec stores the index).
- **Ownership.** Every `apply` first calls `mayOrderGroup(hand, group)`: the hand is a player, the group is alive and owned
  by that hand, and the gate accepts. Otherwise the command is dropped with no effect.
- **Source.** `orderSourceOf(controller)`: `Ai` for an AI hand, `Player` for a human. `Mission` comes from code that calls
  the `orderGroup*` functions directly: the mission importer's `SEND_GROUP` (after houses, roads, units and groups are
  placed, before tick 1, so a command would run a tick late) and mission events (`event_state.cpp`). The barracks rally walk
  uses the hand's own source. No code path issues `Script` yet.
- **Gate** (`acceptsGroupOrder(context, source)`, one function for command execution, scripts and the UI). Melee in a fight
  takes no player, AI or script orders; ranged units do (they may leave a fight); a script may block player orders
  (`blockPlayerOrders`); a mission order always passes. `GroupOrderContext` is read from the group: `ranged` (leader's
  `groupType`), `inFight` (`groupInFight`, [group-fighting.md](../../combat/groups/group-fighting.md)), `stormGroup`.
- **Storm gate** (`acceptsStorm`): only a group type `combat.json` lets storm, and not while in a fight, whatever the
  source. See [storm-and-abandon.md](../../combat/groups/storm-and-abandon.md).
- **Late order** (#13). In multiplayer a command can reach a group that entered a fight meanwhile. The gate is checked when
  the command executes, and a late order is refused in whole (no member takes part of it).
- **Offenders.** A player's walk, halt, formation, link, split, feed, attack-unit, attack-house and storm commands clear
  the group's offenders list; otherwise the fight check (every 5 ticks) would hand members back to an old offender and
  overwrite the new order. An AI's walk, halt, formation, link and feed keep the list, as its group may be following an
  attacker; a split clears it for every hand, as in KaM Remake.
- **Feed.** `OrderGroupFeed` is not a movement order: it asks food for hungry members
  ([warrior-feeding.md](../../economy/people/warrior-feeding.md)); a player's order clears the offenders and the pushback
  count, an AI's does not.
- **Fog.** Whether a walk target may be ordered, and the replacement of an unreachable one, follow
  [fog-of-war.md](../../../design/fog-of-war.md); the UI side (marching preview, attack targeting) is in `src/game`, not
  here.

## Inputs and outputs

In: `Command` entries with the issuing hand, direct calls with an explicit `OrderSource`. Out: the order state of
[orders-and-member-task.md](orders-and-member-task.md); no event.

## Invariants

The source of an order derives from the hand's controller, never from the command, so a client cannot claim a mission
order. The player and the AI have the same rights in the gate; only a mission is privileged. A command replays
identically, and the lower hand index gets no advantage (test below).

## Deviations from Remake

#13 (late order refused). Removed: the alternative and flow movement modes (ADR-0012, ADR-0013 are superseded, nothing in
the code remains).

## Gaps

- `blockPlayerOrders` is always false: script blocking is proposed, not built.
- The gate treats a ranged group by its leader's type only.

## Tests

`group_order_test`: "The order gate follows the Remake rule for every source and context", "Melee in a fight refuses orders
and archers take them", "A group's order context reports ranged only for a ranged group type", "The storm gate takes only a
storming group type outside a fight", "A group order command runs only from the hand that owns the group", "Group order
commands of the owner hand take effect after the tick", "... from the wrong hand, no hand, a missing group or off the map is
ignored", "Hand controllers are saved and part of the state hash", "Commands replay identically and the lower hand index gets
no advantage". `command_codec_test` covers the codec. Not covered: the script block.
