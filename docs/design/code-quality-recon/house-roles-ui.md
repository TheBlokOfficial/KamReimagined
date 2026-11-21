# House mechanics: how they reach the player (UI, input, commands, scenarios)

Pinned to main e6ca736 (2026-11-21). Read-only mapping for code-quality step 6; sim internals are out of scope. Paths are
under `src/`; `UI` = `ui/src/house_panel.cpp`, `HDR` = `ui/include/kr/ui/house_panel.hpp`, `GB` = `game/src/house_panel.cpp`
(`housePanelModel`, 188-461), `GI` = `game/src/game_input.cpp` (house clicks, 273-476).

## 1. Panel model

One flat `HousePanelModel` (HDR 140-174) with one `std::optional<...Page>` per mechanic plus shared fields. `HousePanel`
(HDR 210-324) is one class holding control ids of every page at once (about 100 ids, HDR 233-323); the ctor (UI 176-358)
builds all pages hidden, `apply` (UI 364-677) shows/hides each by `has_value() && !confirm && !site`, `actionOf` (UI 679-767)
maps a clicked id to `HousePanelAction{HouseAction, slot}`. Layout constants per page are in an anonymous namespace
(UI 12-170). The builder `housePanelModel` is one function with an if-chain, early `return model` for market, store, barracks.

| Mechanic | Model fields (HDR) | Sim state read (GB) | Builder GB | Widgets UI (build / apply) |
|---|---|---|---|---|
| Common (name, owner, health, logo) | `name teamColor ownerName health healthCaption logoIcon` (140-146) | `House::type/owner/damage`, `houseMaxHealth`, `world.houseHealth` | 198-207 | ctor 176-196 / 364-396 |
| Site | `SitePage{label,wood,stone}` (46-50) | `buildState`, `siteDelivered(...)`, `houseEconomy()[t].cost` | 208-229 | 57-67 / 429-431 |
| Repair | `optional<bool> repair` | `House::repair` | 230-231 | 398-403 |
| Delivery mode | `optional<uint8_t> delivery` | `House::pendingMode`, `HouseTypeDef::acceptsWares()` | 232-234 | 404-408 |
| Exhausted text | `exhaustedText` | `House::exhausted` -> `exhaustedTextId` (hard switch of 7 reasons, GB 26-46) | 236-238 | 633-645 |
| Worker / closed / hungry | `workerIcon hasWorker hungryIcon closedForWorker workerHint` | `plan.worker`, `House::worker`, `Unit::condition` vs `rules.hungryBelow`, inn type found by `type.inn` (GB 279), `closedForWorker` | 272-296 | 76-79, 578-593 |
| Woodcutter | `WoodcutterPage{mode}` (135-137) | `House::woodcutterMode`; applicability = `plan.fieldWork` has Chop and Plant (GB 264-270) | 263-271 | 80-89, 197-210 / 409-428 |
| Barracks | `BarracksPage{wares[11],recruit*,unitName,scrolls,canPrevious/Next/Equip}` (87-114) | `stock`, `notAccept`, `notTakeOut`, `recruits`, `notAcceptRecruit`, `unitChoice(hand,Barracks)`, `UnitTypeDef::equip`, `HouseTypeDef::equips` | 297-365 | 127-144, 232-268 / 475-522 |
| School | `SchoolPage{unitName,scrolls,can*,traineeIcon,progress,waiting[5]}` (75-85) | `schoolQueue`, `sim::trainingPhase`, `trainPhases`, `unitChoice(hand,School)`, `HouseTypeDef::trains` | 366-410 | 98-125, 211-231 / 433-474 |
| Market | `MarketPage{cells[28],from/to,icons,counters,ratios,amounts,locked,canAmount}` (118-132) | `stock + marketOut`, `marketFrom/To/Amount`, `world.marketRatios()`; keyed on `HouseTypeDef::market` | 137-173 (helper), 239-242 | 146-168, 312-357 / 523-575 |
| Store | `vector<StoreCell> store` (33-39) | `stock`, `notAccept`, `notTakeOut`; keyed on `accepts == Any` | 243-257 | 45-56 / 660-677 |
| Inputs ("Needs") + toggle | `lines[]` of `HouseLine{ware,refused}` | `plan.inputs`, `wareIn` (minus trainee gold, GB 414-417), `inputToggle` (armor workshop) | 411-421, `addWareLines` 66-80 | 769-830 (`buildLine/applyLine`) / 595-600 |
| Outputs / orders / costs | `orders[4]`, `orderLine`, `costsCaption`, `costs[4]` | `plan.outputs`, `wareOut`, `order[]`, `plan.recipes`, `HouseTypeDef::orders` | 422-459 | 289-301 / 608-657 |
| Inn | no page; only the hungry icon swaps in via the worker row | `type.inn.has_value()` | 279-283 | (worker button) |
| Beasts (swine_farm, stables) | none in the panel | none | none | none |

Findings: the type predicates are already data (`acceptsWares()`, `market`, `accepts`, `equips`, `trains`, `orders`,
`inputToggle`, `fieldWork`), not keys; the woodcutter test is derived from `fieldWork` kinds. A page is picked in
priority order, not by a table: market > store > (site) > barracks (returns) > school (falls through to lines) > inputs/outputs.
Exclusions are hard-coded: barracks has no close button (`accepts != Arms`, GB 287), page only for `owner == localHand`.
Only `localHand` pages carry controls; foreign houses get a read-only model.

## 2. Input path

`PanelUi` (`game/src/panel_ui.cpp:130, 173`) calls `m_house.apply` and `m_house.actionOf`, collects `HouseClick{action, slot,
button, shift, ctrl, alt}` (`game/include/kr/game/panel_ui.hpp:30,53`). `GI` 273-476 is one `for` over clicks with an if per
`HouseAction`; each `continue`s. It guards `house != nullptr && owner == localHand` (274-277). State kept in GameInput:
`m_house`, `m_confirmDemolish`, `m_schoolChoice`, `m_barracksChoice` (`game_input.hpp:205-211`; optimistic choice until the sim
catches up, GI 512-530). Model is built at GI 521 (`housePanelModel(..., m_schoolChoice, m_barracksChoice)`, so UI-local state is
a parameter of the builder).

| Mechanic | HouseAction(s) | GI lines | Command(s) | Click semantics |
|---|---|---|---|---|
| Repair | ToggleRepair | 278-281 | `SetRepair{house, !repair}` | |
| Closed for worker | ToggleClosed | 282-285 | `SetClosedForWorker{house}` | toggle in sim |
| Delivery | CycleDelivery | 286-294 | `SetDeliveryMode{house, next}` | (mode+1 or +2) % 3 by mouse button |
| Woodcutter | CycleWoodcutter / WoodcutterMode(slot) | 295-310 | `SetWoodcutterMode{house, mode}` | cycle mod 3, or direct slot (`<= PlantOnly`) |
| Orders | OrderMinus/Plus(slot) | 311-315 | `SetWareOrder{house, slot, orderDelta}` | `orderDelta` 64-72: 1 / 10 (RMB, Alt) x100 (Shift), sign by action |
| Market | MarketMinus/Plus; MarketWare(slot) | 316-326 | `SetMarketAmount{house,delta}`; `SetMarketWares{house, side=RMB?To:From, ware}` | orderDelta shared with orders |
| Store | StoreWare(slot) | 327-344 | `SetHouseAccept{..,accept=notAccept[w],all=shift}` (LMB), `SetHouseTakeOut{..,allow=notTakeOut[w],all}` (RMB) | absolute value read from `house->` |
| Barracks arms | BarracksWare(slot) | 345-361 | same two commands, copy of store branch | |
| Armor input row | InputWare(slot) | 362-372 | `SetHouseAccept{all=false}` | LMB only |
| Recruit | BarracksRecruit | 373-381 | `SetBarracksRecruitAccept{house, accept=notAcceptRecruit}` | |
| School queue slot | SchoolSlot(slot) | 382-399 | `SchoolRemove{slot, andFollowing}` / `SchoolMove{slot,to}` | RMB/Alt, Shift/Ctrl modifiers (`fillsQueue` 52) |
| School chooser/train | SchoolPrevious/Next/Train | 400-434 | `SetUnitChoice{School,type}` / `SchoolEnqueue{house,type,count,moveTo}` | list walk repeated in barracks |
| Barracks chooser/equip | BarracksPrevious/Next/Equip | 435-467 | `SetUnitChoice{Barracks,type}` / `EquipWarriors{house,type,`equipCount`}` | 56-61 `equipCount`; near-copy of school |
| Demolish | ConfirmDemolish/CancelDemolish | 468-475 | `DemolishHouse{house}`; both return to Build tab | not a mechanic |

Other lists: `kStatsPlan` (GI 30-47) = 13 rows of `{houses[4], units[2]}` string keys, `kStatsShortageRows`=11, resolved by key via
`houseOf/unitOf` in `showStats` (560-609); unit icon base 141 duplicated in GI 49 and GB 48. Other key lookups: render
`world_sprite_layer.cpp:287` `type.key == "swine_farm" ? 0 : "stables" ? 1 : 2` (beast house index; beast stages
`houseDat.beasts[data::houseDatBeastIndex(beastHouse, slot, stage)]` at 316-322, bound to `House::beastAge`; the
"Work drawn last" rule at 288/309). No other `"school"`/`"inn"`/`"market..."` key literals in game/ui/render/app (grepped).
UI text ids (hints 147-152, 364-367, 603-604, 616-617, 1028 etc.) and GUI sprite ids (310, 51, 666, 35, 36, 42, 41) are
literals in UI 12-170 and GB 14-50.

## 3. Commands, codec, scenario

`sim/include/kr/sim/command.hpp`: one struct per mechanic, one variant `Command` (252-259), appended only (codec index). Codec
`sim/src/command_codec.cpp` `visitCommand` (30-163): one `else if constexpr` branch per struct (also saves/replays) with
`ar.check` bounds; final `static_assert` forces a branch for a new struct. `World::apply(hand, const X&)` overloads
(`world.hpp`, `world_commands.cpp`, e.g. woodcutter 117-135).

| Mechanic | Structs (command.hpp) | Codec lines | Scenario order kinds / keys |
|---|---|---|---|
| Repair/Demolish | SetRepair 104, DemolishHouse 111 | 80-84 | `Repair`, `Demolish` (orders.cpp 170-183) |
| Orders | SetWareOrder 118 | 85-88 | (no kind seen in orders.cpp list; wares via expect keys) |
| School | SchoolEnqueue 126, Remove 134, Move 141, SetUnitChoice 156 (shared) | 89-108 | SchoolEnqueue/Remove/Move (184-200) |
| Barracks | EquipWarriors 163, SetBarracksRecruitAccept 216, SetRallyPoint 171 | 109-116, 138-140 | EquipWarriors, SetRecruitAccept, RallyPoint (201-251) |
| Market | SetMarketWares 187, SetMarketAmount 194 (+MarketSide enum) | 119-127 | SetMarketWares, SetMarketAmount; house keys `market`, `marketIn`, `marketOut` |
| Store/accept | SetHouseAccept 208, SetHouseTakeOut 236 | 132-137, 150-155 | SetHouseAccept, SetHouseTakeOut; house keys `refuse`, `noTakeOut` |
| Delivery/closed | SetDeliveryMode 200, SetClosedForWorker 230 | 128-131, 148-149 | SetDeliveryMode, SetClosedForWorker; house keys `deliveryMode`, `pendingMode`, `closedForWorker` |
| Distribution | SetWareDistribution 223 | 141-147 | SetWareDistribution (panel elsewhere, not a house page) |
| Woodcutter | SetWoodcutterMode 245, `WoodcutterMode` enum | 156-159 | SetWoodcutterMode |

Scenario vocabulary is ~504 mechanic-word hits in `content/src`: `scenario_file.cpp` (198: order-name list 459/493/536,
order parsing 779ff, house keys 1142-1143/1204-1215/1301-1313/1529-1533/1660-1694), `scenario_orders.cpp` (134: `ScenarioOrderKind`
-> `sim::Command`, 103-270, plus pre-resolution 27-100), `scenario_expect.cpp` (50: per-key checks, e.g. woodcutter 376-380,
498-504; market 468), `scenario_setup.cpp` (42, market setup 26-37), `scenario_run.cpp` 15, `scenario_resolve.cpp` 10 (market
162), `scenario_build.cpp` 5. Mirror enum `ScenarioWoodcutterMode` is `static_assert`ed equal to `sim::WoodcutterMode` in two
places (expect 376, orders 264) and has its own name array twice (file.cpp 1230, expect 380).

## 4. What adding a house mechanic touches today (woodcutter mode)

| # | File | Edit |
|---|---|---|
| 1 | `sim/include/kr/sim/house.hpp` (198-200, 300-301) | state field, enum, save/load with check |
| 2 | `sim/include/kr/sim/command.hpp` 245-259 | struct + variant alternative (appended) |
| 3 | `sim/src/command_codec.cpp` 156-159 | encode branch with bounds |
| 4 | `sim/include/kr/sim/world.hpp` 674, `sim/src/world_commands.cpp` 117-135 | `apply` overload (validation, effect) |
| 5 | sim behaviour (`house_work.cpp`, 10 hits) | consume the state |
| 6 | `game/src/house_panel.cpp` 263-271 | applicability test + page fill |
| 7 | `ui/include/kr/ui/house_panel.hpp` | `...Page` struct + optional in model, 2 `HouseAction` values, ControlIds in class |
| 8 | `ui/src/house_panel.cpp` | constants (80-89), ctor widgets (197-210), `apply` block (409-428), `actionOf` (690-695) |
| 9 | `game/src/game_input.cpp` 295-310 | click handlers -> command |
| 10 | `content/include/kr/content/scenario_file.hpp` | order kind, house key field, mirror enum |
| 11 | `content/src/scenario_file.cpp` | order names (459, 493, 536 message), order parse (779), house keys in 3 allow-lists + parse (1142-1143, 1204-1215, 1301-1313, 1533), enum name array 1230 |
| 12 | `content/src/scenario_orders.cpp` 259-268 | order -> command |
| 13 | `content/src/scenario_expect.cpp` 376-380, 498-504 | expectation key |
| 14 | tests: `tests/sim/command_codec_test.cpp` (7), `tests/sim/world_save_test.cpp`, `tests/content/scenario_file_test.cpp` (6), `tests/data/scenarios/woodcutter_*.json` | |
| 15 | `docs/architecture` ADR text, `tests/data/scenarios/README.md` | vocabulary notes |
| 16 | render, only if a visual changes (here `unit_sprites.cpp:265` unrelated) | |

About 14 source files across 5 modules for one enum-valued setting; the market adds the same plus its two widget grids, a
`MarketSide` enum, and scenario setup/resolve (`marketIn/Out`).

## Shape facts for a generic design

- Every panel mechanic is a trio: model struct (game builds) + widget set (ui builds all at start, shows by flag) + a
  `HouseAction` branch (game maps to a command). Nothing connects the three except naming.
- Commands are tiny absolute-value structs; the click handler reads the *current* sim field to compute the value
  (`!house->repair`, `notAccept[w]`, `(mode+step)%3`); two mechanics (store/barracks) are identical copy-paste branches.
- Cycle-by-button (delivery, woodcutter) repeats the `(mode + (RMB?2:1)) % 3` code three times (delivery 289-291, woodcutter 297-299).
- School/barracks choosers are near-duplicates (GB 297-410, GI 400-467, UI 211-268): list from a house type key list, shown
  index with optimistic local override, `SetUnitChoice` per hand not per house.
- Page applicability is partly data (`market`, `accepts`, `orders`, `inputToggle`, `equips`, `trains`) and partly hard
  code (woodcutter from `fieldWork`, hungry icon from `inn`, barracks exclusion from `Arms`, beast index from two literal keys).
- Layout, text ids and sprite ids are constants in `ui`/`game` code, not data (breaks the "game data in data files" rule).
- The model reaches `ui` with final strings (`ui` resolves no texts), so a generic page needs the builder to own text lookup.
