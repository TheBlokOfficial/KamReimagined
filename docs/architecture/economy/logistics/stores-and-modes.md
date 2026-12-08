# Stores, delivery modes, ware distribution

Part of the [economy architecture](../README.md). Spec: [economy-g5-market-panel.md](../../../design/economy-g5-market-panel.md)
sections 2 and 3, [ADR-0021](../../../decisions/0021-economy-g5.md). Code: `ware_slot.hpp`, `world_commands.cpp`, the store
and distribution parts of `world.cpp`. Kinds of house: [record-and-slots.md](../houses/record-and-slots.md).

## State

- Per house: `deliveryMode`, `pendingMode`, `modeAt`; per store `notAccept` and `notTakeOut` flags; a town hall's gold
  limit `maxGold` (data).
- `m_distribution[hand][row][slot]` (saved, hashed): a value per (ware, house type) pair listed in
  `houses/ware_distribution.json`; the loader gives table order and defaults, any other pair reads the maximum.

## Mechanisms

**Stores.** A store demands every ware it does not refuse (`notAccept`), unlimited, and costs an extra, so it is the last
resort. A store feeds another store only in TakeOut (`stockPairAllowed`), evacuating wares not flagged `notTakeOut`.
`storeBarred(owner, ware)`: while the owner has a finished barracks in `Delivery` accepting an arms ware, no store takes it,
so arms go to the barracks; a barracks as source sends only to a market or, evacuating, to a store. A town hall limits gold
by `maxGold`: demand is capped and a carrier on the way turns back when stock plus in-transit passes it.

**Delivery modes.** `SetDeliveryMode` sets `pendingMode` and `modeAt`; a second command overwrites both;
`updateDeliveryMode` (in `updateHouses`, phase 8) flips the real mode at `modeAt` and marks logistics due.
- `Delivery` takes and gives.
- `Closed` keeps its demands but gets no serf; a serf inside the door still delivers, one walking is redirected; a Closed
  source keeps giving.
- `TakeOut` also offers its stock (a market's In, an ordinary house's unlocked inputs, a store's stock to other stores); a
  serf walking to a piece the source no longer evacuates abandons.
- Pairing sees the real mode; a store or barracks as source reads `pendingMode`, so it reacts the tick after the command.
- Closed-for-worker is a different flag ([commands-and-unlocks.md](../houses/commands-and-unlocks.md)).

**Ware distribution.** `SetWareDistribution` (indices into the table, value in range, else dropped) stores the value and
runs `updateInputDemand` on every house of the hand in the same call. `distributionCap` limits stock plus en route to the
value; lowering closes unstarted demand and never removes stock. The value also feeds bid noise and case A
([offers-and-pass.md](offers-and-pass.md)).

## Inputs and outputs

In: `SetDeliveryMode`, `SetHouseAccept`, `SetHouseTakeOut`, `SetWareDistribution` (phase 11). Out: demands and offers
through the derived view, logistics marked due on a flip or a distribution change.

## Invariants

The role fields are held only by a type of the matching role and `House::visit` bounds enums and counts; the distribution
table is read by index and out-of-range commands are dropped. `ware_distribution_test` checks the file against the house
table.

## Deviations from Remake

#45 (distribution sliders, accept switches, take-out mode adopted as in Remake). Not in `deviations.md`: delivery-mode and
distribution RNG use this project's key family. Not in the sim: saving distribution between games.

## Gaps

- Role tests are ladders over house type (`isMarket`, `isBarracks` repeated); ADR-0023's role structs are not built.
- Two `isBarracks` with different meaning; the ADR names the rename to `hostsRecruits(type)`, not done.
- ADR-0021 item 18 lists TakeOut as pending; it is implemented.
- `kWareCount` is checked against `wares.json`, so a data file cannot add a ware.

## Tests

`ware_distribution_test`, `house_test`; scenarios `delivery_mode_*`, `distribution_*`, `store_*`, `takeout_*`,
`no_take_out_*`, `delivery_town_hall_gold_cap`.
