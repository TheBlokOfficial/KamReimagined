# Review: house roles as a shared mechanism (code-quality step 6)

Design review of [house-roles.md](../../design/house-roles.md) at main 848564f, code spot-checked there. Every element is
**Internal** (no player-visible change). **Overall verdict: approve with fixes.** Keep `deliveryKind` and the ladder
slices 3–6 with the fixes below. Replace the side tables (slices 8, 10, 11) with role structs inside `House`. Slices
13–14 stay open until the descriptor models the builder's real phases.

## Findings, by impact

**F1 [major] The ladder order differs between sites today, so "identical even with both flags" is false**
(house-roles.md:29-30). Demand, offer, pickup and source reservation test the stock target first
(world.cpp:414-418, 448-455; deliver.cpp:122-125; market.cpp:103-106; world_check.cpp:320-322). Booking, hand-over
and the target recount test the market first (world.cpp:482-484, 503-505, 531-533, 547-549; deliver.cpp:332-339;
world_check.cpp:341-343), and the panel does too (game house_panel.cpp:239 before :243). Take a type with
`accepts: any` and `market: true`. Today it gets unlimited store demand but books `marketInFlight++` and hands the
piece to `marketOut`. A store-first `deliveryKind` would book nothing and hand to `stock`, which is a different
result. No current data sets both flags, so behaviour is identical only for data that can load. **Fix:** make open
question 1 a precondition. The houses.json loader rejects `market` together with `accepts != none`
(data/src/house_types.cpp:388, next to `readMarket`), with one parser test. Add that file and test to slice 3 (or to
slice 1, which already edits house_types.cpp). Correct the sentence in the ADR.

**F2 [major] world_check.cpp:304-308 is not a restatement of `stockPairAllowed`.** It deliberately ignores mode and
keep-in (comment at :301-303: an evacuation record stays valid until its serf sees the source leave TakeOut), and it
has no store-to-store rule. If slice 6 routes it "through the runtime functions", load starts rejecting valid saves
taken mid-evacuation after the source left TakeOut, or after a store's TakeOut ended with a store-to-store record
still in flight. The hash dump cannot see this, because validation only accepts or rejects. **Fix:** in slice 6 add
a mode-free `pairPossible(sourceKind, targetKind)` (barracks: market or stock target; others: any). It replaces only
:307-308, and `stockPairAllowed` stays the walk and pairing rule. Add one save/load test: a barracks evacuation record
whose source has gone back to Delivery loads.

**F3 [minor] `pairExtra` (logistics_cost.hpp:49-65): a market target currently falls into the slot branch.** It
gets `storeSource ? kStoreExtra : 0` plus the `wareIn` term, which is zero only because a market has no input slots,
and the term keeps its `buildState == Done` test for sites. The switch must give `Market` that branch, not 0. Write
the exact case table in the ADR.

**F4 [minor] The rename needs a site list.** These calls are `sim::isBarracks` (Done arms stock) and become
`DeliveryKind::Barracks`: world_commands.cpp:53, 77, 93, 104 (`SetClosedForWorker`), world_check.cpp:110, 113, 307,
336, world_save.cpp:308, deliver.cpp:108, world.cpp:452, 764, 773, logistics_cost.hpp:53. These are
`World::isBarracks` (`!equips.empty()`, any build state) and become `hostsRecruits`: world_houses.cpp:166, 215,
world_check.cpp:408, world.cpp:780, barracks.cpp:43, 78, 107, 163. The note's mapping is right. Put the list in the
slice 8 brief so no site flips meaning.

**F5 [minor] The side-table lifetime text is inaccurate** (house-roles.md:41-43). `destroyHouse` clears `recruits`
and `eaters` before the kill (world_houses.cpp:411-413), so it needs no Dying read for them. `countTraining` reads
`schoolQueue` from the `const House destroyed` copy (:407, :458). A copy carries no table entry, so its signature
would have to change. This is moot under the recommendation below.

**F6 [minor] Panel priority is not a flat list** (house-roles.md:135). The builder runs site (return), generic
repair/delivery/exhausted, market (return), store (return), the economy guard (return, :258-260), woodcutter (:263),
the generic worker row (:272-296), barracks (return), school, then lines and orders. Market and store skip the worker
row, but barracks keeps it, and woodcutter comes before the worker row, not after school. One `exclusive` flag cannot
express that.

## Item 2: side tables (slices 7–11). Verdict: replace with a middle path

| Criterion | `RoleTable` + layout switch (7–11) | Role structs in `House` (7 only, plus an optional block slice) |
|---|---|---|
| Lines | ~+410/−310, net +100 | slice 7 ~+80/−40, no accessors or table template |
| Correctness risk | new lifecycle: attach in 2 places, release at sweep, Dying reads, the `destroyed` copy, `completeSite` flag inheritance across 2 entries, presence validation | none new: a struct is always there and zero without the role, which is what `housesMatchTerrain` already checks |
| One place per mechanic | struct + 1 line in `forEachRoleTable` | struct with its own `visit` and `validate`; `House::visit` calls it once |
| Determinism | dense order hidden, but a new class of slot-keyed bugs | unchanged |
| Save risk | version bump in the riskiest slice | none (slice 7 keeps the byte order); optionally one bump that moves to per-role blocks |
| Performance on 1024×1024 | saves ~400 B × hundreds of houses = <0.5 MB; the logistics loop is house × house × ware, so cache gain is negligible and the extra indirection may cost as much | same as today |

House counts are hundreds, so the memory argument (house-roles.md:10-11) buys nothing measurable, and the owner's bar
(the step must shrink the code) rules out a net +100 lines. **Recommendation:**
- Keep slice 7, with the role structs (`StockPool`, `MarketTrade`, `RecruitHost`, `SchoolQueue`, `InnSeats`) as
  direct members accessed as `house.stockPool.stock[w]`, with no accessor layer.
- Drop slices 8 (accessors) and 10–11.
- Optionally add one later slice that reorders `House::visit` into per-role blocks. Each struct gets
  `visit(ar)`, `operator==` and a `valid(type)` holding the checks now at world_check.cpp:87-113. That slice bumps
  to 73, rejects v72, and records a new hash baseline.
- Keep slice 9's read views only if `ui`/`content` need them beyond plain struct access; otherwise drop them.

This gives "a new role touches its struct plus one line in `House`" without a lifecycle. Revisit tables only if a
profile shows `House` size mattering.

## Item 3: verification

**Slices 3–5: the hash dump is enough.** It hashes the full saved state (`World::hashState` uses `visit`) at the end
of all ~150 scenario files, which include market_*, store_*, barracks_*, takeout_*, armor_refuse_*,
delivery_town_hall_gold_cap, store_barred_* and serf_* (pair, retarget, bidding). It also runs TSK04 at its end and
after a midpoint load. The script only adds store-area houses, so the mission adds little for market or barracks.
Cheap addition: also dump `scenario_files_test`'s sampled hashes, so a transient divergence that reconverges is caught.

**Slice 6 is not covered.** Load validation does not change the hash. The quick suite's per-scenario mid-run
save/load (scenario_files_test.cpp:134-150) exercises it at one tick only. Add the F2 test and one negative case (a
barracks record with a non-arms ware is rejected).

**`[.house-dump]`** is sound for a layout change, but under the middle path only the optional block slice needs it.
Write it in that slice's predecessor, against plain struct access.

## Item 4: panel and input (12–14)

- **Slice 12 (shared `WareCell`, `UnitChooser`, collapsed actions): keep.** It is the real removal, keeps `ui` free
  of `sim` through final strings, and needs nothing from the sim decisions.
- **Slices 13–14: open.** Will the descriptor model the builder's phases (F6), for example a `phase` field
  (economy-free / after guard / after worker row) plus `exclusive`, or will the builder keep its if-chain with each
  branch calling one `fillX` and the descriptor serving only clicks?
  - Pin the order in the ADR from game house_panel.cpp:208-421, not from memory.
  - The optimistic chooser choice (`m_schoolChoice`/`m_barracksChoice`, a builder parameter today) must enter
    `PanelContext`, so the descriptor depends on `GameInput` state; name it there.
  - `HouseBinding` filled by `fill` and read by `click` couples the two functions by convention. Make it one struct
    per descriptor.
  - For six pages, a plain ordered function list is as short as a pointer table; pick the simpler one.

## Item 5: slices

- Slice 1 spans data, sim and render (three subsystems): split render (beast index) into its own slice.
- Slice 9 spans sim, game and content: split it, or drop it under the middle path.
- Slice 11 has 5 files.
- Slice 3 must add the F1 loader rejection and its parser test.
- Slice 6 must add the F2 save/load tests.
- The order (flags, ladders, structs, panel) is right. Slices 12–14 depend only on the read paths, not on 10–11.

## Item 6: open questions

1. **Reject in the loader, mandatory, in slice 1 or 3** (F1). Without it the derived kind changes booking and
   hand-over for such data.
2. **Keep** the work parameters in `House`.
3. **Generic refusal mask: keep.** Converting `bool[28]` to a u32 changes the save bytes unless `visit` still writes
   28 bools. Either keep the per-ware encoding (hash-neutral) or fold it into the one optional bump.
4. **Moot under the middle path.** If tables stay: release at sweep, and `countTraining` takes the slot, not the copy
   (F5).
5. **Keep `[.house-dump]` only if a layout or block bump happens.** Otherwise it is 80 test lines guarding nothing.
