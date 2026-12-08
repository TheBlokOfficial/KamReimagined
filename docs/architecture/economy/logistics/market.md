# The market

Part of the [economy architecture](../README.md). Spec: [economy-g5-market-panel.md](../../../design/economy-g5-market-panel.md),
[ADR-0021](../../../decisions/0021-economy-g5.md). Code: `market.cpp`, `world_commands.cpp`. Trade is Remake's only (#46):
one market, instant exchange by ratio, no prices, no trade between players.

## State

On the `House` ([record-and-slots.md](../houses/record-and-slots.md)): `marketFrom`, `marketTo`, `marketAmount` (trades
left), `marketOut[ware]`, `marketOutReserved`, `marketInFlight`, `stock` as In. The ratio table `wares/market_ratios.json` is
generated offline by `tools/market_ratios`; at run time only integers (`RatioFrom`, `RatioTo`) are read and no price exists;
a world without the table has no market (`ownMarket`).

## Mechanisms

- *Select*: `SetMarketWares` is ignored while trades are left; choosing a ware clears it on the other side.
  `SetMarketAmount` changes the amount by a delta within the cap, only for a pair with a ratio; it first moves a waiting
  From from Out back to In (`moveOutToIn`), runs `exchangeMarket`, and at zero moves unreserved In stock to Out
  (`moveInToOut`: offered and hauled to a store, not refunded in place).
- *Demand* (`marketDemand`): while trades are left, From only: `amount * RatioFrom` minus In, Out and in-flight, limited by
  `kMaxMarketInFlight`; live, so lowering the amount drops unstarted demand at once.
- *Accept*: a carrier at the door abandons when the market is not accepting From; one inside hands the piece to Out
  ([delivery-task.md](delivery-task.md)).
- *Exchange* (`exchangeMarket`): instant, in the call that caused it (a From arrival, each amount command). Trades =
  min((free In + Out of From) / `RatioFrom`, amount), bounded by the u16 room in Out; In pays first, then Out; To goes to
  Out; emits `MarketTraded{house}` and marks logistics due. Reserved pieces are not traded.
- *Demolish* loses everything in and out; the market has no worker.

## Inputs and outputs

In: `SetMarketWares`, `SetMarketAmount` (phase 11), From deliveries. Out: To wares in Out offered through
`offeredWares` ([offers-and-pass.md](offers-and-pass.md)), `MarketTraded`, logistics due, `marketInFlight` booked and
released by `Delivery` records.

## Invariants

Only a market type holds market state; `marketInFlight` equals the sum over records (`deliveriesMatchHouses`); `House::visit`
bounds counts. The exchange has no randomness and no float at run time.

## Deviations from Remake

#46 and #47 (the market is Remake's, a rebuild later; Remake's dismiss is not built). Not in `deviations.md`: the ratio table
is computed offline with float32 rules so the game holds no prices; `MarketTraded` carries no sound.

## Gaps

- Not in the sim: mission-side market locks, price-based trading, the market's ware-on-ground drawing, Remake's dismiss.
- ADR-0021 item 4 says the market has no in-flight counter; the code has `marketInFlight`.
- `kMaxMarketInFlight` is a code constant.

## Tests

`market_ratios_test`; scenarios `market_*`. The exchange arithmetic has no C++ test beyond the scenarios.
