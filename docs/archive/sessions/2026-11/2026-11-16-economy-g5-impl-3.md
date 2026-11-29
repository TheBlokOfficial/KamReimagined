# 2026-11-16: session 106, economy G5 implementation 3

## Scope

Third G5 implementation session ([ADR-0021](../decisions/0021-economy-g5.md),
[design note](../design/economy-g5-market-panel.md) §8): the market save defect, market scenarios, the statistics
click and the delivery-mode block up to the per-type rules. Ended at the context notice point.

## Done

- **Market save fix**: both load paths (`loadWorld` and `World::visit`) built the loaded world without the market
  ratio table, so a loaded market was dead. Repro scenarios `market_amount_exchange` and `market_delivery` committed.
- **Slice 5b**, market scenarios: select rules, amount clamp and gate, exchange counts, demand cap of 10, lowered
  demand, late ware, demolish. M8's cap is pinned at a measured plateau (ticks 210 and 230), so walking changes break it.
- **Slice 16**, stats click: an icon with `quantity + wip > 0` is interactive; LMB cycles houses, sites, then plans
  (pool slot order) and centres the camera on the entrance (tile + 0.5). A plan only centres the camera (plans cannot
  be selected); a selection from the stats page keeps the page open. The cycle position is an index into the combined
  list, so a changed list can skip or repeat one entry.
- **Slice 6a**, delivery mode sim: `SetDeliveryMode`, `deliveryMode`/`pendingMode`/`modeAt`, flip at c+10 before the
  worker early return in `updateHouses`, pairing rejects non-Delivery targets; gate rejects TakeOut. Helper
  `data::HouseTypeDefinition::acceptsWares()`. Save version 62.
- **Slice 6b**, the button at (0, 42), icons 37/38, hint 153; LMB and RMB both toggle Delivery and Closed.
- **Slice 7**, in-flight serfs: target mode checked on every tile step up to the door; redirect to an accepting
  demand, open store, any store (forced `DeliverTask` flag, save version 63); `findBetterTarget`/`takeOrderFrom`
  reject closed targets; `seekHome` skips a school or barracks not in Delivery.
- **Slice 8a**: everything in D8 was already true except the town hall: `maxGold` 8 in `houses.json` (our data has no
  town hall troop costs), demand `min(30 − unmet, max − delivering)`, refusal when stock + taken deliveries > max,
  skipped for forced deliveries. Research note
  [economy-g5-townhall-gold.md](../research/kam-remake/economy-g5-townhall-gold.md).
- Code maps for slices 16, 6, 7 and 8a in `docs/archive/recon/economy-g5-recon/`. Merged `main` builds clean; quick suite
  1054/1054; all pushed.

## Decisions

- M11 amended: Remake's "exchange of the stock first" on cancel is unreachable (stock below `RatioFrom` while amount
  > 0), so it is not built; amount reaching 0 by the last trade also moves From stock to Out (not traced in MK).
- D6 amended: the source-side checks concern only TakeOut, so a Closed store or barracks keeps supplying wares; the
  "any store" fallback may pick the store the serf was heading to, so with one closed store the ware is delivered.
- Town hall max gold is fixed at the data default; the −/+ panel row is in the backlog.

## Next steps

1. Slices 9a and 9b: delivery-mode scenario vocabulary (`setDeliveryMode` order, mode reads) and scenarios for D2–D4,
   D6, D7 and the town hall cap. Pin the delivery-tick pickup of market output (§9 question 4) only after the owner
   has seen it.
2. Slices 23 and 24 (store and barracks accept flags), then the distribution block (10 to 13b).
3. Owner checks in game: market, stats page and click, delivery button and serfs turning back.
4. Many stale agent worktrees under `.claude/worktrees/` (about 70); removing them is the owner's call.
