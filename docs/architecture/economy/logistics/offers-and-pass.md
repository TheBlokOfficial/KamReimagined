# Offers, demands and the assignment pass

Part of the [economy architecture](../README.md). Rules: [economy-g1-logistics.md](../../../design/economy-g1-logistics.md)
(Polish, ids `L1`..`L27`) and [ADR-0015](../../../decisions/0015-economy-g1.md). Code: `logistics.cpp`,
`logistics_cost.hpp`, `delivery.hpp`, the delivery part of `world.cpp`. The carrier's side is in
[delivery-task.md](delivery-task.md).

## State

**Offers and demands are computed, not listed.** Remake keeps lists with counters; here a `House` holds the counters
([record-and-slots.md](../houses/record-and-slots.md)) and `World` derives the view on read.
- `offeredWares(house, ware)`: output slot minus its reservation; a store or barracks `stock - reserved`; a market its Out
  (plus In in TakeOut); in TakeOut an ordinary house also offers each unlocked input piece; a site offers nothing.
- `openDemand(house, ware)`: `openDemand[slot]` for a house or site, a fixed unlimited value for a store (0 if it
  refuses) and a barracks' arms, `marketDemand` for a market. `foodDemandListed` and `builderDemandOpen` are the
  one-piece demands of a warrior and a builder. A site's slots are not recomputed by `updateInputDemand`: its demand opens
  once and stays.

**The `Delivery` record** (`delivery.hpp`): source house, ware, target house or target unit (never both), carrier,
`pickedUp`, `closing`. It owns exactly the reservations it stands for: one piece at the source (by `sourceReservation`) and
one booking at the target (`bookTarget`: `inTransitDemand`, `marketInFlight`, nothing for a store or barracks). Only
`openDelivery`, `openBuilderDelivery`, `retargetDelivery` and `closeDelivery` change them, so every counter is released
once. A picked-up piece has spent its source reservation. `closeDelivery` also frees the carrier where it stands, releases
a builder's or warrior's booking and marks logistics due. Records are saved; checks run on load.

## The pass

`updateLogistics` (phase 15), only when `logisticsDue()`. Per owner in hand order:
1. *Free carriers*: serfs with no task, group or food hold (`isFreeCarrier`) in slot order; a hungry one first tries
   `sendToEat`; one inside a house counts from the tile below its door. Builders with an open ware demand and warriors in
   `m_foodDemands` are collected in the same loop. No carrier, no pass for that owner.
2. *Pairs*, built greedily by offering slot, ware, demanding slot. The target must be the owner's, not the source, in
   `Delivery` mode, with open demand, allowed by `stockPairAllowed`, not barred (`storeBarred`), road-connected door to
   door and reachable by a free carrier in the same walk area. A house takes `min(offer left, untaken demand)`; a store or
   barracks takes all the offer left. A builder pairs with any offer with a walk route (no road at the door); a warrior per
   offer with the food ware of the lowest preference draw.
3. *Importance* (`DemandImportance`, lower wins): warrior food, then a site or builder, then the rest.
4. *Cost* (`logistics_cost.hpp`, fixed-point tile hundredths): carrier to offer plus offer to demand plus Remake's extras:
   noise for a finished house, a site's own terms (`siteExtra`: stone dearer so timber goes first, minus a share for
   completeness), a store at either end, pieces already in the target, the barracks-full penalty, the distribution noise of
   the (ware, house type) value, and "case A" (`sharesScarceOffer`: a finished order or `scarceOffer` house that holds at
   most one of the ware, fed from a small offer, ignores distance and pays a base from its distribution value). The
   constants are Remake behaviour in `logistics_cost.hpp`, not data.
5. *Choice* (`chooseBest`): every bid gets the fast diagonal cost; the best `kExactBids` get the exact route length and the
   lowest wins; ties by offer slot, demand slot (house before unit), then ware and site slot (timber before stone). A bid
   without a route drops out.
6. *Assignment*: with more possible deliveries than free carriers each carrier in slot order takes its best pair, its walk
   to the offer included; otherwise as many rounds as deliveries: the best pair without a carrier, then the free carrier
   nearest its offer. `assignCarrier` gives the serf a `DeliverTask`.

**Noise is an RNG draw per key, not a stream**: `RngKey{seed, RngDomain::Logistics, salt, subject, nonce = tick}`, the salt
naming the caller (`LogisticsSalt::Pass`, `PassBuilder`, `BetterTarget`, `NewTarget`, `NewTargetUnit`, `Distribution`,
`IdleThought`) and `passSalt` adding the ware; a warrior's food preference uses `RngDomain::FoodPreference`. Re-costing a
pair in a tick gives the same number, and a pass that assigns nothing changes no state.

**When the pass runs.** `m_logisticsDirty` is set only through `markLogisticsDirty()` and cleared after a pass;
`m_logisticsEveryTick` (run option, #31's escape hatch) forces a pass every tick. Setters: a new or lowered offer or demand,
a closed record, a carrier turning free, a destroyed house, a command that changes the economy, every passability update,
the mode flip, a market trade. The flag is saved and hashed. The pass is a pure function of state and tick, so the gate is
behaviour-neutral (a test pins it).

## Inputs and outputs

In: houses, free serfs, builder and warrior demand lists, hand distribution ([stores-and-modes.md](stores-and-modes.md)),
connectivity (`roadConnected`, `walkConnectAt`, `routeLength100`). Out: `Delivery` records, reservations, `DeliverTask`,
`m_foodDemands` entries removed on booking. No event; the world view reads `Delivery` through the snapshot.

## Invariants

`deliveriesMatchHouses` (`world_check.cpp`, debug check in phase 16 and on load): reservations, in-transit counters and
market in-flight equal the sums over records; a carried piece holds nothing at its source; carrier and record name each
other; a record names a house or a builder or warrior, never both; a unit is named by at most one record.
`foodDemandsHold`; `Delivery::visit` bounds. No unit, delivery or walk names a freed house (`destroyHouse` assures it).

## Deviations from Remake

#31 (pass when due, not every N ticks). Not in `deviations.md`: one record per piece with exactly-once release instead of
Remake's double abandon; offers and demands derived, not listed; no cost cache; carriers in pool slot order, ties by slot;
case A and distribution noise follow Remake's observable bid but not its RNG sequence.

## Gaps

- `updateLogistics` is one function of about 350 lines handling house, builder and warrior demands inline.
- Pairing is O(houses squared x wares) with a linear rescan of `pairs`, no cost cache (L13: on measurement).
- Whether Remake's exact phase also ignores distance for case A is a research lookup left open.
- The logistics design note says the dirty flag need not be saved; it is saved and hashed.
- Cost constants are code, not data (Remake behaviour numbers).
- An AI has no per-hand ware totals or summed offers and demands ([README.md](../README.md)).

## Tests

`delivery_test` (save with open records, close restores counters, load rejects mismatched reservations, dirty gate against
every-tick pass), `builder_delivery_test`, `ware_distribution_test`; scenarios `serf_*`, `store_*`.
