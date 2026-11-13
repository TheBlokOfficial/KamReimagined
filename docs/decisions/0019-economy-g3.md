# ADR-0019: Economy G3: production chains, orders, deposits, fields, beasts

- **Status:** Accepted
- **Date:** 2026-11-10
- **Decided by:** orchestrator (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
Stage G3 of phase 3 makes every remaining production house work: the indoor cycles of the food and war houses, ware
orders for the weapon and armor houses, the quarry, mines, fisher, farm and vineyard, depleting stone, ore and fish,
crop growth, exhaustion, and the swine farm and stables beasts. Behaviour the player sees (numbers, timings, order of
events) is specified by the note [economy-g3-production.md](../design/economy-g3-production.md), as corrected by the
review [reviews/economy-g3-production.md](../design/reviews/economy-g3-production.md) (fixes applied). Remake-only
features left out are listed in [product-directions.md](../design/product-directions.md). The note is the behaviour
spec; this ADR binds the internal choices that span modules and the save format and extends the G1 and G2 models
([ADR-0015](0015-economy-g1.md), [ADR-0018](0018-economy-g2.md)). References such as `C5` or `D1` point to note
elements.

## Decision

1. **Scope** (note §1): the indoor cycles of every G3 house, ware orders, terrain-target work, mines, deposits, fish,
   crop growth, exhaustion, beasts, the order rows and exhausted label of the house panel, beast render, commands and
   save. Out: siege workshop, inn and school (G4), market, distribution sliders, statistics (G5), AI, sounds (events
   only), the message list (events only), and the armor workshop accept toggles.
2. **Work-plan data** (C3, C4, C5, X3): all cycles live in `assets_src/houses/work_plans.json` in the sawmill shape.
   `houseSteps` accepts a group with `times`, unrolled by the loader, and a fractional `repeat` parsed to an exact
   integer fraction (numerator, denominator); no float reaches the sim. Houses without orders keep the flat `consumes`
   AND-list; order houses carry a per-output `consumes` list of the same shape, so `canStart` has one path. Product
   counts come from `resProduction` through the importer. `houses.json` gains the per-type flags `orders` and
   `outputSumLimit`; code has no type switch for either. Loader checks: recipe wares are inputs and outputs of the
   house, unrolled plans have ≤ 24 actions.
3. **Step timing** (C2): one sim rule over the step index and the plan length, not stored per plan: half-even rounding
   of `frames × repeat` in integers, then the `−1`/`−2` branch by `k ≤ N − 10`, then 1 tick to the output. It serves
   every in-house plan, G1's included, and the in-house steps after a trip or a mine pick.
4. **Output gates** (C6-C9): a cycle starts only while every ware it would produce is below `kMaxWareOut` (one
   constant); `outputSumLimit` houses also stop while the sum of their outputs reaches it. No work means the G1 idle
   retry of `max(workerRest, 1)·10` ticks.
5. **Orders** (O1-O8): `House` gains `order[4]` (u16), `lastOrderProduced` and `orderCompletedShown`. PickOrder runs at
   cycle start in the step that takes the inputs (sequential scan after `lastOrderProduced`, slots in `outputs` order),
   and the order is spent there. `SetWareOrder{house, slot, delta}` is appended to the `Command` variant and codec,
   clamped to 0..999 and dropped for a foreign house, a non-order house or an empty slot. `WareOrderCompleted{house}`
   follows O6.
6. **Target kinds** (§4, W9): `FieldWorkKind`, `FieldAction`, `planFieldWork` and `updateFieldWork` become one target
   kind set (chop, plant, stone, fish, corn cut, corn sow, wine), append-only, with one search and one effect function
   per kind in `sim` and the per-kind data (range, cycles, after-work delay, animations, product) in `work_plans.json`.
   `WorkTask` keeps one `target`/`stand` pair and gains the kind and the fish direction. The woodcutter keeps its G1
   search. Mines are an in-house cycle with an ore pick, not a target kind.
7. **Search** (W1-W3, W5): for quarry, fisher, farm and vineyard the area is the set of tiles whose shortest path cost
   from the tile below the entrance is ≤ range·5 (Dijkstra over `Walk`, 5 straight, 7 diagonal, diagonals refused
   where an object blocks them), computed per search and not cached. Candidates are listed in tile-index order (then
   direction for fish), never in fill order; the choice is one draw from a stateless `RngKey` (domain work, subject the
   unit, nonce the tick, salt the purpose; ADR-0015 §6), with the near/far lists of W3 for farm and vineyard. A retarget
   reruns the search from the house with the old target excluded.
8. **Deposit byte** (D1, D4-D6): `m_ores` becomes `m_deposits`, a u8 per tile (resource stone, coal, iron or gold;
   stage 0..5; exhausted flag). This fulfils [ADR-0004](0004-terrain.md) point 4 with no amendment, and sim still holds
   no tile id. One data table serves import (original tile id → deposit) and render (deposit → drawn tile, coal
   included). A tile with a deposit takes its passability flags and drawn tile from the deposit, never from its
   corners; only tiles without one re-blend. Look variants and rotation are picked in render by a hash of
   `(x, y, mapSeed, stage)` (ADR-0004 point 8), not by a sim draw. The miner's pick reads the deposit; mine
   placement keeps the separate import mine-site bits, because a Remake mine stands on a mountain-edge tile with no
   ore (amended in session 84, note D1). Every dig reports through `TerrainDirty`.
9. **Stone and ore digs** (D2, D3, E5): the stone dig lowers the deposit one stage at W6 and runs the G2 flatten on
   that tile with the elevation rule ignored; at exhaustion the four corners take the ground kind of the tile below.
   Exhausted coal turns its corners to Dirt (sim). The mine picks its tile at cycle start in the rect centred on the
   tile below the entrance, by stage class and one `RngKey` draw, and lowers it at the end of the house work; the ware
   depends on the tile still holding a valid stage of that ore.
10. **Fish** (S1-S3): the water body is the `Fish` passability component of the catch tile (a lone water tile has
    `kNoArea`); a catch lowers the shoal with the highest `fishCount` in it, ties to the lower unit-pool slot, and
    removes it at 0.
11. **Fields** (F1-F7): `FieldEntry.stage` is replaced by `age` (0..254, 255 ripe) and a `stubble` bit; the visual stage
    is derived from age by thresholds in `assets_src/objects/map_objects.json`. Growth runs on a 200-bucket wheel at
    phase `tile % 200` like trees, holding growing tiles only, rebuilt from the registry on load and not saved.
    `TileSurroundings::cropField` is fed from the registry, so the crop object and tile become derived output and the
    load check compares them with the registry; this ends the ADR-0018 §10 double source. Mission import draws an age
    within the stage from a stateless `RngKey` (domain terrain, subject the tile). Sow re-checks the registry before
    writing. G2 writers set corn age 0 and wine age 1.
12. **Exhaustion** (E1-E5): `House::exhausted` becomes an append-only reason enum (none, no trees, stone, coal, iron,
    gold, fish too far, cannot catch). Quarry and fisher search twice (busy tiles excluded, then included) and only an
    empty second search sets the reason; the fisher's "too far" is a straight-line test, not the flood fill.
    `HouseExhausted{house, reason}` is emitted once per flag set; a later successful search clears the flag.
13. **Beasts** (B1-B3): `House` gains `beastAge[5]` (u8). Feeding takes 1 corn at cycle start; after the last house
    action one `RngKey` draw (salt "beast") ages a slot, then the highest slot over 3 is released and reset. An
    interrupted cycle skips the feeding.
14. **Render and house panel** (B3, D4, S3, X1, X2): beasts are drawn per slot with age > 0 from the imported beast
    table, at stage `min(age, 3)`, timed by the house flag animation counter, after the house's other actions (smoke,
    flags, idle) and under the Work1-5 layers that show the breeder, for complete houses only. `ui` builds the order rows and the Costs block with `kr/ui/panel_kit.hpp`; clicks
    leave as `HouseAction` values that `game` turns into `SetWareOrder`. The panel shows the exhaustion label while the
    reason is set. The UI holds no order or recipe rule of its own.
15. **Save** (X5): one `kWorldSaveVersion` bump without migration. New state in `visit` and `hashState`: orders,
    `lastOrderProduced`, `orderCompletedShown`, exhaustion reason, beast ages, field ages and `stubble` bits, the
    `WorkTask` kind and direction, the deposit array. The crop wheel is derived, not saved. Enum bounds on load follow
    the appended values.
16. **Tick order** (X6): unchanged from ADR-0015 §10 and ADR-0018 §15. Crop growth runs in the terrain phase beside tree
    growth, before units, which the F3 endpoints assume; work tasks run in the units phase, cycles, orders and beasts
    in the houses phase.

## Alternatives considered

| Option | Why not |
|---|---|
| Adjusted step waits stored per plan | Hand-copied off-by-ones in data; one rule over the step index is exact for every plan (C2) |
| Float `repeat` | Not deterministic across compilers; an integer fraction with half-even rounding gives the same ticks |
| Separate recipe path for "the same ware twice" | A second `canStart` branch; a per-output AND-list with counts covers it (review C5) |
| Tile-id array in sim, stage encoded in the id as Remake does | Sim would read appearance ids, against ADR-0004 points 2 and 5; the deposit byte has the same size (review §2) |
| Look variants and rotation drawn by `RngKey` in sim | Appearance in sim state; render hash gives the same uniform distribution (review D4) |
| Candidates in flood-fill order, choice from a shared stream | Result depends on fill internals and on draw order across units; tile-index order and a stateless key do not |
| Cached search areas per house | Upkeep on every passability change for a search that runs once per trip |
| Mission fields at the first age of their stage | Fields would ripen in lockstep, unlike Remake (F5; Open 1) |
| Keep `stage` beside a new `age` | A second source of truth for the field look; age with `stubble` derives it |
| One look for corn age 0 (no `stubble`) | Tiles 62 and 63 differ in Remake; dropping one would be a deviation for no gain (review F1) |
| Saved crop wheel | Derived from the registry at no cost on load |
| Remake's transition tiles around an exhausted stone tile | A second blending system; vertex-kind blending (ADR-0004 point 6) is kept unless the in-game check shows a visible difference (Open) |

## Consequences
- **Gains:** every production chain with Remake's numbers and timings, deterministic; one timing rule and one recipe
  path for all houses; resources live in one byte per tile with no tile id in sim; the field double source ends.
- **Losses:** old saves stop loading (version bump). Ties by pool slot and the candidate order differ from Remake
  internally, with the same distribution. The exhaustion ring may look different from Remake until checked.
- **Next:** the roadmap carries the slice list (goal, files, line estimate); implementation follows in the next
  session, each `sim` slice preceded by a mapping slice. Tests: the critical ones of note §11 are part of the
  definition of done; the scenario pins of §11 go to the review session, after the scenario vocabulary is added.
- **Open (TODO):**
  - fisher in-house steps, after-work delay and the walk back after a failed catch: one researcher question before the
    fisher slice (note Open 4);
  - relabel cost: whether `PassabilityCache::update` relabels the whole map on a stone exhaustion, to be measured
    (Open 5);
  - exhaustion ring look: side-by-side check in game, a `deviations.md` entry only if it differs (Open 2);
  - armor slot order (Open 3): resolved; Remake r16397 takes outputs from its own table
    (`KM_ResHouses.pas:241, 252, 516, 527`), which matches `houses.json` for all four order houses;
  - mission field ages: confirm Remake sets the random-age flag on the mission load path, else F5 falls back to the
    first age of the stage (Open 1);
  - `SowCorn` on a road: the F4 fix is Internal only if the path is reachable (Open 6);
  - Remake vs original feeding order of beasts; Remake's order is kept (Open 7).
