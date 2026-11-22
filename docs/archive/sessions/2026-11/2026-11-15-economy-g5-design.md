# 2026-11-15: session 103, economy G5 design

## Scope

G5 design (market, ware distribution, in-game statistics, full house panel): Remake research, design note, design
review and ADR. No code.

## Done

- **Research** in `docs/research/kam-remake/`: [economy-g5-market.md](../../../research/kam-remake/economy-g5-market.md),
  [economy-g5-distribution.md](../../../research/kam-remake/economy-g5-distribution.md),
  [economy-g5-stats.md](../../../research/kam-remake/economy-g5-stats.md) and
  [economy-g5-house-panel.md](../../../research/kam-remake/economy-g5-house-panel.md) (with a "Gaps closed" section on
  delivery mode). The session 101 item on distribution noise for workshop timber sites is answered there (§2.4).
- **Design note** [economy-g5-market-panel.md](../../../design/economy-g5-market-panel.md), reviewed in
  [reviews/economy-g5-market-panel.md](../../reviews/economy-g5-market-panel.md) (approve with fixes, all
  applied), and [ADR-0021](../../../decisions/0021-economy-g5.md), Accepted. Commit `c23c1ad`.
- **Slice queue** of 25 numbered slices (34 rows with the a/b splits) in the roadmap and note §8.

## Decisions

- Owner: the market near-tie pairs checked in the installed game match the formula (stone→timber 6:1, gold→iron 4:1,
  bread→sword 8:1). The detailed-statistics button is cut (#41). The original had the distribution tab, so the ratios
  page is in. Store, barracks and armor-workshop accept toggles are G5 work. The market is built as in Remake; a later
  rebuild (new panel and mechanics) is expected and G5 does not prepare for it.
- Orchestrator: the market ratio table is generated offline by a `tools/` program with float32 semantics and committed
  as data. Ratio bid noise is added on top of the finished-house `Rnd(10)` and applies to sites. The shared-share case A
  is new in our logistics. The delivery mode has pending and real modes: sources check the pending mode from c+1, and
  targets use the real one from c+10, whose flip sets the logistics dirty flag. Stats counters live in a per-hand
  `HandStats` updated at the event sites.

## Next steps

1. Implement G5 from slice 1 (the market ratio tool and table), with its mapping slice first, in the roadmap order.
2. The owner still decides on TakeOut (slice 8b) and the woodcutter modes (slice 21); both stay out of the queue until
   then.
3. Two Remake lookups from note §10 must be done before their slices: case A bid recomputation (before slice 12) and
   the hungry-worker test (before slice 20).
4. A review session for `c45fb84..main` (about 23k added lines in `src`), when the owner chooses.

## State

- Branch `main`, pushed. Docs only; build and tests unchanged since session 102 (1043 tests green).
