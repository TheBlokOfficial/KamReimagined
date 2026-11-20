# Houses: special-case census (sim, game, ui, render, data)

Method: Grep counts and excerpts, 2026-11-20, main at deab57b. Counts are matches of the capability test (a data field or helper), not hand-audited, so +-10%.

## 1. What houses.json already describes vs what is in C++

**In data** (`assets_src/houses/houses.json`, parser `src/data/src/house_types.cpp`, schema comment `src/data/include/kr/data/house_types.hpp:20-57`): id, key, scriptId, guiIcon, 4x4 plan (footprint and entrance), build cost (from houses.dat, or `cost` for the marketplace), inputs, outputs, worker, workerPost, orders, outputSumLimit, market, inputToggle, accepts (any/arms), overrides, maxBuilders, releasedBy (build tree), trains+trainPhases, equips, inn rules (slots, mealTicks, meals, eaterFacing), maxGold, mine kind. Separate files: `work_plans.json` (consumes/produces/timing, fieldWork kinds chop/plant/stone/fish/cornCut/cornSow/wine), `build_menu.json`, `ware_distribution.json`, houses.dat (art, cost, hit points).

**Not in data, in C++** (the genuine leftovers):
- `logistics_cost.hpp:145-153` finds the iron smithy by `key == "iron_smithy"`, used in `sharesScarceOffer` (:131) to give it the `orders` bidding rule. A missing flag.
- `render/src/world_sprite_layer.cpp:287` `key == "swine_farm" ? 0 : "stables" ? 1 : 2` picks the beast animation set (the data has `beasts` in HouseEconomy, but not which anim set).
- `game/src/game_input.cpp:34-47` `kStatsPlan`: the statistics page rows as 13 hand-written house-key groups, 11 of them shortage-checked. Every new house must be added here by hand.
- `sim/src/world.cpp:410-412` resolves ware keys `timber`/`stone` as the build wares (global, not per house; fine).
- Fixed arrays sized for the maximum: kSchoolQueueSlots 6, kMaxInnEaterSlots 6, 5 beast slots, kMaxLockableHouseTypes 32 (`house.hpp:27`, `house_types.hpp:89`). A 33rd type is never buildable.
- Per-house UI layout and panel pages (section 3).

Key finding: the sim does not branch on house names or ids. It branches on data-derived capability tests (`trains`, `equips`, `inn`, `market`, `accepts`, `maxGold`, `orders`, `economy.beasts`, `fieldWork`). Only 3 string sites remain (above). That part is already close to the thesis.

## 2. Census

Capability sites (match counts across `src/`; "sim" excludes data parsers and scenario plumbing).

| Capability (houses) | sim sites | game/ui/render sites | Main places | Verdict |
|---|---|---|---|---|
| Store (`accepts==Any`, `isStore`/`isStockTarget`) | ~15 | 2 | delivery_target.cpp (4), logistics.cpp (2), world.cpp (~8), `ware_slot.hpp:49-80` | unique (store is a pool, not a recipe), but scattered across logistics instead of one role |
| Barracks (`equips`, `isBarracks`, `Arms`) | ~26 | 3 | world.cpp (~15), barracks.cpp (5), deliver.cpp, citizen_home.cpp:175, logistics_cost.hpp:53 | unique; world.cpp holds half of it |
| Market (`market`, `isMarket`) | ~22 | 4 | world.cpp (~9), deliver.cpp (~7), market.cpp, `world.cpp:562-610` | unique; leaks into the generic delivery path (`deliver.cpp:103-129,215,267,339`) |
| Inn (`inn`) | ~21 | 2 | inn.cpp (19, isolated file), deliver.cpp:375 | unique, best isolated |
| School (`trains`) | ~10 | 2 | school.cpp (4), citizen_home.cpp:175, house_work.cpp:1111, world.cpp:383 | unique, mostly isolated |
| Town hall (`maxGold`) | 3 | 0 | deliver.cpp:226-231, world.cpp:921 | small; could be a generic "input cap" |
| Woodcutter (fieldWork Chop+Plant, mode) | ~8 | 6 | house_work.cpp:408-418,682-730 | unique mechanic; detected by data kinds, good |
| Beast houses (`economy.beasts`) | 3 | 1 string | house_work.cpp:889, world.cpp:176,907, render :287 | unique |
| Mines (`mine`) | 1 | 0 | build_query.cpp:145-146 | data, only the site test |
| Iron smithy (key string) | 2 | 0 | logistics_cost.hpp:131,148 | should be a data flag |
| Armor workshop (`inputToggle`) | 1 | 1 | ware_slot.hpp:75 | data flag, fine |
| Sawmill, bakery, butcher, etc. | 0 | 0 (only `kStatsPlan`) | none | no code |

By reason, about 120 sites: roughly 85 are real mechanics of store/barracks/market/inn/school/woodcutter/beasts; about 25 are those mechanics leaking into generic paths (delivery, logistics, world validation, citizen_home) where a role hook would do; about 10 are boilerplate or data-shaped (iron smithy key, beast anim set, kStatsPlan, mine, maxGold).

## 3. The House struct and how a mechanic gets in

`house.hpp:98-201`: about 45 fields. Generic: type, owner, x, y, damage, wareIn/Out, reservedOut, reservedIn, openDemand, inTransitDemand, worker, workState, workAnimStart, unstaffedTicks, exhausted, buildState, progress, entranceHadRoad, repair, closedForWorker, deliveryMode/pendingMode/modeAt (about 20). Orders (`order`, `lastOrderProduced`, `orderCompletedShown`) are one flag-gated shared mechanism (about 3).

Per-type, carried by every House (about 22 fields, ~2 KB each house since `stock`, `reserved`, `marketOut`, `marketOutReserved`, `notAccept`, `notTakeOut` are 28-wide arrays):
- School: `schoolQueue[6]`, `trainingStart` (:149-151)
- Barracks: `recruits` vector, `rallyPoint`, `notAcceptRecruit` (:155-158,190)
- Inn: `eaters[6]` (:162)
- Market: `marketFrom/To/Amount/Out/OutReserved/InFlight` (:167-174)
- Store/barracks/armor: `stock`, `reserved`, `notAccept`, `notTakeOut` (:114-117,184-187)
- Beasts: `beastAge[5]` (:145)
- Woodcutter: `woodcutterMode` (:200)

Adding a mechanic touches, each by hand: the field and its `visit` lines (`house.hpp:206-301`, with `ar.check`), `World` load validation (`world.cpp:142-176`, a per-capability check list), a Command struct and codec (`command.hpp`, `command_codec.cpp`), scenario JSON keys in three places (`scenario_file.cpp` has 32 house-type matches, `scenario.cpp`, `scenario_expect.cpp`), a `...Page` struct in `ui/include/kr/ui/house_panel.hpp:46-163` as one `std::optional<XPage>` per mechanic, the model builder `game/src/house_panel.cpp:239-445` (a flat if-chain per capability), the widgets in `ui/src/house_panel.cpp`, and the click handling in `game_input.cpp`. The woodcutter mode alone shows 64 matches across 14 files.

## 4. Verdict

**Plain production house (sawmill-like), today.** Data only, plus 5 touches and no engine edits:
1. a `houses.json` line (id, plan, inputs/outputs, worker, releasedBy);
2. a `work_plans.json` plan;
3. a `build_menu.json` entry;
4. a `ware_distribution.json` slot if it has inputs;
5. `game_input.cpp:34` `kStatsPlan` if it should show in the statistics (the one C++ edit);
6. art and text come from houses.dat and the script-id text table.
New units (a worker not in units.json) are a separate data change. So the thesis is half right: the plain case is nearly data-only, and the "from scratch" feeling comes from houses that carry a mechanic, plus from the lack of any registry of what a mechanic must touch (section 3: 8 places per mechanic). Not verified here: whether recent houses (e.g. the beast houses, armor workshop) were new-from-scratch because of the missing hooks; git history is another slice.

**Weak spots that make a plain house not plain:**
- `sharesScarceOffer` keyed to a name (iron smithy) instead of a data flag.
- `House` is one fat struct: unique state lives on every house and in one save format, so each mechanic edits the shared `visit`, `operator==` and `World` validation.
- Panel model `HousePanelModel` is a bag of optionals plus an if-chain; a new unique panel means a new page struct, a builder branch and widget code.
- Generic delivery code (`deliver.cpp`, `world.cpp:550-620,1000-1110`) knows the market and barracks by name, ~25 sites.

**Target shape (proposal, not decided).**
- Roles as data: `"roles": ["producer", "store", "market", "school", "barracks", "inn", "fields"]` plus per-role parameters, replacing the loose optionals in `HouseTypeDefinition`. A plain house has `producer` only.
- One state per role, held outside `House`: `House` keeps the generic ~20 fields; per-role state sits in side tables keyed by house id (`SchoolState`, `InnState`, `MarketState`, `BarracksState`), each with its own `visit`, validation and hash. A house without the role allocates nothing.
- Role interface (small, static dispatch, no virtual hot path): `acceptsWare`, `offersWare`, `onDeliver`, `tick`, `validate`, `visit`, plus `panel(model)` and `commands`. Generic delivery asks the role instead of calling `isMarket`/`isBarracks`.
- Generic panel: the model lists role pages generically (`vector<PagePayload>`), `kStatsPlan` becomes a `statsGroup` data field, `beastAnimSet` and `scarceOffer` become data fields.
- Scenario keys per role, registered from the role module.

**Cost and risk.** First, cheap and safe (a day or two): the three data flags (`scarceOffer`, `statsGroup`, `beastAnimSet`), moving `kStatsPlan` to data; removes all string keys. Second, medium: side tables for the five roles, which changes the save format (needs a version bump and a migration or a rejection of old saves) and touches the hash, so replay and save tests must be regenerated; the main risk is the logistics pairing, which reads store/market/barracks state in hot paths with exact Remake-faithful ordering (`logistics.cpp`, `delivery_target.cpp`), so the move needs the scenario suite as a guard. Third, large: generic panel pipeline across ui and game. Recommended order: flags, then Inn and School (already near-isolated: `inn.cpp`, `school.cpp`) as the pilot roles, then Market and Barracks (the leaky ones).
