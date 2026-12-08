# The delivery task

Part of the [economy architecture](../README.md). Rules: [economy-g1-logistics.md](../../../design/economy-g1-logistics.md)
and [ADR-0015](../../../decisions/0015-economy-g1.md). Code: `deliver.cpp`, `delivery_target.cpp`, `delivery.hpp`. The
record and the pass that creates it are in [offers-and-pass.md](offers-and-pass.md).

## State

`DeliverTask` in `Unit::task`, phases `ToSource`, `InSource`, `ToTarget`, `InTarget`, `Rethink`; it names its `Delivery`
record and the record names the carrier back. Saved with the unit.

## Mechanisms

`updateDeliver` (phase 7) runs after the unit's action, so a phase starts in the tick the previous one ended (#38). House
to house: walk to the source door; enter; stay `kDeliveryStayTicks`, the piece coming off the source at entry (a better
target is looked for then); leave; walk to the target door; enter; stay; hand over. The hand-over adds the piece to the
target (input slot, store stock, market In or Out), `closeDelivery` releases the booking, and the carrier, free inside,
takes an order out of that house at once (`takeOrderFrom`) unless hungry. A site is not entered: the piece goes over at its
door in the arrival tick. A builder's or warrior's piece is handed over beside the unit (food fills a warrior and locks the
serf for the stay). A gold hand-over to a school starts training in the same tick (`startTraining`).

**Leaving the plan.** Outside, every step checks the delivery still stands: target out of `Delivery` mode (unless it is the
forced last-resort store), target refusing the ware, a source whose pending mode left TakeOut, a reserved input piece
consumed, a barracks reserved piece used, a town hall past its gold maximum, a destroyed house.
- Before pickup the record closes and the piece stays.
- With the piece, `findNewTarget` costs a target from the carrier's tile in three rounds (another house in `Delivery`
  demanding the ware, a store in `Delivery`, any store, forced; food also a warrior's open demand); the carrier stands
  `kRethinkTicks` with a `?` thought and walks on; no target, the piece is lost.
- `findBetterTarget` (at pickup and after hand-over) re-costs every demand of the ware with importance at least the current
  one's, the carrier left out, the old target winning ties; a builder's piece keeps its builder.
- `takeOrderFrom` gives the best order out of that house, else a delivery out of the same house whose carrier still walks to
  it (not a builder's record).

## Inputs and outputs

In: the `Delivery` record, door tiles, the house state named above. Out: stock, input slots or market stock of the target,
the released reservations, `UnitTrained` through a gold hand-over, logistics marked due. No event of its own.

## Invariants

A record is closed exactly once and releases exactly its own counters (`deliveriesMatchHouses`, see
[offers-and-pass.md](offers-and-pass.md)); a dying carrier, a destroyed source or target and a lost ware close the record
through `closeDelivery`. Rethink draws use stateless keys (`LogisticsSalt::NewTarget`, `NewTargetUnit`).

## Deviations from Remake

#38 (the next step runs in the same tick). Not in `deviations.md`: one record per piece with exactly-once release instead of
Remake's double abandon.

## Gaps

- `takeOrderFrom` cannot take over a builder's delivery (a TODO in code).
- `kDeliveryStayTicks` and `kRethinkTicks` are code constants (Remake behaviour numbers).
- The "walk to door, enter, retry" cycle is restated in several task files.
- The `pairPossible` case of an evacuation record whose source returned to `Delivery` (ADR-0023 asks for it) was not found
  among the tests.

## Tests

`delivery_test` (dying carrier, destroyed source or target, better target, lost ware, takeover), `builder_delivery_test`;
scenarios `serf_*`, `store_*`, `takeout_*`, `no_take_out_*`, `delivery_town_hall_gold_cap`.
