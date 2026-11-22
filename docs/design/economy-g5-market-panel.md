# Design note: economy G5, market, distribution, statistics and the full house panel

Status: draft, input to the G5 ADR.

Review: [reviews/economy-g5-market-panel.md](../archive/reviews/economy-g5-market-panel.md); all findings are applied, with the
orchestrator decisions on R5 and R6, the market ratio table, D6, the slice list and ST8.

Stage G5 of phase 3 ([roadmap](../roadmap.md)): the economy gets its trade and its tuning. This note is the behaviour
spec of the market, the ware distribution ratios, the in-game statistics page and the rest of the house panel
(delivery mode, closed for worker, worker states, woodcutter mode), with the UI pages they need. It extends the G1 to G4
models ([ADR-0015](../decisions/0015-economy-g1.md), [ADR-0018](../decisions/0018-economy-g2.md),
[ADR-0019](../decisions/0019-economy-g3.md), [economy-g4-people.md](economy-g4-people.md)).

**Sources.** Research in `docs/research/kam-remake/`: [market](../research/kam-remake/economy-g5-market.md) (MK),
[distribution](../research/kam-remake/economy-g5-distribution.md) (DS), [stats](../research/kam-remake/economy-g5-stats.md)
(ST), [house panel](../research/kam-remake/economy-g5-house-panel.md) (HP, with its "Gaps closed"),
[logistics cost](../research/kam-remake/economy-logistics-cost.md) (LC),
[construction and repair](../research/kam-remake/economy-construction-house.md) §3 (CH3). Behaviour reference is Remake
r16397; the changelog after it touches none of these areas (MK, ST, HP headers). The ratios page is in (the original had
it). TakeOut and the woodcutter mode wait for the owner (§9 question 9). Tick = 100 ms. Type: Observable or Internal. Remake numbers are the spec.

**Hand-over rule.** As in G4: every change visible on two things happens on one tick, the effect tick; no step adds a
stand tick; a check that can start something runs in the same tick as the change that enables it. The deviation
[#38](deviations.md) (no tick per task step) applies to every new task here.

**Tick order.** Verified in `World::tick` (`world.cpp:1794-1826`): regeneration, trees and fields, groups, units, houses,
schools, projectiles, then the commands of the tick, then the sweep. Commands therefore apply after the units and houses
of tick c and are first seen by them at c+1, exactly Remake's order (HP "Gaps closed"). The panel still shows a
command's value at once (the UI keeps the clicked value until the sim value applies, as in G4 §4).

## 1. What exists and what G5 adds

Exists today (greps over `src/`): `SetRepair` and `DemolishHouse` commands with codec, gate and scenario orders
(`command.hpp:101-112`, `world.cpp:1066` and `1098`), the repair flag on `House` and the repair builder job (`build_hit.cpp`,
`build_assign.cpp`), the repair button and the demolish confirmation page in the house panel (`HousePanelModel::repair`,
`confirmDemolish`, `HouseAction::ConfirmDemolish`), a construction-site page (`SitePage`), the store page, the school and
barracks pages, `SetWareOrder`, `SetUnitChoice`, a four-tab side panel with the Build tab (`panel_ui.hpp`). The market is
only a house type in `house_dat` and `house_types.hpp`; there is no trade state, no market ware stock, no price data.
Logistics bids carry noise only for finished houses (`Rnd(10)`, `logistics_cost.hpp:84-89`); a site bid has none and the
comment there records that. No delivery mode, closed-for-worker flag, woodcutter mode, ware distribution, statistics
counter or unit dismissal exists (no matches). Not in G5 for lack of a game feature: unit dismissal (§4 ST3).

G5 adds the market (§2), the distribution table, its noise and the ratios page (§3), the statistics counters and page
(§4), and the rest of the house panel with its sim flags (§5). The repair button, the demolish page and the
under-construction page are checked against HP §2 and §3 and fixed where they differ (§5 P7, P8); they are not rebuilt.

## 2. Market

| # | Element | Design | Type |
|---|---|---|---|
| M1 | Prices | Not stored in the game data. Remake's price is computed (`1/rate` with `rate` = production count per 120 min, a multiplier, fixed additions and derived-ware terms, `economy-wares.md` §2, `W:287-314`), so the offline tool of M2 holds that definition and the game never sees a price. 28 wares, all tradeable (no mission locks yet) | Observable |
| M2 | Ratios | The 28 × 28 `RatioFrom` / `RatioTo` table is generated offline by a tool in `tools/` that reproduces Remake's formula with float32 (`Single`) semantics: `costFrom = price(from)`, `costTo = price(to) × 2.2` (`MARKET_TRADEOFF_FACTOR`), `RatioFrom = Round(costTo / min)`, `RatioTo = Round(costFrom / min)` with `min = Min(costFrom, costTo)`; one of them is always 1 (MK §1.1). The tool applies the M3 override and writes the table as a committed data file (u8 per entry). The sim and the loader only read integers; no price or rounding exists at run time. No pair chosen: 1 and 1 | Observable |
| M3 | Special case | Trunk to Gold ore: `RatioFrom` is 3 (MK §1.1, `M:143`), `RatioTo` by the formula. The override is in the tool, so it ends up in the data file, not in game code. The other changelog ratios (Timber 3, Stone 8, Pig and Skin 1, Shield 2 to Gold ore) equal the formula and need no entry | Observable |
| M4 | Float risk | Because the tool uses `Single` semantics, the table follows Remake's rounding, but a pair whose quotient lies near a .5 may still round differently from the installed game if a price input is slightly off. The tool keeps reporting every near-tie pair within a relative window (about 1e-5) of a .5 as a safeguard. The owner checked three such pairs in the installed game and all match the formula (§7, §9 question 1) | Internal |
| M5 | State | `House` of the market type: `from`, `to` (ware or none), `amount` 0..999 (trades still to do). In is the existing `House::stock` (`house.hpp:98`), plus a per-ware `out` count u16 (28 wares, no cap, no worker, MK §1.2, §2). No second in-flight counter: wares in flight come from the market's open and assigned demands, so they cannot drift (slice 2a confirms the demand records give it). Count shown for a ware = in + out | Internal |
| M6 | Select | `SetMarketWares{house, side From/To, ware}`: ignored while `amount` > 0; choosing a ware on one side clears the same ware on the other side (`wtNone`); From and To may differ only (MK §1.5, §2). Allowed after a cancel; wares of the old From stay in Out and are offered | Observable |
| M7 | Amount | `SetMarketAmount{house, delta}`: new `amount` = clamp(amount + delta, 0..999); ignored unless both wares are set and differ. UI deltas: LMB 1, RMB 10, Shift+LMB 100, Shift+RMB 1000, Alt+LMB = RMB, Ctrl ignored (MK §2) | Observable |
| M8 | Demand | While `amount` > 0 the market demands From wares: `required = amount × RatioFrom − stock(From) − inFlight`, where `stock(From)` is In plus Out of From (MK §1.3). At most 10 wares in flight (`MAX_RES_ORDERED`); each arrival lowers `inFlight` and orders up to `min(required, 10 − inFlight)` more. Lowering `amount` drops the unstarted demands at once; serfs already walking continue and deliver (MK §1.3, §1.5). Demand importance normal | Observable |
| M9 | Exchange | Instant, no timer, run when a From ware arrives and on every amount command: `n = min(stock(From) div RatioFrom, amount)`; From −= `n × RatioFrom`, amount −= n, To(out) += `n × RatioTo`, the output offered with them. Event `MarketTraded{house}` for the sound (no sound in the sim) (MK §1.2) | Observable |
| M10 | Accept | The market accepts a delivery only while its delivery mode is Delivery, `amount` > 0 and the ware is From; otherwise the serf abandons the delivery (MK §1.3). A ware that arrives with no trade for it (cancelled in flight, other ware) goes to Out and is offered at once | Observable |
| M11 | Cancel | `amount` set to 0 (by a command, or by the last trade, which MK does not trace; our code treats both alike): all of the From stock moves to Out and is offered (hauled to a store, not refunded in place), the demands are removed, a serf already inside adds its ware to Out (MK §1.5). Raising `amount` again after a change of wares moves a needed ware from Out back to In (offer removed, demand reduced by that number). Remake's "exchange of the stock first" is not built: M9 runs on every arrival and amount command, so while `amount` > 0 the From stock is always below `RatioFrom` and that exchange can never trade (session 106) | Observable |
| M12 | Closed or TakeOut | Per §5 D4 and D5 (M10 holds the accept rule): no new From wares arrive, the trade stays in progress with its `amount`; TakeOut (pending owner) offers the In stock (MK §2) | Observable |
| M13 | Demolish | Everything in and out is lost; the market has no worker, so no unit reaction (MK §1.5) | Observable |
| M14 | World view | The market draws the one ware with the largest in + out count (MK §2). Needs the ware-on-ground sprites; open for mapping | Observable |
| M15 | Later rebuild | A later rebuild of the market is expected (see [deviations.md #46](deviations.md#d46)); G5 builds Remake's market as designed above and does not prepare for it | Internal |

**Tick sequence, delivery of a From ware** (T = the delivery's hand-over, the effect tick; the delivery task and its
hold inside the door are the existing G1 rule): T-5 to T-1 the serf stands inside holding the ware, market unchanged. T
the ware leaves the serf and enters `in`, `inFlight` −1, demand topped up, the exchange runs in the same tick (From
consumed, Out + `n × RatioTo`, offer added, `MarketTraded`). After T the serf is released by the existing delivery end
rule: it takes a new job by the normal pass, so it may pick the just-offered output on T if the pass runs later in the
tick; MK marks this as inferred, so the scenario for it is written only after the owner has seen it in the game (§9
question 4).

**Tick sequence, trade command** (c = command tick, applied after the houses of tick c): c the amount, the exchange of
stock on hand, the Out to In move and the demand update happen in the command's `apply`; the new demands are first
paired by the logistics pass of c+1.

**Panel** (MK §3; positions there). The page sits at (0, 76) of the house panel and is 180 × 266. 28 ware cells in 6
columns at `x = (i mod 6) × 31`, `y = 12 + (i div 6) × 35`, 26 × 31, ware id order; caption `-` for 0, else the count (`1k`
from 1000), hint `"<n> <ware>"`; hints 364 and 365 on the From and To slots, 604 on `-` and 603 on `+` (MK §3); cells other than From and To are greyed while a trade is in progress. LMB selects
From and RMB To (green and blue frames 26 × 30). Row at y 187: left label `From x<RatioFrom>`, right label
`To x<RatioTo>` (texts 366 and 367, 0 with no pair). Slots (0, 207) and (144, 207) of 36 × 40 show the chosen ware and its
in + out count; `-` and `+` at (70, 217) and (90, 217), disabled until both wares are set; amount labels
`RatioFrom × amount` at x 53 and `RatioTo × amount` at x 127, falling as trades run. All page values refresh every tick
while the page is open, like the school page. Pixels are compared with the installed sprites in the page slice.

## 3. Distribution ratios

| # | Element | Design | Type |
|---|---|---|---|
| R1 | Table | Per hand 16 bytes: 4 wares (iron bars, data key `iron`; coal, timber, corn) × up to 4 houses, range 0..5, as DS §1. The slots, the order and the defaults (iron 5, 5; coal 3, 5, 3, 3; timber 2, 5; corn 4, 5, 3) come from a data file beside `houses.json` and load into the hand's table at game start. Any other (ware, house type) pair reads 5 and cannot be set | Observable |
| R2 | Command | `SetWareDistribution{ware, house, value}` by indices into the data table. Gate: own hand, indices in the table, value 0..5 (an out-of-range value is dropped, as the script actions do, DS §1). It applies after the houses of its tick and then re-runs the demand update of every house of the hand in the same call (DS §2.1) | Observable |
| R3 | Demand cap | For a finished house, per input ware `distr`: stock plus en route is at most `distr`, and at most 5 are en route (the input cap); `distr` 0 asks for none (DS §2.1 formula: `change = min(5 − needed, distr − resDelivering)`; the Town Hall uses its own gold max, not a ratio). Houses without a setting use 5, so the rule changes nothing for them. After a ware is consumed one new demand per unit is raised while below `distr` | Observable |
| R4 | Lowering | Closes every demand of that house and ware not yet assigned to a serf, at once; demands with a serf on the way are marked and excluded from the count but the delivery completes and the ware enters the house (stock may exceed the new ratio, nothing is thrown out). Raising adds the missing demands in the same call (DS §2.2) | Observable |
| R5 | Bid noise | Every house demand, finished or not, adds `Rnd(16 − 3 × distr)` tiles (in fixed-point tile units) from our sim RNG, `distr` = the table value for (ware, the house's final type). A finished house keeps its `Rnd(10)` as well (the two add, LC §2 rows 1 and 3); a site keeps `siteExtra` (`−4 × share delivered`, stone +0.1) instead of `Rnd(10)`, and gains the ratio noise it lacks today. Values: distr 5 none; 4 0..3; 3 0..6; 2 0..9; 1 0..12; 0 0..15 | Observable |
| R6 | Shared share | A finished house that does orders or is the iron smithy, with an offer of at most 2 and at most 1 of the ware in the house, ignores distance: `bid = 5 + (5 − distr) × 4 + Rnd(16 − 3 × distr)` (DS §2.3 case A; LC row 1a). Only the distance part is replaced; the other extras (`Rnd(10)`, `+20` per piece in the house) still add after this base. Our logistics has no case A (grep of `logistics.cpp` and `logistics_cost.hpp`: `pairExtra` and `noiseOrSiteExtra` hold no such case), and the service order is visible, so G5 adds it (slice 12). Our exact phase (`chooseBest`) overwrites the cost of the best 5 bids with the route cost, so a case A bid must keep its distance-free cost there; whether Remake's exact phase does the same is a research lookup (§10) | Observable |
| R7 | Sites | Only (ware, type) pairs with a setting are noisy: timber for an armor workshop site (default 2: `Rnd(10)`) and weapon workshop site (default 5: none); every other site reads 5. Site demand amounts stay the full cost, unrelated to ratios; only the order of service changes (DS §2.4). This closes the session 101 item "Remake's ware-distribution noise for workshop timber sites" | Observable |
| R8 | RNG | Our own key per (demand, offer, tick) as the existing bid noise uses (X6 of G4: one stream per key per tick, each pair evaluated once); a finished-house pair with a setting below 5 draws twice (`Rnd(10)` and the ratio noise, R5). `distr` 5 draws nothing extra: we need no RNG-draw parity with Remake, which draws `Rnd(1)` there (DS §2.3) | Internal |
| R9 | Save | The 16 bytes are hand state: in `World::visit` and `hashState`, version bump without migration. Remake's setting "save ware distribution between games" is not game state and is left out (proposal, §9 question 6) | Internal |

**Tick sequence, ratio change** (c = command tick): c the table value changes and all houses of the hand update their
demands (unstarted ones closed, new ones added); c+1 logistics pairs with the new demand set; a serf with the ware
already taken delivers as planned.

**Ratios page** (DS §3). Opened by the second tab of the side panel (hint text 103, "To distribution of wares"), panel
at (TB_PAD, 44), 332 high. Tab row of four 32 × 32 ware buttons at `x = 40 × i`, y 20 in order iron, coal, timber,
corn, the last opened tab remembered by the UI. Header: ware icon (0, 72), title (36, 72). Rows per ware 2, 4, 2, 3:
house icon 32 × 32 at (0, 122 + 50 K), track bar at (36, 116 + 50 K) of width 140 with range 0..5 and the house name as
caption; the slot order is `RES_RATIO_HOUSE` (DS §3). Each change sends `SetWareDistribution`. No sliders hint. Mission
locks and the "not available" row do not exist yet (no locks in the game); the row is added with them. Disabled in tactic missions and for a lost multiplayer game (DS §3); neither exists
yet, so this is deferred. Read-only in replay and spectate. Track bar step (assumed 1) and its exact drawing are checked against the installed game
(DS "Not verified").

## 4. Statistics

| # | Element | Design | Type |
|---|---|---|---|
| ST1 | Counters | One `HandStats` per hand, owned by the world, saved and hashed: per house type `quantity` (completed), `wip` (plans + sites) and `open` (completed and not closed); per unit type `quantity` and `training`. All u16 or i32, no scanning. The page reads them | Internal |
| ST2 | House updates | At the places that emit the matching events, not in the page: plan placed `wip` +1; plan cancelled or invalidated `wip` −1; a builder creating the site moves plan to site with no change (no dip, ST Q2); a site destroyed under construction `wip` −1; completion `wip` −1, `quantity` +1, `open` +1; a completed house destroyed `quantity` −1 and `open` −1 (−0 if closed); a mission-placed completed house `quantity` +1 and `open` +1. Closed-for-worker toggle `open` ∓1 (§5 D9) | Observable |
| ST3 | Unit updates | A unit created by a mission or the importer: `quantity` +1; trained at E (`UnitTrained`): `quantity` +1; death by any cause: `quantity` −1; a recruit removed by `EquipWarriors` (silent, G4 B5): recruit `quantity` −1; warriors are not on the page and are not counted. School queue: `training` +1 per type queued, −1 when it leaves the queue (graduation at E, removal, the displaced move of S5), so the unit in training counts. Unit dismissal does not exist in our game (grep), so there is no dismissing counter and no Retired; it comes with a product direction if one is accepted | Observable |
| ST4 | Wares | Produced and consumed counters per ware are not kept: the page does not show them and the results screen is out of scope (ST Q2). The market's exchange does not need them | Internal |
| ST5 | Page | Side panel, third tab, hint TX 109 "Statistics"; panel (TB_PAD, 44), 332 high. Rows in the 13-row order of ST Q1: houses 30 px wide each, then unit icons 26 px wide, with the WIP label `+N` (top, blank at 0) and the quantity (bottom, `-` at 0), grey font. Layout packs blocks by the rules of ST Q1 (pad 4, row height 34, 9 rows fit in 332). House icon with the house name as hint when the house can be built or `quantity` > 0, else the question-mark icon 41 and text 156; the lock part waits for build locks, so every icon is available until then. Unit icon tinted with the flag colour, hint the unit name | Observable |
| ST6 | Quantity | House: completed only, closed ones count. Unit: alive units, the unit in training not included; a recruit shows `quantity` of recruits (barracks equips already lowered it). Unit WIP: `training` (negative values need dismissal, so only `+N` here) | Observable |
| ST7 | Shortage | For rows 0 to 10: if the sum of `open` over the row's houses is greater than `quantity + training` of its unit, the unit quantity draws orange (RGB FF8000) and shows `0` instead of `-` at zero. Rows 11 and 12 never highlight (ST Q1) | Observable |
| ST8 | Click | A house icon with `quantity + wip` > 0 highlights on mouse-over and a click selects the next one of that type and centres the viewport on its entrance. The cycle runs over the houses of that type in id order, then the construction sites, then the plans, each in creation (id) order, wrapping at the end; the UI remembers the last one per type. The three pools are separate in our sim, so this order is our own definition. Unit icons and labels do nothing. The scan is per click, not per tick | Observable |
| ST9 | Refresh | Read every UI frame while the page is open; the sim has stopped on pause, so the page freezes with it. Observes the local hand (spectators later) | Observable |
| ST10 | Left out | The "detailed statistics" button (GUI 669, hint 1172) is cut and not built (it leaves the running game for the main-menu results view; deviation [#41](deviations.md)); the results screen and its charts come after the game ends, later. Script reads of the counters: with phase-4 scripting | Internal |

**Tick sequence, counters** (E = the event's effect tick): the counter changes on the same tick as the event it follows;
the page shows it in the same frame the world shows the change (completion at `Built`, graduate at E, death at the death
tick). Plan to site moves nothing.

## 5. House panel, delivery mode and worker states

| # | Element | Design | Type |
|---|---|---|---|
| D1 | Button | 30 × 30 at (0, 42) on every complete own house of a type that accepts wares (store, barracks, school, market, town hall, houses with inputs), hint 153. Icon by the pending mode: Delivery 37, Closed 38, TakeOut 664. LMB cycles Delivery, Closed, TakeOut, RMB reverses (HP 1.1, 1.2, 1.4). TakeOut is pending the owner (§9 question 9): until decided the cycle has Delivery and Closed only | Observable |
| D2 | Command | `SetDeliveryMode{house, mode}`: sets `pendingMode` and `modeAt = c + 10` (`UPDATE_DELIVERY_MODE_DELAY`); a second click overwrites both and restarts the timer (HP 1.7). The panel icon follows `pendingMode` at once. Gate: own hand, complete house of a type with the button | Observable |
| D3 | Flip | In `updateHouses` of tick `modeAt` (after `updateUnits`, as in Remake) the real mode becomes `pendingMode`; leaving TakeOut first removes its offers, entering it offers the stock (HP 1.9, 1.13). The same mode as before does nothing. Serfs see the new mode from `c + 11`, except a store or barracks as source (D6). Our tick order gives this without extra code (Tick order above) | Internal |
| D4 | Closed or TakeOut | Real mode not Delivery: the demands of the house are rejected by the pairing, so no new serf is assigned; queued demands and stock stay, the house keeps working, outputs are offered as usual (HP 1.11, 1.15). Returning to Delivery re-requests nothing: the queued demands become pairable at the next pass. Our pairing does not run every tick: it runs when `m_logisticsDirty` is set by a change or in the every-tick test mode (`world.hpp:765`, `world.cpp:1841`), so the flip at `c + 10` must set the dirty flag, and the pass runs after the houses of the tick, so the returned house is paired in the pass of `c + 10` (a serf walks from `c + 11`). Remake's restart cadence was not traced; the check is the owner's feel in the game after slice 6b | Observable |
| D5 | TakeOut (pending owner) | At the flip, each unlocked input ware in stock becomes an offer for other demands (no loss); a ware that arrives during TakeOut is offered at once; leaving TakeOut removes the offers. Market: its In stock is offered; school: only the gold offer at start or cancel, gold in training stays; barracks and store: offers go only to a market (any mode) or to a store or barracks in TakeOut (HP G1) | Observable |
| D6 | In-flight serfs | Checked at every step of the walk. A house as target uses the real mode (from `c + 10`); a store or barracks as the source checks `pendingMode`, so from `c + 1` (the store and barracks use the icon mode, HP G2). Before the ware is taken the task ends and the demand stays queued; inside the source the ware is taken even if the target is closed; carrying toward a closed target the serf is redirected to another accepting demand, else an open store, else any store, waits 5 ticks with `?`, then walks on; no store: the ware is destroyed (no stats). Once inside the target door the serf always delivers, and the ware enters a closed house or is offered in TakeOut. A delivery during c to c+10 is unaffected (HP G2). Built in slice 7 (session 106): the source-side checks concern only TakeOut (D5), so a Closed store or barracks keeps supplying wares and the source check waits for TakeOut; a target picked by the "any store" fallback is forced (`DeliverTask` flag, not re-checked), and that fallback may pick the store the serf was already heading to, so with a single closed store the ware is delivered there, not destroyed | Observable |
| D7 | Skipped houses | A school or barracks with mode not Delivery is skipped when a recruit or a unit looks for a house (HP 1.16) | Observable |
| D8 | Per-type rules | Store: also abandons wares with a not-accept flag, store-to-store evacuation in TakeOut. Barracks: warfare only, carries out as D5. Town hall: gold only, and it refuses a delivery above the maximum gold counting wares en route (HP G1). Market: M10. Accept flags (store ware flags, barracks accept and recruit-accept) and the armor workshop per-ware toggle are firm G5 work (§8 slices 23 to 25); until they land the flags read as clear | Observable |
| D9 | Closed for worker | Button 30 × 30 at (60, 42) on houses that can have a worker (not the barracks), icon the worker's unit, hint 1029; `SetClosedForWorker{house}` toggles `closedForWorker`; red triangle 49 (12 × 12) at (78, 42) while closed; the button is grey while closed and when open without a worker (HP 1.17, 1.18). Reopening: a closed house is skipped by the worker search and gets a worker only after the reopening (HP 1.21) | Observable |
| D10 | Worker reaction | The flag flips at c; the worker's first update step at c+1 reacts: walking outside, abandon the walk and drop the home; outside idle or working outside, drop home and task; inside, walk out starting on c+1 (no stand tick) and the house goes idle then empty, so the current work step is cut; eating and rock-throwing finish first; a barracks recruit stays; dying units untouched (HP 1.20, G3). Whether a cut step loses consumed inputs is not traced (open question 5); until known the inputs stay consumed | Observable |
| D11 | Messages | While closed the "house unoccupied" message is suppressed; the message list does not exist yet, so nothing is built (backlog "House panel leftovers" stays) | Observable |
| D12 | World | A closed house only stops its work animation, no marker (HP World drawing) | Observable |
| P7 | Repair | Checked against HP §2.1, 2.2 and CH3: button at (30, 42), icon 39 on and 40 off, hint 155, default off, on every complete house; the sim exists. G5 only fixes differences found | Observable |
| P8 | Demolish and site pages | The confirmation page: name, flag, logo, worker icon, HP bar, text 143, Destroy (142, y 185), Cancel (135, y 220), also for unbuilt houses; Destroy clears the selection, Shift re-enables erase mode. Under construction (HP 3.2): header, text 141, wood icon 655 and stone icon 654 at y 170 with `Delivered / Cost` at y 210, worker icon if any, no buttons. Existing pages are compared with these and corrected | Observable |
| P9 | Worker states | Hungry worker: the worker button is disabled and its icon is replaced by the inn icon, no text (HP 3.3). Missing worker: enabled but grey, with the 2400-tick message once the message list exists (HP 3.4). Hungry means the worker's condition is below the hungry threshold of G4 C3 (hungry below 360); the exact Remake test (`RH:1454-1457`) needs a Remake research lookup before slice 20; the sim only reads, the panel shows | Observable |
| P10 | Woodcutter page (pending owner) | Flat button 32 × 32 at (0, 64) and a radio group at (38, 64): "Plant and fell" (616, icon 310), "Fell only" (617, icon 51), "Plant only" (1028, icon 666); LMB cycles forward, RMB back; a "Delivers" row with the trunk below (HP §3). `SetWoodcutterMode{house, mode}` applies at its tick without delay and the page reads the real mode back. Effect: Fell only always cuts, Plant only always plants, Plant and fell plants when the house holds 5 trunks, else the G1 rule (E3, E17). Switching to a single mode clears the exhausted flag so its message can fire again. A running action is not interrupted; the next work plan reads the mode (HP: inferred) | Observable |
| P11 | Damaged | The panel shows only the HP bar; the world shows 8 fire levels, one per `MaxHealth / 8` of damage (HP 3.5); both exist or are mapped as part of P8 | Observable |

**Tick sequence, mode change** (c = click tick, applied after the houses of tick c): c `pendingMode` and `modeAt` set,
the icon changes; c+1 to c+10 the real mode is unchanged, deliveries to the house go on, but a serf at a store or barracks as
the source already sees `pendingMode` from c+1 (D6); c+10 the house flips in `updateHouses` after the units moved,
TakeOut offers appear on the same tick and the pairing of that tick (after the houses) uses the new mode; c+11 the serfs
see it.

**Tick sequence, closed for worker** (c = toggle tick): c flag set, button state changes; c+1 the worker's first update
step reacts; for a worker inside the house the walk-out starts on c+1 and the house shows idle then empty on c+1; a
worker walking in enters and leaves one tick later; reopening at c' makes the house findable by the worker search from
c'+1.

## 6. Commands, state, events, data, save

| # | Element | Design | Type |
|---|---|---|---|
| X1 | Commands | Appended to the `Command` variant and codec: `SetMarketWares{house, side, ware}`, `SetMarketAmount{house, delta}`, `SetWareDistribution{ware, house, value}`, `SetDeliveryMode{house, mode}`, `SetClosedForWorker{house}`, `SetWoodcutterMode{house, mode}`. Every gate: own hand, a complete house of a type that has the feature, values in range. No command draws from the RNG | Internal |
| X2 | State | Market: M5. House: `deliveryMode`, `pendingMode`, `modeAt`, `closedForWorker`; woodcutters: `mode`. Hand: the 16-byte distribution table, `HandStats` (ST1). All int, no hashed-order iteration; the stats page scan runs in id order | Internal |
| X3 | Data | The market ratio table (`ratioFrom`, `ratioTo`, 28 × 28 u8) as a data file written by the tool of M2, with the near-tie pairs marked. A data file for the distribution table (slots, order, defaults). `houses.json`: which types have the delivery-mode button (all with inputs, store, barracks, school, market, town hall) and the woodcutter modes. Loader checks: the table is 28 × 28, every entry is 1..255 and one entry of each pair is 1, distribution wares and house types exist and each default is 0..5 | Internal |
| X4 | Events and reads | Events: `MarketTraded{house}`. Reads: the market state and ratios, the delivery mode (pending and real), `closedForWorker`, the woodcutter mode, the distribution table, the stats counters, the hungry flag of the worker | Internal |
| X5 | Save | `kWorldSaveVersion` bumps per slice without migration. In `visit` and `hashState`: everything in X2 | Internal |
| X6 | RNG | Distribution noise uses the existing bid-noise key family (R8) with the site's pair included; no new domain unless the mapping finds the bid key unfit | Internal |

## 7. Tests

Scenario files in `tests/data/scenarios/` ([ADR-0017](../decisions/0017-scenario-expectations.md)), which bring the
replay and save checks.

**Critical C++ tests** (with their slices). Ratio table: a test that checks the hand-computed pairs of MK §1.1 (Stone to
Timber 6:1, Timber to Stone 1:1, Gold to Iron 4:1, Iron to Gold 1:1, Bread to Sword 8:1, Sword to Bread 1:2, Stone to
Gold ore 8:1, Timber to Gold ore 3:1, Trunk to Gold ore 3 by the override, and the r16020 changes Pig and Skin 1, Shield
2) against the loaded data table, plus the near-tie pairs confirmed in the installed game (Stone to Timber 6:1, Gold to
Iron 4:1 with processed gold for steel, Bread to Sword 8:1); the tool of M2 keeps reporting near-tie pairs within a
relative window of about 1e-5 of a .5 as a safeguard. Codec round trip of each new
command. Loader checks of X3. Stats counters equal a brute-force recount of houses and units after a scenario that
places, cancels, builds, destroys, trains and kills (the one invariant the counters must keep). Distribution: the bid
noise range per `distr`: a finished smithy at distr 2 draws 0..9 plus 0..9, a site at distr 2 draws 0..9 plus
`siteExtra`, any house at distr 5 draws only the `Rnd(10)` it has today.

**Scenarios** (tick-exact, with Remake's measured ticks in a comment where they differ, #38):

- Market: a delivery at T consumes the From wares and offers `n × RatioTo` on T; the amount command exchanges stock at c;
  10 in flight at most; cancel moves the In stock to Out; changing wares after a cancel moves a needed ware Out to In; a
  closed or TakeOut market takes nothing; a ware arriving with no trade goes to Out.
- Delivery mode: change at c flips at c+10, not before; a second click restarts the timer; a serf delivering in c..c+10
  delivers; a serf carrying toward a closed house is redirected; a serf about to take a ware from a store whose mode was set to
  Closed or TakeOut at c turns back from c+1; TakeOut offers the stock at the flip.
- Closed for worker: worker inside walks out at c+1; reopening gives a worker only afterwards; an eating worker finishes.
- Distribution: lowering closes unstarted demands at c and leaves stock; ratio 0 asks for nothing; the armor workshop
  site's timber bid is noisy at the default 2, other sites are not.
- Statistics: plan, site, completion and destruction counters, the training count through a queue edit, and the shortage
  highlight inputs (`open` against `quantity + training`).
- Woodcutter (pending owner): Fell only never plants; Plant only never cuts.
- Accept toggles: a ware switched off in a store, a barracks or the armor workshop stops being delivered; the armor
  workshop toggle changes the timber and leather demand.

**Vocabulary** (parser, translation, evaluator, README row), added first, in its own slice at the end of each block and
before the scenarios that need it (§8): placement
`houses[].market` (from, to, amount) and ware stock of a market; orders `setMarketWares`, `setMarketAmount`,
`setDeliveryMode`, `setClosedForWorker`, `setWareDistribution`, `setWoodcutterMode`; reads: house `marketIn`, `marketOut`
per ware, `deliveryMode` (real and pending), `closedForWorker`, `distribution`, hand `statsHouses` and `statsUnits`
(quantity, wip and training per type). `inputMin/Max` already reads the physical stock. The place for ware counters of a
house exists for stores and barracks; whether the market fits it is a mapping lookup. The accept-toggle orders are
added by slices 23 to 25 with their scenarios.

## 8. Slices

Each ≤ ~300 new production lines and ≤ ~3-4 production files in one subsystem; scenario vocabulary and measured
scenarios are slices of their own, the vocabulary slice (`a`) before the scenarios (`b`) that need it; every `sim`
slice is preceded by its mapping slice. Order by the contract's slice rule: the thin end-to-end path first (command,
minimal UI, render, simplest sim rule), each later slice visible in the game. A sim slice that cannot be seen goes after
the UI and render that make it visible, or brings a minimal way to see it; such a pair (2a and 3, 6a and 6b, 10 and 11,
14a and 15) runs in one session. "After" names slices that must be merged first. Rows are in queue order, not numeric
order. The store and barracks toggles (23, 24) follow the delivery-mode block, the armor workshop toggle (25) follows
the distribution block. The TakeOut part (8b) and slice 21 are pending the owner (§9 question 9); the rest is firm.

| # | Goal | Files (main) | Lines | After | Owner checks in game |
|---|---|---|---|---|---|
| 1 | Data: the offline tool in `tools/` (Remake price formula in float32, Trunk override, near-tie report), the committed ratio table, loader checks, hand-computed pairs test with the confirmed near-tie pairs (M1-M4) | `tools/market_ratios.cpp`, the table data file, `data` loader | 250 | | none; the near-tie pairs are already confirmed |
| 2a | Market sim, state and commands: `SetMarketWares`, `SetMarketAmount` with codec and gate, `House` state, exchange on the amount command, save version (M5-M7, M9) | new `market.cpp`, `house.hpp`, `command.hpp`, `command_codec.cpp`, `world.cpp` | 250 | 1 | with 3 |
| 3 | Market page: ware grid, From and To select, frames, labels, slots, `-` and `+` issuing the commands | `game/house_panel.cpp`, `ui/house_panel.hpp/.cpp`, `game_input.cpp` | 290 | 2a | open a market, pick wares, set an amount, see the counts |
| 2b | Market sim, wares in: demand with the 10 cap, offers, delivery accept rule, exchange on arrival (M8-M10) | `market.cpp`, `logistics.cpp`, `deliver.cpp` or `delivery_target.cpp` | 250 | 2a, 3 | serfs bring wares, the output appears |
| 4 | Market finish: cancel, change after cancel, lowered amount, arrival with no trade, demolish, ware drawn in the world (M11, M13, M14) | `market.cpp`, render | 200 | 2b | cancel returns wares to a store |
| 5a | Market vocabulary (§7) | scenario parser, translation, evaluator, README | 100 | 4 | none |
| 5b | Market scenarios | the scenario files | 100 | 5a | none |
| 6a | Delivery mode, sim: `SetDeliveryMode` with codec and gate, `pendingMode`, `modeAt`, flip with the dirty flag, pairing rejection (D2-D4) | `house.hpp`, `command.hpp`, `command_codec.cpp`, `world.cpp`, `logistics.cpp` | 220 | 2b | with 6b |
| 6b | Delivery mode, button and icon cycling (D1) | `game/house_panel.cpp`, `ui/house_panel.cpp` | 120 | 6a | click the button: after 1 s a house stops receiving wares |
| 7 | In-flight serfs with the store and barracks source check on `pendingMode` (D6) and skipped school and barracks (D7) | `deliver.cpp`, `delivery_target.cpp`, `citizen_home.cpp` | 220 | 6b | close a house with a serf on the way: the ware goes elsewhere; close a store: serfs turn back at once |
| 8a | Per-type rules of market, school, store, barracks without flags, town hall (D8) | `house_work.cpp`, `logistics.cpp`, `market.cpp` | 120 | 7 | a market and a town hall refuse what they should |
| 8b | Pending owner: TakeOut (D5) and its button state | `house_work.cpp`, `logistics.cpp`, `game/house_panel.cpp` | 120 | 8a | TakeOut a house: serfs haul its wares away |
| 9a | Delivery mode vocabulary | scenario parser, translation, evaluator, README | 60 | 8a | none |
| 9b | Delivery mode scenarios | the scenario files | 80 | 9a | none |
| 23 | Store ware accept flags and the store page toggles (D8) | `house.hpp`, `command.hpp`, `command_codec.cpp`, `delivery_target.cpp`, `game/house_panel.cpp` | 250 | 9b | toggle a ware in a store: serfs stop bringing it |
| 24 | Barracks accept and recruit-accept toggles (D8) | `house.hpp`, `command.hpp`, `command_codec.cpp`, `game/house_panel.cpp` | 220 | 23 | toggle a barracks ware or recruits |
| 10 | Distribution sim: data table, hand state, `SetWareDistribution`, demand cap and lowering (R1-R4) | `data`, `world.cpp`, `logistics.cpp`, `command.hpp`, `command_codec.cpp` | 280 | 1 | with 11 |
| 11 | Ratios page: second tab, ware tabs, rows, track bars issuing the command | `game/panel_ui.cpp`, new `ui/ratios_panel.hpp/.cpp`, `game_input.cpp` | 290 | 10 | lower iron for the armor smithy: it stops asking |
| 12 | Bid noise by ratio for houses and sites on top of `Rnd(10)`, shared share case A added (R5-R8) | `logistics_cost.hpp`, `logistics.cpp` | 180 | 10 | none visible in a short test; a scenario shows it |
| 13a | Distribution vocabulary | scenario parser, translation, evaluator, README | 60 | 12 | none |
| 13b | Distribution scenarios | the scenario files | 80 | 13a | none |
| 25 | Armor workshop per-ware toggle (D8) | `house.hpp`, `command.hpp`, `command_codec.cpp`, `logistics.cpp`, `game/house_panel.cpp` | 220 | 13b | switch off a ware of the armor workshop: its timber or leather demand stops |
| 14a | Stats sim, houses: `HandStats`, house counters at the event sites (plan, site, completion, destruction), brute-force recount test (ST1, ST2) | new `hand_stats.cpp`, `plan.cpp`, `build_hit.cpp`, `world.cpp`, `house_attack.cpp` | 200 | | with 15 |
| 15 | Stats page: third tab, rows, packing, WIP and quantity labels, shortage colour (ST5-ST7, ST9) | `game/panel_ui.cpp`, new `ui/stats_panel.hpp/.cpp`, `game_input.cpp` | 290 | 14a | build a house: `+1` then the count; an empty workplace turns orange |
| 14b | Stats sim, units: unit counters at the event sites (mission and import, training, death, recruit decrement, school queue) (ST3) | `hand_stats.cpp`, `unit.cpp`, `school.cpp`, `barracks.cpp` | 150 | 14a, 15 | train a unit: the count rises at graduation |
| 16 | Stats click: cycle over houses, sites and plans, select, centre the viewport (ST8) | `game_input.cpp`, camera | 100 | 15 | click a house icon: the view jumps to it |
| 17a | Stats vocabulary | scenario parser, translation, evaluator, README | 60 | 14b | none |
| 17b | Stats scenarios | the scenario files | 60 | 17a | none |
| 18 | Closed for worker: `SetClosedForWorker` with codec, flag, worker search skip, button, triangle, grey states (D9, D12) | `house.hpp`, `command.hpp`, `command_codec.cpp`, `citizen_home.cpp`, `game/house_panel.cpp` | 240 | 6b | close a house: the worker leaves, it gets none |
| 19 | Worker reaction by state (D10) | `citizen_home.cpp`, `unit_walk.cpp`, task code | 200 | 18 | closing is immediate for each worker state |
| 20 | Panel checks: repair, demolish, site pages against P7, P8, P11; hungry and missing worker states (P9) | `game/house_panel.cpp`, `ui/house_panel.cpp` | 200 | 18 | hungry worker shows the inn icon |
| 21 | Pending owner: woodcutter mode: `SetWoodcutterMode` with codec, work-plan effect, page (P10) | `house_work.cpp`, `command.hpp`, `command_codec.cpp`, `game/house_panel.cpp`, `ui/house_panel.cpp` | 290 | 6b | Fell only, Plant only |
| 22a | Closed-for-worker, woodcutter (pending owner) and panel vocabulary | scenario parser, translation, evaluator, README | 60 | 19, 21 | none |
| 22b | Closed-for-worker, woodcutter (pending owner) and panel scenarios | the scenario files | 80 | 22a | none |

## 9. Open questions for the owner

Each player-visible departure from Remake r16397 is a proposal to enter in [deviations.md](deviations.md) once decided;
none is entered here.

1. **Market near-tie pairs (M2, M4).** Closed (owner, 2026-11-15). Checked in the installed game: Stone to Timber 6:1,
   Gold to Iron 4:1 (processed gold for steel), Bread to Sword 8:1; all match the formula and are test expectations.
   The tool's near-tie report stays as a safeguard.
2. **Detailed statistics button (ST10).** Closed (owner, 2026-11-15): cut entirely, not built, deviation
   [#41](deviations.md). A results view comes after the game ends, later.
3. **Accept toggles (D8).** Closed (owner, 2026-11-15): store ware flags, barracks accept and recruit-accept and the
   armor workshop per-ware toggle are firm G5 work, slices 23 to 25.
4. **Market output pick-up (§2 tick sequence).** Whether the delivering serf may take the just-offered output on T is
   inferred in MK. Proposal: build as stated, pin only after the owner has seen it.
5. **Cut work step (D10).** Remake's loss of consumed inputs when the worker is cut mid-step is not traced. Proposal:
   inputs stay consumed (no refund); verify later.
6. **Distribution setting between games.** Remake's global option "save ware distribution between games" is left out
   (not game state, off by default). Visible departure. Proposal: omit; a later options entry if wanted.
7. **Ratios page and the original.** Closed (owner, 2026-11-15): the original KaM had the distribution tab, so the page
   is in G5 and is not a deviation.
8. **Page positions and sprites** of the market, ratios and statistics pages are Remake's GUI code; the original's pixels
   are compared in the game in each page slice.
9. **TakeOut delivery mode and woodcutter modes.** TakeOut accepted (owner, 2026-11-16), together with the store's
   right-click "no take-out" flag (yellow triangle); slice 8b builds both. Woodcutter modes accepted as in Remake (owner, 2026-11-18), slice 21. They are Remake-only features: TakeOut
   (slice 8b, the third state of the delivery button) and the woodcutter modes fell only and plant only (slice 21).
   Until decided, the button cycles Delivery and Closed and the woodcutter page is not built.

## 10. Not settled

Mapping lookups for the slices that need them: the market in the house ware storage array, the store-like
`wareIn/wareOut` slots and whether the demand records give the in-flight count (slice 2a); the input cap of 5 and how
the demand count is computed today (slices 10, 12); how a case A bid keeps its distance-free cost through `chooseBest`
(slice 12); the delivery hold of 5 ticks and the redirect path in `deliver.cpp` (slice 7); how the walk-out and the home
search work for a worker of a house (slices 18 and 19); where site demands get their key and bid (slice 12); the tab
list and the unlabeled tabs of the side panel (slices 11 and 15); ware-on-ground sprites for the market (slice 4); the
viewport centring API and whether a plan or site can be selected in our UI (slice 16); where woodcutter work plans read
plant or cut (slice 21). Settled by grep: the pairing pass runs when `m_logisticsDirty` is set (D4), and our logistics
has no case A (R6). Remake lookups left open in the research: whether Remake's exact phase recomputes case A bids
(before slice 12), the exact hungry-worker test `RH:1454-1457` (before slice 20), the track bar step, the range of
`GetBuildResDeliveredPercent` (DS), and the eating-worker visual bug of the closed house (HP).
