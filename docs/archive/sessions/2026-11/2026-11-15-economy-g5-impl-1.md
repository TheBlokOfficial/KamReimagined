# 2026-11-15: session 104, economy G5 implementation 1

## Scope

First G5 implementation session: the market end to end and the house statistics counters
([ADR-0021](../../../decisions/0021-economy-g5.md), [design note](../../../design/economy-g5-market-panel.md) §8).

## Done

- **Slice 1**, market ratio table: offline tool `tools/market_ratios/`, committed `assets_src/wares/market_ratios.json`,
  `kr::data` loader, pairs test. Every expected pair matches; the tool finds no near-tie within 1e-5 of x.5.
- **Slice 2a**, market state and the `SetMarketWares` / `SetMarketAmount` commands, exchange on the amount command,
  `MarketTraded` event, `HouseTypeDefinition::market` flag, ratios passed to `World`.
- **Slice 3**, market page in the house panel (new toolkit `ControlKind::Frame` for the selection outlines).
- **Slice 2b**, deliveries to the market: live demand with the 10-in-flight cap (`marketInFlight`), Out offers with
  `marketOutReserved`, accept check at the door, exchange on arrival. Builders can also take from market Out.
- **Slice 4**, split in two: sim (cancel moves free In to Out, a raise moves needed Out back to In) and render (market
  body, site and the largest ware stack from `assets_src/houses/market.json`; before this the market was not drawn).
- **Slice 14a**, `HandStats` house counters at the single funnels, recount test (run early: no dependency).
- Save version now 61. Merged `main` builds clean; quick suite 1049/1049 green.

## Decisions

- Orchestrator: M10's two sentences resolved as an accept check at the door (abandon if amount is 0 or the ware is not
  From) and Out for a ware already past the door. In-flight count as a counter, not a delivery scan. Market diagonal
  stored as 1/1. Ware stack slot base 1723 (Remake ids are 1-based). Stats counters are vectors sized from the type
  tables; no load check against a recount (an existing save test edits house state in the bytes).

## Next steps

1. Owner checks the market in game (roadmap "Czeka na sprawdzenie w grze").
2. Slice 15, the statistics page, with its mapping already in this session's scratch (redo the mapping: it is gone
   with the session); then 5a and 5b, market vocabulary and scenarios.
3. Remake lookups still due before slices 12 and 20 (note §10).
4. Backlog items added this session: marketplace look leftovers, market leftover after the last trade, same-tick save
   after a destruction.

## State

- Branch `main`, pushed. Many stale agent worktrees from earlier sessions remain under `.claude/worktrees/`; removing
  them is the owner's call.
