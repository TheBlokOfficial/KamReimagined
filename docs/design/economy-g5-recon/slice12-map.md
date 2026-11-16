Commit 6b5809a

# G5 slices 12 and 13a/13b mapping: bid noise by distribution ratio (R5-R8, case A) and distribution scenario vocabulary

## Verdict

Slice 10 is merged: the table, hand state, `SetWareDistribution`, the cap and R4 `closing` all exist
(`world.cpp:811-852`, `:1213-1228`, `:1965-1981`). Slice 12 is bounded and needs one decision the spec leaves open:
the noise helper `noiseOrSiteExtra` (`logistics_cost.hpp:85`) is called from four places, one in `logistics.cpp` and
three in `delivery_target.cpp` (re-rating at pickup, a new target, a takeover). Changing it for the pass only leaves
the other three rating pairs differently, which the code comments forbid ("as the pass draws it"). So slice 12
touches `delivery_target.cpp`, which slice 8b is changing (see "Overlap"). Case A is new, not a tweak: it needs a
`Pair` flag so the offer-to-demand distance is dropped in the fast and the exact phase. The Remake gap on "does the
exact phase recompute case A" is closed: it does not (`KM_HandLogistics.pas:1521-1522`).

## 1. Spec extract (verbatim)

`docs/design/economy-g5-market-panel.md:96-99`:

- R5: "Every house demand, finished or not, adds `Rnd(16 − 3 × distr)` tiles (in fixed-point tile units) from our sim RNG, `distr` = the table value for (ware, the house's final type). A finished house keeps its `Rnd(10)` as well (the two add, LC §2 rows 1 and 3); a site keeps `siteExtra` (`−4 × share delivered`, stone +0.1) instead of `Rnd(10)`, and gains the ratio noise it lacks today. Values: distr 5 none; 4 0..3; 3 0..6; 2 0..9; 1 0..12; 0 0..15" (Observable)
- R6: "A finished house that does orders or is the iron smithy, with an offer of at most 2 and at most 1 of the ware in the house, ignores distance: `bid = 5 + (5 − distr) × 4 + Rnd(16 − 3 × distr)` (DS §2.3 case A; LC row 1a). Only the distance part is replaced; the other extras (`Rnd(10)`, `+20` per piece in the house) still add after this base. Our logistics has no case A ..., and the service order is visible, so G5 adds it (slice 12). Our exact phase (`chooseBest`) overwrites the cost of the best 5 bids with the route cost, so a case A bid must keep its distance-free cost there; whether Remake's exact phase does the same is a research lookup (§10)" (Observable)
- R7: "Only (ware, type) pairs with a setting are noisy: timber for an armor workshop site (default 2: `Rnd(10)`) and weapon workshop site (default 5: none); every other site reads 5. Site demand amounts stay the full cost, unrelated to ratios; only the order of service changes (DS §2.4)." (Observable)
- R8: "Our own key per (demand, offer, tick) as the existing bid noise uses (X6 of G4: one stream per key per tick, each pair evaluated once); a finished-house pair with a setting below 5 draws twice (`Rnd(10)` and the ratio noise, R5). `distr` 5 draws nothing extra: we need no RNG-draw parity with Remake, which draws `Rnd(1)` there (DS §2.3)" (Internal)
- X6 (`:176`): "Distribution noise uses the existing bid-noise key family (R8) with the site's pair included; no new domain unless the mapping finds the bid key unfit"
- Test plan (`:190-192`): "Distribution: the bid noise range per `distr`: a finished smithy at distr 2 draws 0..9 plus 0..9, a site at distr 2 draws 0..9 plus `siteExtra`, any house at distr 5 draws only the `Rnd(10)` it has today."

§8 rows (`:251-253`):

| 12 | Bid noise by ratio for houses and sites on top of `Rnd(10)`, shared share case A added (R5-R8) | `logistics_cost.hpp`, `logistics.cpp` | 180 | 10 | none visible in a short test; a scenario shows it |
| 13a | Distribution vocabulary | scenario parser, translation, evaluator, README | 60 | 12 | none |
| 13b | Distribution scenarios | the scenario files | 80 | 13a | none |

## 2. Remake: what R5-R8 rest on (DS = `docs/research/kam-remake/economy-g5-distribution.md:48-59`)

DS §2.3 table: A = shared share (complete house, `DoesOrders` or iron smithy, offer count <= 2, house has <= 1 of the
ware): distance ignored, `5 + (5 - distr)*4 + KaMRandom(16 - 3*distr)`, fast pass only. B = any other house demand:
route cost `+ KaMRandom(16 - 3*distr)`. C = site: `-4 * BuildResDeliveredPercent`, stone `+0.1`, no `Rnd(10)`.
D = complete house, other demand: `+ KaMRandom(10)`. A and B both then fall through to C or D. Lower bid is served first.

Gap closed by source (`D:\Projekty\kam_remake_ref\src\hands\KM_HandLogistics.pas`, read-only):
```
1516  if fDemand[dWT,iD].Loc_House.IsComplete
1517    and (gRes.Houses[...HouseType].DoesOrders or (...HouseType = htIronSmithy))
1518    and (aOfferCnt <= 2) //Little resources to share around
1519    and (fDemand[dWT,iD].Loc_House.CheckWareIn(dWT) <= 1) then //Few resources already delivered
1520  begin
1521    if aCalcKind = dckAccurate then
1522      Exit;
1524    // Just set it to non-tpNone value, which will mark this calculation as a valid
1525    aBidBasicCost.OfferToDemand.Pass := tpWalkRoad;
1528    aBidBasicCost.OfferToDemand.Value := 5 + (5 - distr)*4 + KaMRandom(16 - 3*distr...);
```
- Exact phase: `dckAccurate` exits at `:1521-1522` with the fast value kept and no route check, so the case A cost stays
  distance-free through the best-5 comparison (answers §10 of the spec, R6 last sentence). Internal.
- Case A needs no route check at all in the fast pass; ours already requires `roadConnected` (`logistics.cpp:140`).
- After case A the code falls to `:1572-1585` as for any bid, so a finished house still adds `Rnd(10)` (`:1585`), and
  `+1000` from a store offer (`:1587-1590`); `+20` per ware in the house is in `TryCalculateBid` (`:1594-1650`, not read
  here; ours is `pairExtra` `logistics_cost.hpp:59-62`).
- `distr` is read for any `Loc_House` demand, a site included (`:1509-1511`); "complete" gates case A only.
- `GetBuildResDeliveredPercent = delivered / (wood + stone cost)`, a fraction 0..1 (`KM_Houses.pas:1225-1228`); this is
  the unit `siteExtra` already uses (`logistics_cost.hpp:80`, `4 * kTile * delivered / total`). DS gap closed.
- `DoesOrders = NeedsPlayerOrder` from the house data (`KM_ResHouses.pas:605-608`); ours is `houses.json` `"orders":
  true` = weapon_smithy (2), armor_smithy (10), weapon_workshop (19), armor_workshop (20) (`assets_src/houses/houses.json:5,13,22,23`);
  `HouseType::orders` at `src/data/include/kr/data/house_types.hpp:115`. The iron smithy (1) is the extra case A house.
- `DeliveryFindBestDemand` (new target of an abandoned delivery) calls the same function with `aOfferCnt = 1`
  (`:1848,1873,1895`), so case A applies there whenever the house has <= 1 of the ware.

## 3. Our code

### Bid assembly today (the places the noise goes)

`src/sim/src/logistics_cost.hpp:84-90` (shared helper, 4 callers):
```
// L12's noise for a finished house, drawn from `key`; a site takes siteExtra instead.
[[nodiscard]] inline std::int32_t noiseOrSiteExtra(std::span<const data::HouseEconomy> economy,
        const BuildWares& build, const House& target, std::uint8_t ware, const core::RngKey& key) noexcept {
    return target.buildState == BuildState::Done ? core::RandomStream(key).below(kNoiseRange) * kTile
                                                 : siteExtra(economy, build, target, ware);
}
```
`logistics_cost.hpp:101-111` `struct Pair` (fields `source, target, targetUnit, ware, from, to, area, importance,
extra`); constants `:29-36` (`kExactBids 5`, `kStoreExtra 100000`, `kWareInExtra 2000`, `kNoiseRange 10`, `kTile 100`).
`pairExtra` `:47-63` = store `+1000` and `+20 x wareIn` (finished only). `siteExtra` `:68-82`. `chooseBest` `:144-164`
(fast cost of all, best 5 re-costed by `exact`, `bid.cost = *cost`).

The pass, `src/sim/src/logistics.cpp:167-179` (finished or site house demand; the pair is built at `:143-149`):
```
// L12: the noise of a finished house, a site's terms instead; the proportion noise
// Rnd(16 - 3 * 5) = Rnd(1) is always 0 and is skipped.
const core::RngKey key{.seed = m_seed, .domain = static_cast<std::uint16_t>(RngDomain::Logistics),
                       .salt = static_cast<std::uint16_t>(LogisticsSalt::Pass),
                       .subject = (sourceId.slot << 16) | targetId.slot, .nonce = m_tick};
pairs.push_back(pair);
pairs.back().extra = detail::noiseOrSiteExtra(m_houseEconomy, m_buildWares, target, ware, key) +
                     detail::pairExtra(m_houseTypes, m_houseEconomy, m_buildWares, storeSource, target, ware);
takenCounts.push_back(static_cast<std::uint16_t>(taken));
```
`remaining`/offer count at that point: `left[ware]` before `remaining -= taken` is `offeredWares(sourceId, ware)`
(`logistics.cpp:128,165`); the house's stock of the ware is `target.wareIn[inputSlot(economy, build, target, ware)]`
(`pairExtra` `:58-61`). A comment at `:167-168` already says the draw for distr 5 is skipped: the comment is the hook to edit.

The distance parts, which case A must drop for its pair (pair carries only `extra`; distance is added at bid time):
- carriers fewer than offers (`logistics.cpp:290-309`): fast `.cost = diagLength100(carrier.start, pair.from) +
  diagLength100(pair.from, pair.to) + pair.extra`; exact `*toOffer + *toDemand + pair.extra` (`toDemand = demandLeg(pair)`, `:50-52`).
- else rounds (`:324-337`): fast `.cost = diagLength100(pair.from, pair.to) + pair.extra`; exact `*toDemand + pair.extra`.
- carrier leg only: `:345-351`. The serf-to-offer leg stays for case A (Remake `TryCalcSerfBidValue` runs before the case, `:1505`).

Other users of the helper, all in `src/sim/src/delivery_target.cpp` (overlap with slice 8b):
- `:72-83` new target of an abandoned delivery (`LogisticsSalt::NewTarget`): `cost = diagLength100(from, door) + noise`
  (`noise = noiseOrSiteExtra(...)`, no `pairExtra` here); exact at `:105` (`exact` defined above `:55`).
- `:143-157` `findBetterTarget` (`BetterTarget`): `extra = noiseOrSiteExtra(...) + pairExtra(...)`; exact `:160-166` = route length + `candidate.extra`.
- `:185-194` `takeOrderFrom` `extraOf` (`Pass` salt with `subject = (houseId.slot << 16) | targetId.slot`, so it reproduces the pass), `:221-228` bid, `:231-237` exact.
- Builders and warriors do not use it (`logistics.cpp:206-213`, `delivery_target.cpp:93-103`): no distr there, untouched.

### RNG API and how sim code draws

`src/core/include/kr/core/random.hpp:46-52,62-69` (stateless, keyed; "the same key always replays the same numbers"):
```
struct RngKey { std::uint64_t seed; std::uint16_t domain; std::uint16_t salt; std::uint32_t subject; std::uint32_t nonce; }; // nonce: tick by default
class RandomStream { explicit RandomStream(const RngKey& key) noexcept;
                     std::uint32_t nextU32() noexcept; std::int32_t below(std::int32_t max) noexcept; // [0, max), max > 0
                     std::int32_t between(lo, hi) noexcept; };
```
`src/sim/include/kr/sim/rng_domain.hpp:54-61` `enum class LogisticsSalt : std::uint16_t { Pass = 0, BetterTarget = 1,
NewTarget = 2, IdleThought = 3, PassBuilder = 4, NewTargetUnit = 5 }`, domain `RngDomain::Logistics`, "values are
append-only (replays, saves)". Two `RandomStream(key)` built from the same key give the same first number, so a
second draw for the ratio noise must not reuse the stream the `Rnd(10)` came from: draw both from one stream (`s.below(10)`
then `s.below(16 - 3 * distr)`) or add a salt (6 `Distribution`, append-only). A salt costs one enum value and keeps
the existing `Rnd(10)` numbers unchanged for every house with distr 5; one stream with `Rnd(10)` first also keeps them.

### Current cap and R4 closing (slice 10, merged)

`world.cpp:811-837` `World::updateInputDemand`:
```
const std::int32_t totalCap = maxGold ? std::int32_t{*maxGold} : std::int32_t{distributionCap(house.owner, ware, house.type)};
const std::int32_t queued = house.openDemand[slot] + house.inTransitDemand[slot];
const std::int32_t change = std::min(queuedCap - queued, totalCap - (house.wareIn[slot] + queued));
// A negative change (a lowered distribution value, or wares added past the demand ...) cancels demand no delivery has taken yet first.
const std::int32_t open = house.openDemand[slot];
house.openDemand[slot] = static_cast<std::uint8_t>(change > 0 ? open + change : open - std::min(open, -change));
m_logisticsDirty = m_logisticsDirty || change > 0;
if (!maxGold && change < -open) { markClosing(house, ware, slot, -change - open); }
```
`world.cpp:839-852` `markClosing`: marks the newest deliveries (highest record slot) to this house and ware
`closing = true` and does `--house.inTransitDemand[slot]`, so a marked piece no longer counts against the cap (C2 of
slice10-map is resolved the faithful way); `Delivery::closing` is saved (`delivery.hpp:28,43-44`), `world.cpp:502-503` is
the consistency check, `:944-978` `closeDelivery`/`retargetDelivery` keep it. `distributionCap(hand, ware, type)`
(`world.cpp:1965-1981`, `world.hpp:165`) returns the table value for a listed pair, `kMaxDistribution` (5) otherwise
and is the function the noise needs: `distributionCap(target.owner, ware, target.type)` (it is a `World` const member,
so the call sits in `logistics.cpp`/`delivery_target.cpp`, not in the `detail` header, which has no `World`).
Command: `command.hpp:223-227` `SetWareDistribution{ware, house, value}` (row index, slot index, value; `ware` is a row,
not a ware id), `world.cpp:1213-1228` apply (gate, set, `updateInputDemand` for every house of the hand), decode check
`command_codec.cpp:141-147`. Table type (`src/data/include/kr/data/ware_distribution.hpp:16-40`): `kDistributionRows 4`,
`kDistributionSlots 4`, `kMaxDistribution 5`, `DistributionRow.id` = ware id, `DistributionSlot.houseType` + default;
state `m_distribution[hand][row][slot]` (`world.hpp:1290-1292`), reader `World::wareDistribution(hand, row, slot)` `world.cpp:1956-1963`.

## 4. Scenario vocabulary for 13a

State of the parser (nothing for distribution exists: grep of `src/data`, `src/game` for `Distribution` finds none in
scenario code).

Orders: enum `data/scenario_file.hpp:133-157` (last `SetRecruitAccept` `:156`); `ScenarioOrder` fields `:163-203` (reusable:
`target` house id `:180`, `fromWare` + `fromWareId` `:193,195`, `houseType` + `houseTypeId` `:171-173`, `count`, `slot`, `delta`);
parser names list and error text `src/data/src/scenario_file.cpp:435-445,465-475,515` ("setDeliveryMode, setHouseAccept,
setRecruitAccept"), parse bodies `:746-786` (pattern, from the latest):
```
case ScenarioOrderKind::SetHouseAccept: {
    ... !isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "ware", "accept", "all"}) ||
        !stringMember(body, "house", bodyPath, order.target) ||
        !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target, {IdKind::House}) ||
        !stringMember(body, "ware", bodyPath, order.fromWare) || ... 
```
Translation `src/game/src/scenario.cpp:661-668` (ware key to id at load, "unknown ware '...'" via `fail(source, indexed("orders", i, "..."), ...)`)
and the order to command `:929-942` (`idOf<sim::EntityId<sim::House>>(ids, order.target)`, skip when the house is missing).
`SetDeliveryMode` has the house-keyed shape (`scenario_file.cpp:746-758`, `scenario.cpp:925-928`). Parser test pattern
`tests/data/scenario_file_test.cpp:926-945`; README order table row `tests/data/scenarios/README.md:195-196`; players rows `:87-88`; houses fields `:89-98`.

Conditions that already observe R1-R4 without a new one: house `inputMin` / `inputMax` (stock in the input slot, `README.md:303`,
`ScenarioHouseExpect` `scenario_file.hpp:285-308`), `carrying` on a unit (`README.md:290`), and `outputMin/Max` of a store.
Stock is what the rules bound (stock plus en route <= distr; en route is not stock), so a long wait leaves
stock = distr (R3), and a lowering with serfs walking leaves stock above the new ratio (R4), exactly as
`market_demand_lowered.json` observes the market demand (pattern file: store with stock, two serfs, an order at tick 60,
`expect` rows at 60 and 2500, `tests/data/scenarios/market_demand_lowered.json:28-41`). No new condition is proposed; a
condition on `openDemand` would pin an Internal quantity.

## 5. Proposed scenarios for 13b (each expects numbers measured by running it once; none were run here)

1. `distribution_default_caps.json` (R1, R3): store with 20 coal, 20 iron, 20 timber, a weapon smithy (coal 3, iron 5)
   and an armor workshop (timber 2), road, two serfs, no workers. After ~2500 ticks `inputMin == inputMax`: coal 3, iron 5,
   timber 2. Also catches the 5 cap for an unlisted pair (siege workshop timber 5).
2. `distribution_set_raise_lower.json` (R2, R3, R4 steady): same houses; `setWareDistribution` coal / weapon_smithy 5 at tick 1
   (stock reaches 5), then 1 later: stock stays 5 (nothing thrown out, R4), then `inputMax` unchanged; plus value 6 at a tick
   (gate drop: the parser must allow 0..255 for `value`, so the world's gate is what is tested).
3. `distribution_lower_in_flight.json` (R4 closing, the case slice 10's C2 was about): coal 5 for weapon smithy, store with
   plenty, serfs walking at the lowering tick; order lowers to 1 at tick N; final stock equals the pieces already
   assigned (measured) and the late pieces never leave the store (`outputMax` of the store). Shape: copy of
   `market_demand_lowered.json`. This is the R4 test slice 10's notes marked missing.
4. `distribution_case_a_order.json` (R6 case A, observable as service order): iron smithy (or a store as source) offering
   exactly 2 iron, a weapon smithy 6 tiles and an armor smithy 20 tiles away, one serf; with distance the near house
   always wins the first piece (14 tiles > the 9 of the noise), with case A both bid `5 + Rnd(1) + Rnd(10)` tiles so the far
   one wins for some seeds. A fixed `seed` is chosen so the far house gets the first piece; the first delivery's target
   is read by `inputMin` of the armor smithy at the arrival tick. Fragile to any RNG change; comment the seed.
5. `distribution_ratio_noise_order.json` (R5, optional, only if 4 passes cleanly): two houses of one type at equal
   distance with distr 0 vs 5 for coal (hand-picked seed), served by noise order. Skip when a seed cannot be found
   quickly; the noise range itself is a unit test (spec test plan `:190-192`), not a scenario.

Scenario 6 (site timber for the armor workshop, R7) needs a builder run and long ticks; leave it to the unit test
unless the owner asks.

Vocabulary for 13a (sized 60 lines): order `setWareDistribution` `{ "ware": "<ware key>", "house": "<house type key>", "value": 0..255 }`,
no instance id (the table is per hand and per house TYPE; the order's `hand` picks the hand). Translation resolves the
ware key to the row (row whose `DistributionRow.id` is the ware id) and the house type key to the slot (`DistributionSlot.houseType`),
an unlisted pair is a translation error ("no distribution for ..."), like "unknown ware". A starting value in `players[]`
is not needed: the table defaults already give R3 distr 3 and 2, and an order at tick 1 sets the rest; adding a
`players[].distribution` would need a World setter outside the command path (none exists).

## 6. Decisions for the implementer

1. Slice split. Recommend 12a: `logistics_cost.hpp` (helper takes `distr` and the case A flag/base; `Pair` gains
   `bool noDistance`) and `logistics.cpp` pass (`:167-179`, the four bid lambdas `:290-309,:324-337` drop `diagLength100(pair.from, pair.to)` or `demandLeg` when set);
   12b: the three `delivery_target.cpp` sites (mechanical, after 8b merges). The spec file list (`logistics_cost.hpp`, `logistics.cpp`) omits `delivery_target.cpp`;
   if 12 stays one slice it must wait for 8b.
2. Helper shape: `noiseOrSiteExtra(economy, build, target, ware, key, distr)` adding `below(16 - 3 * distr) * kTile` when
   `distr < 5` (site or finished), after `Rnd(10)` from the same stream or a new `LogisticsSalt::Distribution = 6`. Recommend a new salt:
   existing pairs with distr 5 draw nothing new, and the `Rnd(10)` numbers of existing scenarios stay.
3. `distr` for the call: `distributionCap(target.owner, ware, target.type)` where `ware` is the ware of the bid; for a site this is the final
   type (`House::type` of a site is its final type, as `siteExtra` reads `economy[site.type].cost`), which gives R7 with no special code.
4. Case A condition (ours): `target.buildState == Done && (houseTypes.types[target.type].orders || target.type == ironSmithyId) && offered <= 2 && target.wareIn[slot] <= 1`
   where `offered = offeredWares(sourceId, ware)` and the iron smithy is found by key `"iron_smithy"`, not by id 1. Base (tile units x100):
   `(5 + (5 - distr) * 4) * kTile + below(16 - 3 * distr) * kTile` replaces `diagLength100(pair.from, pair.to)`; `Rnd(10)`, `pairExtra`
   still added. Exact phase keeps the distance-free value (Remake `:1521`): the pair flag makes `demandLeg` skipped, no route check.
5. Existing tick-exact scenarios and tests that include iron smithy, weapon/armor smithy, armor/weapon workshops, mill, stables, swine farm
   or metallurgist demands will change service order (defaults 3, 4, 2 are below 5); every such expectation needs a re-measure, not a weakening.
   Run the quick suite first and list the scenarios that move.
6. `Pair.extra` and the exact lambdas both add `pair.extra`; with the flag the lambda returns `*toOffer + pair.extra` (carrier branch) or `pair.extra` alone
   (rounds branch). `bid.key`s and tie breaks stay.
7. 13a: no condition; one order kind `SetWareDistribution` appended to the enum, field `value` (uint8) added to `ScenarioOrder`, parse range 0..255 so a gate drop is expressible
   (the world drops `> 5`); README row (Polish) after `:196`; parser test beside `:926-945`.
8. Save version: slice 12 adds no state, so no bump.

## 7. Overlap with slice 8b (TakeOut)

- `delivery_target.cpp`: slice 12b's three sites (`:72-78`, `:143-151`, `:185-194`) are in the file 8b is editing. Take 12b after 8b merges, or
  have 8b land first and rebase; they do not touch the same lines unless 8b rewrites the bid blocks (it extends the `open`/`round` checks at `:62-70`, `:136-141`, `:215-218`).
- `logistics.cpp`: 8b edits its pairing filters (`:132-142`); 12a's edits are at `:167-179` and in the bid lambdas (`:290-337`), same function, different lines; expect a trivial rebase.
- `world.cpp`, `deliver.cpp`: 12 does not touch them. 13a touches none of the four files; `src/game/src/scenario.cpp`, `src/data/src/scenario_file.cpp` are free.

## Missing or unverified

- Nothing was built or run: no scenario number (stock, tick, seed) above is measured; "far house wins for some seeds" is an inference from Remake's formula, the seed search belongs to the implementer.
- `TryCalculateBid` `+20` per ware in the house (`KM_HandLogistics.pas:1594-1650`) was not read here; the spec/LC row 3 say it is added after case A and `pairExtra` already does it.
- Whether `House::type` for a site is the final type everywhere `noiseOrSiteExtra` runs (`siteExtra` reads `economy[site.type]`, so yes there); not re-checked in `delivery_target.cpp`.
- Whether `ScenarioOrder` parsing of `hand` for a new hand order kind needs a list edit at `scenario_file.cpp:435-445,465-475` (two name lists seen by grep, only line numbers read).
- No `HouseType` accessor for "orders" was opened beyond `house_types.hpp:115`; in the sim the flag lives on `m_houseTypes.types[type]` (`isStore(m_houseTypes, house)` uses the same table).
