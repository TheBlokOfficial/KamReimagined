# ADR-0021: Economy G5: market, ware distribution, statistics, full house panel

- **Status:** Accepted
- **Date:** 2026-11-15
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
Stage G5 of phase 3 gives the economy its trade and its tuning: the market exchanges wares, the player sets how wares
are shared between houses, an in-game page counts houses and units, and the house panel gets the delivery mode, closed
for worker, worker states and the woodcutter mode. Behaviour the player sees (numbers, timings, order of events) is
specified by the note [economy-g5-market-panel.md](../design/economy-g5-market-panel.md), as corrected by the review
reviews/economy-g5-market-panel.md (fixes applied). The note is the
behaviour spec and holds the Remake numbers; this ADR binds the internal choices that span modules and the save format,
and extends the G1 to G4 models ([ADR-0015](0015-economy-g1.md), [ADR-0018](0018-economy-g2.md),
[ADR-0019](0019-economy-g3.md), [ADR-0020](0020-economy-g4.md)). References such as `M2` or `D6` point to note elements.

## Decision

1. **Scope** (note §1): market, ware distribution with the ratios page, statistics counters and page, delivery mode
   with closed and TakeOut, closed for worker with the worker reaction, worker states, woodcutter mode, and the checks
   of the repair, demolish and site pages. Out: unit dismissal (no such game feature), the detailed statistics button
   (cut, deviation [#41](../design/deviations.md)) and the results screen, the "save distribution between games" setting, the message list and its messages, mission locks.
2. **Hand-over rule**: as in [ADR-0020](0020-economy-g4.md) §3. The deviation [#38](../design/deviations.md) applies to
   every new task. Tick order is unchanged from ADR-0015 §10 and ADR-0018 §15; commands apply after the houses of their
   tick and are first seen at the next one, which is Remake's order.
3. **Market ratio table** (M1-M4): prices are not game data. A program in `tools/` holds Remake's price definition and
   computes the 28 × 28 `RatioFrom` and `RatioTo` with float32 semantics, applies the Trunk to Gold ore override and
   writes the table as a committed data file of u8 entries. The sim and the loader read integers only; no price or
   rounding exists at run time. The tool reports pairs near a .5 and the data file marks them for the owner's check in
   the installed game; the owner checked three of them (Stone to Timber 6:1, Gold to Iron 4:1, Bread to Sword 8:1) and
   all match the formula, so the report stays only as a safeguard. Thousandths or exact rationals are not used: they
   round some pairs differently from Remake.
4. **Market state and trade** (M5-M13): the In stock is the existing `House::stock`; the house adds `from`, `to`,
   `amount` and a per-ware `out` count. Wares in flight are read from the market's open and assigned demands, with no
   second counter. The exchange is instant and runs in the same call as its cause: on a From delivery and on each amount
   command. `MarketTraded{house}` is the only new event. The accept rule sits in the delivery target check. A later rebuild of the market is expected
   (note M15); G5 does not prepare for it.
5. **Distribution table** (R1-R4, R9): one table per hand, 16 bytes, kept in sim hand state, saved and hashed. Slots,
   order and defaults come from a data file beside `houses.json`; any pair not in it reads 5. `SetWareDistribution` is
   gated on indices and range, applies after the houses of its tick and re-runs the demand update of all houses of the
   hand in the same call. The demand cap per house and ware is stock plus en route at most `distr` and at most 5 en
   route; lowering closes unassigned demands at once and never removes stock.
6. **Bid noise** (R5-R8): every house demand, finished or not, adds `Rnd(16 − 3 × distr)` tiles on the existing key of
   (demand, offer, tick). A finished house keeps its `Rnd(10)` and the two add; a site keeps `siteExtra` and gains only
   the ratio noise. At `distr` 5 nothing extra is drawn, since parity with Remake's RNG draws is not needed.
7. **Shared share, case A** (R6): a finished house that does orders or is the iron smithy, with an offer of at most 2
   and at most 1 of the ware inside, gets a distance-free base from `distr`; the other extras still add. Our logistics
   has none today and the service order is visible, so it is added. The exact phase (`chooseBest`) must keep the
   distance-free cost of such a bid; how Remake's exact phase treats it is a research lookup before slice 12.
8. **Statistics** (ST1-ST4): a `HandStats` per hand, owned by the world, saved and hashed, with house counters
   (`quantity`, `wip`, `open`) and unit counters (`quantity`, `training`). Counters change at the places that emit the
   matching events, on the event's tick, not by scanning in the page. No ware counters. A test compares the counters with
   a brute-force recount after a scenario that places, cancels, builds, destroys, trains and kills.
9. **Delivery mode** (D1-D6): `SetDeliveryMode` sets `pendingMode` and `modeAt = c + 10`; a second click overwrites
   both. The real mode flips in the houses phase of tick `modeAt`; the panel icon follows `pendingMode`. Serfs and the
   pairing see the real mode, except a store or barracks as a ware source, which checks `pendingMode` and so reacts from
   `c + 1`. A serf inside the target door always delivers; one carrying toward a closed target is redirected. The mode is
   not the same as closed-for-worker, which is its own flag with its own command (item 10).
10. **Logistics dirty flag** (D4): pairing runs only when `m_logisticsDirty` is set, so the flip of the real mode sets it
    on `modeAt`, and the returned house is paired in that tick's pass. Remake's restart cadence was not traced; the
    owner checks the feel after slice 6b.
11. **Closed for worker and woodcutter mode** (D9, D10, P10): `SetClosedForWorker` toggles a `closedForWorker` flag on
    the house; the worker reacts at its first update step after the command, by state, and the worker search skips the
    house. `SetWoodcutterMode` applies at once and the work plan reads the mode. Hungry worker is read from the G4
    condition threshold; the panel shows, the sim only reads.
12. **Commands** (X1): appended to the `Command` variant and codec: `SetMarketWares`, `SetMarketAmount`,
    `SetWareDistribution`, `SetDeliveryMode`, `SetClosedForWorker`, `SetWoodcutterMode`. The apply gate checks hand,
    complete house of a type that has the feature and ranges. No command draws from the RNG.
13. **Data** (X3): no balance number in code. The ratio table, the distribution table and `houses.json` flags (delivery
    mode button types, woodcutter modes) are data. The loader checks table size, entries 1..255 with one of each pair
    equal to 1, that distribution wares and house types exist and that defaults are 0..5.
14. **Save and hash** (X5): `kWorldSaveVersion` bumps per slice without migration. Market state, house mode fields,
    `closedForWorker`, woodcutter mode, the distribution table and `HandStats` go in `visit` and `hashState`. No
    hashed-container iteration; the stats page scans in id order.
15. **RNG** (X6): no new domain; distribution noise uses the existing bid-noise key family with the site pair included,
    unless mapping finds that key unfit.
16. **Testing**: scenario files for what a scenario can express ([ADR-0017](0017-scenario-expectations.md)), with
    vocabulary as its own slice before the scenarios (note §7, §8). Critical C++ tests only: the hand-computed ratio
    pairs against the loaded table, command codec round trips, loader checks, the stats recount, and the bid noise range
    per `distr`.
17. **Slices** (note §8): slices numbered 1 to 25 (some split a and b), with the thin end-to-end path first, each
    visible in game. Slices 23 to 25 (store accept flags, barracks accept and recruit-accept flags, armor workshop
    per-ware toggle) are firm: 23 and 24 follow the delivery-mode block, 25 follows the distribution block. Until they
    land the flags read as clear. The ratios page is in G5 and is not a deviation: the original had it.
18. **Pending the owner** (note §9 question 9): TakeOut delivery mode (slice 8b, the rest of slice 8 is firm) and the
    woodcutter modes (slice 21). Until decided the delivery button cycles Delivery and Closed. Left out: the setting to
    save distribution between games and unit dismissal. Each visible departure is entered in
    [deviations.md](../design/deviations.md) once accepted.

## Alternatives considered

| Option | Why not |
|---|---|
| Prices in thousandths in data, ratios computed at load | Perturbs quotients about a thousand times more than the near-tie window; some pairs round differently from Remake |
| Exact rational prices at load | Exact ties are not ties in float32, so rounding can still differ; the offline tool matches Remake's `Single` arithmetic |
| A second in-flight counter on the market (as Remake) | Duplicates what open and assigned demands already say and can drift |
| Ratio noise replacing `Rnd(10)` for houses with a setting | Changes service order against Remake, where both extras add |
| Distribution noise only for finished houses | Misses the armor workshop timber site, whose order of service is visible |
| Flipping the delivery mode at the click | Remake delays it by 10 ticks and in-flight serfs depend on that window |
| Real mode only for store and barracks sources | A serf about to take a ware would react 10 ticks later than in Remake |
| Pairing every tick to pick up the flip | Cost for no gain; the dirty flag set at the flip gives the same tick |
| Counters recomputed by scanning houses and units in the page | Cost grows with the world; event updates are exact and guarded by the recount test |

## Consequences
- **Gains:** market, distribution, statistics and the full house panel with Remake's numbers and ticks except where
  #38 applies, deterministic and covered by the replay and save checks of the scenario runner. The ratio table is
  reproducible from the tool and independent of run-time arithmetic.
- **Losses:** old saves stop loading (version bump). Until the message list exists, the hungry-worker and missing-worker
  messages are absent. Until slices 23 to 25 land the accept flags read as clear.
- **Next:** slices 1 to 25 (34 rows with the a, b splits); slice 3 (market page) is the first point where the market can be checked in game. The queue
  (goal, module, line estimate, status) is in the [status](../status.md); files and predecessors of each are in note
  §8. Each `sim` slice is preceded by a mapping slice. Implementation follows in the next sessions.
- **Open (TODO):** TakeOut and the woodcutter modes, pending the owner (note §9, question 9); the market output
  pick-up on the delivery tick (question 4); whether a cut work step loses consumed inputs (question 5). Lookups of note §10: Remake's exact phase for case A
  (before slice 12), the exact hungry-worker test (before slice 20), the track bar step, and the mapping questions per
  slice.

Corrected 2026-12-08 (owner): the code keeps and checks an in-flight counter on the market (`House::marketInFlight`), contrary to item 4. The owner accepts the TakeOut delivery mode of item 18 as implemented.
