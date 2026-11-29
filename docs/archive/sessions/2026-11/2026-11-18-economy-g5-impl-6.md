# 2026-11-18: session 109, economy G5 implementation 6

## Scope

Sixth G5 implementation session ([ADR-0021](../decisions/0021-economy-g5.md),
[design note](../design/economy-g5-market-panel.md) §8): the three branches left by session 108, TakeOut for every
house type, closed for worker, the distribution and statistics scenarios. Everything listed is merged to `main`
(40a8e99) with a green quick suite (1062).

## Done

- **Reserved TakeOut pieces follow Remake.** Production, the inn and the school may consume a piece offered for
  TakeOut; a serf sent for it gives up on the walk or at the pickup step. `reservedIn` is only accounting (offered =
  max(0, takeable − reserved)). No deviation. Barracks equipping follows the same rule (8b-2).
- **8b-1 and its scenarios.** Four TakeOut scenarios (house, market In stock, school gold, production race). The flip of
  an order at c is seen by expectations at c+11, as in `delivery_mode_flip_timer`.
- **8b-2.** Store and barracks evacuation in TakeOut and the per-ware no-take-out flag, command
  `SetHouseTakeOut{house, ware, allow, all}` (mirrors `SetHouseAccept`, codec index 30), inherited like the accept flags,
  save v69. A barracks offers its stock in every mode; the pair rule lets it reach only a market, or a store or barracks
  while the source is in TakeOut with the flag clear. The in-flight check reads `pendingMode`.
- **8b-3.** Delivery button cycles Delivery, Closed, TakeOut (LMB forward, RMB back, icon 664); store cells show the
  orange triangle 676 while the flag is set, RMB toggles it, Shift sets all.
- **12a, 12b.** Bid noise `Rnd(16-3*distr)` with case A in the pass and in the serf's target choice (`delivery_target.cpp`
  now reads the real distribution value).
- **18, 19.** Closed for worker: command `SetClosedForWorker` (index 29, save v68), worker search and `assignWorker`
  skip a closed house, stats `open` ∓1, button at (60, 42) with hint 1029 and the unit name, red triangle 49. A grey
  button stays clickable (new `Control::imageEnabled`). The worker reacts on the next step (`World::leaveClosedHome`):
  inside it walks out, outside it drops home and task, a meal finishes first; the cut step loses what it consumed;
  `HouseUnstaffed` is suppressed while closed.
- **Vocabulary and scenarios.** 13a and 13b (four distribution scenarios), 17a and 17b (hand `statsHouses`,
  `statsUnits`; five scenarios), 22a and 22b (`setClosedForWorker`, house `closedForWorker`, `hasWorker`, `workState`,
  unit `hasHome`; six scenarios). Code maps `slice18-map.md`, `slice8b2-map.md`, `slice19-map.md` in
  `docs/archive/recon/economy-g5-recon/`.

## Open

- **Not pinned by scenarios.** Case A noise (a settled state cannot express the order of service between two sites);
  a hand with distribution 0 from the start (no vocabulary for initial values); store and barracks evacuation and the
  no-take-out flag (no vocabulary yet).
- **Unverified against Remake.** Our `storeBarred` rule keeps arms out of a store while the hand has a barracks, so a
  store's arms cannot evacuate to another store; Remake not checked. The barracks source gets no store extra in
  `pairExtra`. The barracks page has no no-take-out triangle or RMB handler (the map covered only the store).
- **Missing text.** Hint 1260 ("Supply of %s is prohibited") is not in our text resources; the triangle has no hint.
- **RNG correlation.** `distributionNoise` replaces the salt with `Distribution`, so a target choice draw can repeat a
  pass draw on the same tick. Deterministic; only a correlation.
- **Slow suite on `main`** not run; in the 12a worktree three campaign mission tests failed in `populateWorld` (AED01).

## Next steps

1. Vocabulary and scenarios for `SetHouseTakeOut` and store and barracks evacuation.
2. One research slice: Remake's arms evacuation store to store with a barracks present, the barracks source's store
   extra, and the barracks page take-out flag UI; then the fixes and the barracks UI.
3. Slice 25 (armor workshop per-ware toggle), slice 20 (panel checks; P9's hungry test needs a Remake lookup first).
4. Run the slow suite on `main`.
5. Slice 21 waits for the owner (woodcutter modes).
