# Remake: market (G5)

Source: `D:\Projekty\kam_remake_ref` (`c24539f`), read-only. Files: `M` = `src/houses/KM_HouseMarket.pas`, `G` = `src/gui/pages_game/KM_GUIGameHouse.pas`,
`H` = `src/houses/KM_Houses.pas`, `W` = `src/res/KM_ResWares.pas`, `D` = `src/units/tasks/KM_UnitTaskDelivery.pas`, `GIP` = `src/game/gip/KM_GameInputProcess.pas`.
**Obs** = Observable, **Int** = Internal. Ratios below are hand-computed from the price formula (not run).
**Changelog:** the top section (after r16397, `Changelog.txt:17-21`) has no market entry, so r16397 = this code. Market entries before r16397: r15472 (`:115`, Trunk/Timber -> Gold ore 3:1) and r16020 (`:79`, to gold ore: stone 7->8, pig/skin 1/2->1, wooden shield 1->2). The code has a hard-coded rule only for Trunk (`M:143`); the other changed ratios equal the generic formula's result (Timber 3, Stone 8, Pig/Skin 1:1, Shield 2), so they are consistent with it.

## 1. Trade rule

### 1.1 Rate

| Item | Rule | Tag | Src |
|---|---|---|---|
| Price | per-ware `MarketPrice` (base price x multiplier, default 1); table in `economy-wares.md` | Obs | `W:146-148` |
| `costFrom`, `costTo` | `costFrom = price(From)`, `costTo = price(To) * 2.2` (`MARKET_TRADEOFF_FACTOR`) | Obs | `M:148-149`, `W:51` |
| `RatioFrom` (wares consumed per trade) | `Round(costTo / Min(costFrom, costTo))`; **Trunk -> Gold ore is fixed 3** | Obs | `M:143-150` |
| `RatioTo` (wares produced per trade) | `Round(costFrom / Min(costFrom, costTo))` (Trunk -> Gold ore uses it too) | Obs | `M:164-166` |
| No pair chosen | both ratios 1 | Int | `M:152,167` |
| Rounding | `Single` arithmetic, Delphi `Round` (half to even), result `Byte`. One of the two ratios is always 1 | Int | `M:136,150` |

Examples (prices: stone 0.362, timber 1.065, gold 1.466, iron 2.656, bread 1.162, sword 4.239): Stone->Timber 6:1; Timber->Stone 1:1; Gold->Iron 4:1; Iron->Gold 1:1; Bread->Sword 8:1; Sword->Bread 1:2; Stone->Gold ore 8:1; Timber->Gold ore 3:1.
Observable ratios depend on `Single` rounding. The design should store the integer ratio table (computed offline from the formula) or pin the formula in fixed point, and test the near-tie pairs.

### 1.2 What a trade consumes and produces

| Rule | Tag | Src |
|---|---|---|
| `fTradeAmount` = number of trades still to do (not wares). Each trade takes `RatioFrom` of From, gives `RatioTo` of To | Obs | `M:19,175,261-266` |
| Exchange runs whenever stock of From (in + out of From) `>= RatioFrom`: `n = Min(stock div RatioFrom, amount)`; From `-= n*RatioFrom`, `amount -= n`, To(out) `+= n*RatioTo`, offer `+n*RatioTo` | Obs | `M:258-268` |
| No timer: exchange is instant. Triggered (a) by `WareAddToIn` of the From ware, (b) by the amount command | Obs | `M:215,521` |
| Stats: `WareConsumed(From)`, `WareProduced(To)`; trade sound `sfxnTrade` at the house; script events | Obs/Int | `M:264-272` |
| Market has no 5-ware cap and no worker (capacity `High(Word)`) | Obs | `H:1669-1672` |
| Count shown/kept per ware = in + out; "in" = To-be-traded input, "out" = offered output | Int | `M:110-113,376-379` |

### 1.3 How logistics sees it

| Topic | Rule | Tag | Src |
|---|---|---|---|
| Input request | Demand `AddDemand(market, nil, From, k, dtOnce, diNorm)`; `required = amount*RatioFrom - stock(From) - inFlight(From)` | Int | `M:172-178,501` |
| Cap | At most `MAX_RES_ORDERED = 10` wares in flight (`fMarketDeliveryCount`); order = `Min(required, 10 - inFlight)`. In-flight counts only wares not yet arrived | Obs | `M:85,488-500` |
| Refill | each arrival `Dec(inFlight)`, then orders `Min(aCount, required, 10 - inFlight)` new ones | Obs | `M:189,203-214` |
| Over-ordered | if `required < 0` (amount lowered): `TryRemoveDemand` removes the unstarted ones; serfs already walking continue until `ShouldAbandonDeliveryTo` | Int | `M:505-509` |
| Output | `AddOffer(market, To, n*RatioTo)` at exchange; `RemOffer` when moved back to In | Obs | `M:268,431-433` |
| Accepts a delivery only while | delivery mode = delivery, `amount > 0`, and ware = From (`ShouldAbandonDeliveryTo`); otherwise serf abandons | Obs | `M:312-315`, `H:1001-1004` |
| Any ware may be delivered to the market | `WareCanAddToIn` true for all 28 | Int | `M:231-234` |
| Arrival while no trade for it (cancelled, other ware) | goes to Out and becomes an offer at once ("not a store") | Obs | `M:185-221` |

### 1.4 Hand-over ticks (serf delivers From ware)

Effect tick **T** = delivery phase 8, after phase 7 `SetActionLockedStay(5)` inside the house (`D:420-423`).

| Tick | Serf | Market |
|---|---|---|
| T-5 .. T-1 | stands inside the door, still carries the ware | unchanged |
| T | `WareAddToIn(Carry)` then `CarryTake` (same tick; ware leaves hands and enters market in one tick) | inFlight-1, In+1; top-up demand; `AttemptExchange` same tick: In consumed, Out `+n*RatioTo`, offer added, sound |
| T (after) | `GaveDemand`, `AbandonDelivery`; `TryDeliverFrom(market)` may pick an offer in the same tick (inferred, unchecked); else `GoIn(gdGoOutside)` | `D:422-448` |

Output pick-up uses the generic offer path (`WareTakeFromOut`, `M:277-297`): count `-1` at the serf's take tick (see `economy-house-wares.md`).
Command tick (set/change/cancel amount): `AttemptExchange`, `MoveWareIn2Out`, `UpdateDemands` all in that tick (`M:514-527`); serfs get assigned by the next logistics pass (`economy-logistics-assign.md`).

### 1.5 Change or cancel mid-trade

| Action | Result | Tag | Src |
|---|---|---|---|
| Amount set to 0 (cancel) | exchange of what is in stock first; then **all In stock of From moves to Out and is offered** (it is hauled away to a store; not refunded in place); demands removed; a serf already inside adds its ware to Out + offer | Obs | `M:514-527,403-417,217-221` |
| Amount lowered | surplus demands dropped, nothing returned (stock only drains by trades) | Obs | `M:505-509` |
| Amount raised | more demand, same 10 cap | Obs | `M:501` |
| Change From/To while amount > 0 | **ignored** (UI disables other wares) | Obs | `M:326,337`, `G:1596` |
| Change From/To after cancel | allowed; leftovers of old From stay in Out (offered). If a new trade needs a ware sitting in Out, `UpdateDemands` moves it Out->In (offer removed, demand reduced by that number) | Obs | `M:471-479` |
| Choose the other side's ware | other side becomes `wtNone` | Obs | `M:330-331,341-342` |
| From or To becomes blocked (script) during trade | next `AttemptExchange` sets amount 0 (cancel) | Int | `M:251-256` |
| Demolish | all in + out counted as consumed (lost) | Int | `M:98-107` |

## 2. State and commands

| Topic | Rule | Tag | Src |
|---|---|---|---|
| State | From ware, To ware (`wtNone` default), trade amount (0..999), per-ware In/Out counts (Word), per-ware in-flight count | Int | `M:13-19,93-95` |
| Select From | left click on a ware; command `gicHouseMarketFrom`; select To = right click, `gicHouseMarketTo` | Obs | `G:1661-1664`, `GIP:74-75,1031-1032` |
| Amount command | `gicHouseOrderProduct(item 1, delta)`; delta = `GetMultiplicator`: LMB 1, RMB 10, Shift+LMB 100, Shift+RMB 1000 (Ctrl ignored, Alt+LMB = RMB); value clamped 0..`MAX_WARES_ORDER = 999`; needs From and To set and different, else ignored | Obs | `G:1646-1649`, `GIP:1030`, `M:516-518`, `KM_UtilsExt.pas:73-83`, `KM_Defaults.pas:301` |
| Tradeable | all 28 wares except those a mission script blocked (`AllowToTrade`, default all true) | Obs | `KM_HandLocks.pas:27,59`, `M:318-321` |
| Delivery mode | the generic button (shown, `AcceptsWares`) cycles delivery / closed / take-out, takes effect `UPDATE_DELIVERY_MODE_DELAY = 10` ticks after the click | Obs | `H:955-958,922-930`, `G:187-189`, `H:377` |
| Closed or take-out | `ShouldAbandonDeliveryTo` true when mode is not delivery, so serfs stop bringing From wares; trade stays "in progress", amount stays, no new wares arrive | Obs | `H:1001-1004`, `M:314` |
| Take-out | In stock becomes offered (no loss); `WareTakeFromOut` may take from In; leaving take-out removes those offers | Obs | `M:532-549,277-297,305-309` |
| World display | the market draws one ware only: the one with the largest in+out count | Obs | `M:581-603` |

Unverified: what restarts demands when mode returns from closed/take-out to delivery (not in the read ranges).

## 3. Panel UI

Panel sits in the house panel at (0, 76), width `TB_WIDTH = 180`, height 266 (`G:270`); the common house header with the delivery-mode button (30x30 at (0,42), icon 37) is outside this page (`G:187`). Coordinates relative to the market panel, sprite ids from `rxGui` ware icons (`economy-wares.md`).

| Element | Position / size | Content | Src |
|---|---|---|---|
| Ware grid | 28 buttons, 6 columns: x = `(i mod 6)*31`, y = `12 + (i div 6)*35`, size 26x31; order = ware id 0..27 (5 rows) | ware icon (`TexOffsetY` 1); caption `-` if total 0 else count (`1k` from 1000); hint `"<n> <ware>"` (empty when 0, default hint = ware name) | `G:272-280,1584-1587`, `KM_InterfaceGame.pas:123-130,188` |
| Blocked ware | same cell | icon 41, caption `-`, hint text 615 "Trading this resource is not available in this mission" | `G:1589-1592` |
| Cell enabled | only From, To, or all while no trade in progress | others greyed | `G:1596` |
| From frame / To frame (grid) | 26x30, line 2 px, green `$FF00B000` / blue `$FF0000B0`, follows the chosen cells, hidden if none | | `G:282-291,1600-1623` |
| Row y0 | `lineH = 12 + 5*35 = 187` | | `G:293` |
| Left label | (0,187) w85, left, grey font | text 366 `"From x%d"` with `RatioFrom` (0 if none) | `G:294,1605,1610` |
| Right label | (95,187) w85, right | text 367 `"To x%d"` with `RatioTo` | `G:295,1621` |
| Left slot | (0,207) 36x40, not clickable, green frame | selected From ware icon + caption = in+out count of From (`-`/icon `wtNone` if none); hint 364 "Use the left mouse button to select the ware to trade" | `G:297-318,1606-1607` |
| Right slot | (144,207) 36x40, blue frame | To ware icon + caption in+out count of To; hint 365 "...right mouse button..." | `G:302-318,1622-1623` |
| `-` / `+` | (70,217) and (90,217), 20x20, `bsGame` | hints 604 "Decrease trade amount" / 603 "Increase trade amount"; disabled until both wares chosen | `G:320-328,1631-1632` |
| Amount labels | y 217, centered at x=53 (left) and x=127 (right) | `RatioFrom * amount` and `RatioTo * amount` (wares to give / to get, not trade count) | `G:330-331,1633-1634` |

**During a trade (Obs):** grid cells and slot counts update live (From count rises as wares arrive, falls at exchange; To count rises at exchange, falls as serfs take it); the left amount label falls by `RatioFrom` per trade and the right one by `RatioTo`; the other grid cells are greyed; `-`/`+` stay usable. Page is refreshed on select (`G:1666`) and when the house panel updates (cadence: `economy-house-panel-layout.md`, not rechecked here).
Layout is Remake's GUI code; the original's pixels are not verifiable from source (compare against the installed sprites).

## Attention

- r16397 vs code: the hard-coded Trunk rule is the only special case in the source; other changelog ratios match the formula by hand calculation. Verify 3-4 pairs in the installed game before pinning tests.
- Closed/take-out -> delivery restart of demands not traced.
- The same-tick `TryDeliverFrom` pickup of a just-offered output is inferred, not read.
