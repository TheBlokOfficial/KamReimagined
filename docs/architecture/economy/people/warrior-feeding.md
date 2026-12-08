# Warrior feeding

Part of the [economy architecture](../README.md). Code: `group_order.cpp` (`OrderGroupFeed`, `checkHunger`), `world.cpp`
(`openFoodDemand`), `deliver.cpp` (the hand-over). Thresholds and timers come from `units.json` and `movement.json`
(`group.hungerCheckEvery`, `group.hungerRepeat`; [data-files.md](../data-files.md)). Spec:
[economy-g4-people.md](../../../design/economy-g4-people.md); ids (`F3`) in code comments.

## State

`Unit::foodRequested`, the food demand list `m_foodDemands` (unit id order), `Group::hungerTimer`,
`Unit::deliveryHold`.

## Mechanisms

- **Order.** `OrderGroupFeed{group, hungryOnly}` clears the group's offenders when the hand is a human player, then sets
  `Unit::foodRequested` and calls `openFoodDemand` for every member below the feed threshold with no request
  (`hungryOnly`: only at or below the hungry threshold). A second press adds nothing for waiting members.
- **Delivery.** A food demand in logistics ([offers-and-pass.md](../logistics/offers-and-pass.md)) over the `targetUnit`
  path with free routing and a priority above ordinary demands; the food offer's cost gets a `RngDomain::FoodPreference`
  draw. When the serf's walk ends within hand-over distance, the ware is spent, the warrior's condition becomes the
  maximum whatever the ware, the flag clears, the record closes, and the serf stays `kDeliveryStayTicks`
  (`unit.deliveryHold`) before it eats if hungry, takes another delivery or walks back.
- **Hunger event.** `checkHunger` (phase 6, every `hungerCheckEvery` ticks) counts `Group::hungerTimer` down while a
  living member is below the hungry threshold with no food request, emits `TroopHungry{hand, group}` at 0 and re-arms to
  `hungerRepeat`; the timer resets when no member qualifies.

## Inputs and outputs

In: `OrderGroupFeed` (player or AI), food offers. Out: warrior condition at maximum, `TroopHungry`, a closed delivery
record.

## Invariants

`foodDemandsHold` (`world_check.cpp`): every demand names a living warrior with `foodRequested` set, and the reverse. A
death drops the demand through `kill` ([condition.md](condition.md)).

## Deviations from Remake

None numbered. Departure not in `deviations.md`: the food offer's preference draw uses this project's RNG key family.

## Gaps

`kDeliveryStayTicks` is a code constant. Where the AI issues `OrderGroupFeed` is not defined.

## Tests

Scenarios `feed_hungry_warrior`, `feed_fed_warrior`, `feed_whole_group`, `feed_members_below_threshold`,
`feed_starving_warrior_reoffers`, `feed_retarget_dead_warrior`, `feed_hungry_only`, `troop_hungry_*`;
`feed_hold_save_test` and `fog_hunger_save_test` (content). Not covered: the AI source of `OrderGroupFeed`.
