Commit 53c81cd

# G5 slice 9a and 9b mapping: delivery-mode scenario vocabulary and scenarios

## Verdict

9a is a pure copy of the 5a market pattern, five touch points: data header (order enum, order field, house-expect
field), parser (`scenario_file.cpp`: order key lists, order body, house condition lists and read), translation
(`game/scenario.cpp` `handCommandFor`, one case), evaluator (`game/scenario_expect.cpp` `checkHouse`), plus README
rows and a parser case in `tests/data/scenario_file_test.cpp`. Scenario files in `tests/data/scenarios/` need no
CMake registration (market_delivery and market_demand_cap appear in no test .cpp, so the directory is scanned).
Everything D2-D4, D6, D7 and the town hall cap needs is expressible once the order and two reads exist; the only
missing read is a unit's delivery target (see Gaps, not needed). Sim gate: `SetDeliveryMode` silently drops TakeOut
(`world.cpp:1113`), so 9b can pin Delivery and Closed only (TakeOut waits for slice 8b). The town hall exists in
`houses.json` as `town_hall` with `maxGold` 8 (not 30: 30 is the queued-demand cap).

## Spec extract

`docs/design/economy-g5-market-panel.md:139-144` (D2 command, D3 flip, D4 closed, D6 in-flight serfs, D7 skipped
houses, full text there; key numbers): flip at c+10 (`kDeliveryModeDelay`), second click restarts the timer, serfs
see the new real mode from c+11, pairing of tick c+10 already uses it; D6 a serf carrying toward a closed target is
redirected to another demand, else an open store, else any store, waits 5 ticks with `?`; once inside the door it
delivers; D7 a school or barracks not in Delivery is skipped by a recruit or unit looking for a house.
`:156-160` tick sequence: c pending set, c+1..c+10 real mode unchanged, c+10 flips in `updateHouses`, c+11 serfs see it.
`:199-201` (§7 bullet): "change at c flips at c+10, not before; a second click restarts the timer; a serf delivering
in c..c+10 delivers; a serf carrying toward a closed house is redirected; a serf about to take a ware from a store
whose mode was set to Closed or TakeOut at c turns back from c+1 [source side: TakeOut only, per D6 note]; TakeOut
offers the stock at the flip."
D8 town hall (`:145`): gold only, refuses a delivery above max gold counting wares en route.

## 1. The 5a market vocabulary (the pattern 9a copies)

Data enum and order fields, `src/data/include/kr/data/scenario_file.hpp:141-145, 179-185` (new kind goes after
`SetMarketAmount`; a hand kind, index >= `kFirstHandKind` 7, so it must be given with `hand`):
```cpp
        RallyPoint,
        SetMarketWares,
        SetMarketAmount
    };
...
        std::int16_t delta = 0; // SetMarketAmount: change of the trades left, -999..999
    };
```
House-expect struct, `scenario_file.hpp:286-289` (add `deliveryMode` / `pendingMode` optionals here, with a new
`enum class ScenarioDeliveryMode : std::uint8_t { Delivery, Closed, TakeOut }` next to `ScenarioExhaustion` at
`:257-266`, which is the model for a data-side name enum "`game` maps to the sim enum"):
```cpp
        // Marketplace: the count of each ware in In (stock) and Out, exact match.
        std::vector<ScenarioWareCount> marketIn;
        std::vector<ScenarioWareCount> marketOut;
    };
```
Parser, order key list, `src/data/src/scenario_file.cpp:440-451` (`kKindKeys` ends, and the `keys(...)` allow-list;
both need `"setDeliveryMode"` appended), and the error text at `:488-493` (names the kinds, add the new one):
```cpp
                                                                        "setMarketWares",
                                                                        "setMarketAmount"};
            static constexpr std::size_t kFirstHandKind = 7;
...
                       "equip",  "rallyPoint", "setMarketWares", "setMarketAmount"})) {
```
Order body, `scenario_file.cpp:711-721` (the SetMarketAmount case; setDeliveryMode copies it with a name instead of
the integer; names read via `readName(value, path, kNames, enumOut, m_error)`, see `:508`):
```cpp
            case ScenarioOrderKind::SetMarketAmount: {
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "delta"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House}) ||
                    !integerMember(body, "delta", bodyPath, order.delta, std::int16_t{-999},
                                   std::int16_t{999})) {
                    return false;
                }
                break;
            }
```
`order.kind = static_cast<ScenarioOrderKind>(kindIndex)` (`:502`): the enum order must equal the `kKindKeys` order.
Name-enum read helper, `scenario_file.cpp:159-171` (`optionalName`, used at `:1196` for `exhausted`):
```cpp
            bool optionalName(const JsonValue& object, std::string_view key, const std::string& path,
                              const std::array<std::string_view, N>& names, std::optional<Enum>& out) {
```
House condition lists to extend, `scenario_file.cpp:970-973` (`kHouseConditions`, size 15 -> 17), `:979-991`
(`kAllConditions`, size 56 -> 58), the `keys(...)` allow-list of an expect entry `:1007-1039` (ends
`"marketIn", "marketOut"})) {`), and the house read `:1193-1240`:
```cpp
            case ScenarioSubjectKind::House: {
                ScenarioHouseExpect& h = entry.house;
                ok = optionalBool(value, "destroyed", path, h.destroyed) &&
                     optionalName(value, "exhausted", path, kExhaustionNames, h.exhausted) &&
...
                     optionalWareCounts(value, "marketIn", path, 0, h.marketIn) &&
                     optionalWareCounts(value, "marketOut", path, 0, h.marketOut);
```
Translation to a sim command, `src/game/src/scenario.cpp:856-862` (inside `handCommandFor`'s switch; a missing or
dead house returns `std::nullopt`, the order is skipped; the `default:` at `:863` falls through):
```cpp
            case data::ScenarioOrderKind::SetMarketAmount: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                return sim::SetMarketAmount{*house, order.delta};
            }
```
The order is enqueued by `issueDueOrders` (`scenario.cpp:887-903`): `world.enqueue(*order.hand, *command)` at the
tick equal to `world.tickCount()`; a hand order with `order.tick < tickCount` is skipped. SetMarketWares is the only
kind with a special path (`enqueueMarketWares`, `:871-883`, one command per side) and needs none here. Ware-key
resolution at load for orders is `scenario.cpp:612-627` (not needed: no ware in the new order).

Evaluator, `src/game/src/scenario_expect.cpp:360-364` (the static_assert model for a data-to-sim enum cast) and
`:405-419` (the marketIn/marketOut read; insert the mode reads next to it, `house` is the `sim::House*`, null when
destroyed; the message form is `subject + key + " = " + ... + ", expected " + ...`):
```cpp
        static_assert(static_cast<int>(sim::HouseExhaustion::CannotCatch) ==
                      static_cast<int>(data::ScenarioExhaustion::CannotCatch));
        constexpr std::array<const char*, 8> kExhaustionNames{"none", "noTrees", "stone",      "coal", ...
...
            if (want.exhausted) {
                const auto held = house != nullptr ? static_cast<std::size_t>(house->exhausted) : 0;
                if (house == nullptr) {
                    add(out, subject + "is destroyed, exhausted unknown");
                } else if (held != static_cast<std::size_t>(*want.exhausted)) {
                    add(out, subject + "exhausted = " + kExhaustionNames[held] + ", expected " +
                                 kExhaustionNames[static_cast<std::size_t>(*want.exhausted)]);
                }
            }
```
README (Polish) rows, `tests/data/scenarios/README.md`: order table `:190-191` (add a `setDeliveryMode` row after
`setMarketAmount`, in the same four-column form `| rozkaz | treść | komenda | uwagi |`):
```
| `setMarketAmount` | `{ "house": "<id domu>", "delta": -999–999 }` | `SetMarketAmount` | zmiana liczby wymian, ... dom nieistniejący: rozkaz pominięty; świat odrzuca rozkaz bez obu towarów |
```
House condition table, `README.md:290-303` (add rows after `marketIn`, `marketOut` at `:303`; format
`| warunek | wartość | znaczenie |`, e.g. `exhausted` row `:293` for a name set). The unit table that already has
`carrying` and `thought` is `:276-284`. Parser case in `tests/data/scenario_file_test.cpp:853-872` (the
setMarketAmount order test, copy for setDeliveryMode: kind check, bad mode name, missing hand).

## 2. Sim public API for delivery mode

`src/sim/include/kr/sim/house.hpp:70-72`:
```cpp
    enum class DeliveryMode : std::uint8_t { Delivery, Closed, TakeOut };
    // Ticks from SetDeliveryMode to the flip of the real mode (KaM Remake UPDATE_DELIVERY_MODE_DELAY, D2).
    inline constexpr std::uint32_t kDeliveryModeDelay = 10;
```
`house.hpp:171-176` (public fields of `House`, read as `house->deliveryMode`, `->pendingMode`, `->modeAt`):
```cpp
        DeliveryMode deliveryMode = DeliveryMode::Delivery;
        DeliveryMode pendingMode = DeliveryMode::Delivery;
        std::uint32_t modeAt = 0;
```
`src/sim/include/kr/sim/command.hpp:198-204` (the command is the last alternative of the `Command` variant, `:213`):
```cpp
    struct SetDeliveryMode {
        EntityId<House> house;
        DeliveryMode mode = DeliveryMode::Delivery;
    };
```
Gate and flip, `src/sim/src/world.cpp:1110-1129` (own hand, finished house whose type `acceptsWares()`, mode must be
Delivery or Closed; the flip sets `m_logisticsDirty`):
```cpp
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            !m_houseTypes.types[house->type].acceptsWares() || command.mode > DeliveryMode::Closed) {
            return;
        }
        house->pendingMode = command.mode;
        house->modeAt = m_tick + kDeliveryModeDelay;
```
There is no accessor function: scenarios read `House` members through `world.houses().get(id)` (as `checkHouse` does).
The scenario file's `modeAt` is not worth a read: `pendingMode` at tick c and `deliveryMode` at c+9 / c+10 pin the
timer, and a restarted timer shows as `deliveryMode` still Delivery at c+10 after a second click at c+5.

## 3. Existing scenarios as 9b templates

Closest: `market_delivery.json` (store with wares, serf, market; reads `carrying`, store `outputMin/Max`, market
`marketIn/Out`), `serf_arms_to_barracks.json` (store, workshop, barracks, two serfs), `school_queue_gold_wait.json`
(school input gold, `inputMax/inputMin`, `training`), `recruits_barracks.json` (free recruits seek a barracks; the
D7 barracks pattern, `"type": "recruit"` units, expect on `recruits`). `serf_store_to_sawmill.json` also exists.
Reads available (README `:276-303`, parser `kUnitConditions` `:964-966`, `kHouseConditions` `:970-973`): unit
`carrying` (ware key or "none", `scenario_expect.cpp:257-266`), `onTile`, `inside`, `insideHouse`, `thought`
(`quest` is the `?`; `thought_eat_threshold.json:27` uses `{ "during": [1, 9], "unit": "serf", "thought": "quest" }`),
`alive`; house `inputMin/Max` (input slot), `outputMin/Max` (output slot; a store: its stock), `marketIn/Out`,
`recruits`, `training`, `schoolQueue`. Time keys: `at`, `by`, `during: [a, b]`.
Houses take `"wares": { ... }` at setup (README `:93`: store gets stock, other house an input slot, else an output
slot). Place a ware in the input slot of a town hall with `"wares": { "gold": 3 }`.

Complete template, `tests/data/scenarios/market_delivery.json` (whole file):
```json
{
  "format": 1,
  "description": "A store with 20 stone, a serf and a marketplace trading stone for timber ...",
  "seed": 1,
  "localHand": 0,
  "terrain": { "legend": { ".": "grass" }, "rows": [ "....................", ... 16 rows of 20 dots ... ] },
  "roads": [ [3, 11], [4, 11], [5, 11], [6, 11], [7, 11], [8, 11], [9, 11], [10, 11], [11, 11] ],
  "players": [ { "hand": 0 } ],
  "houses": [
    { "id": "store", "type": "store", "owner": 0, "at": [4, 10], "wares": { "stone": 20 } },
    { "id": "market", "type": "marketplace", "owner": 0, "at": [10, 10], "market": { "from": "stone", "to": "timber", "amount": 1 } }
  ],
  "units": [ { "id": "serf", "type": "serf", "owner": 0, "at": [6, 11] } ],
  "orders": [],
  "expect": [
    { "at": 1100, "house": "market", "marketIn": { "stone": 5 }, "marketOut": { "timber": 0 } },
    { "by": 1260, "unit": "serf", "carrying": "timber" },
    { "by": 1400, "house": "store", "outputMin": { "timber": 1 } },
    { "at": 1400, "house": "store", "outputMax": { "stone": 14 } }
  ]
}
```
(House door at `[x+?, y+1]`; the house `at` is the bottom-left-ish anchor and the road row is y+1: store at [4,10] and road
at y 11. Copy the road row and the 16-row grass terrain verbatim from this file.)

School order example for the order syntax with a hand: `school_queue_gold_wait.json:35`:
`{ "tick": 1, "hand": 0, "schoolEnqueue": { "house": "school", "type": "builder", "count": 1 } }`.

Town hall: it can be placed (`houses.json:21`, key `town_hall`, `inputs: ["gold"]`, `maxGold: 8`, no output); no
existing scenario places one (grep of `tests/data/scenarios` finds none). Its gold is read as
`{ "house": "hall", "inputMin": { "gold": n } }` / `inputMax` (input slot count, `House::wareIn`, not counting
wares en route). The cap in code: `world.cpp:782-802` (`updateInputDemand`: queued cap 30, total cap `maxGold`, so
8 gold at most are ever requested) and `deliver.cpp:177-193` (a walking or door-side serf turns gold back when
`wareIn + inTransitDemand > maxGold`, unless forced):
```cpp
            const std::int32_t queuedCap = maxGold ? kTownHallQueuedCap : kInputDemandCap;
            const std::int32_t totalCap = maxGold ? std::int32_t{*maxGold} : kInputDemandCap;
            ...
            const std::int32_t change = std::min(queuedCap - queued, totalCap - (house.wareIn[slot] + queued));
```
Gold only: `houses[].wares` for a store accepts any ware; a town hall input is gold alone.

## 4. D6 and D7 code seams (for choosing what a scenario can see)

D7 skip, `src/sim/src/citizen_home.cpp:131-135`:
```cpp
            // D7: a school or barracks not in Delivery is skipped.
            if ((barracks || !m_houseTypes.types[house.type].trains.empty()) &&
                house.deliveryMode != DeliveryMode::Delivery) {
                return;
            }
```
A recruit that finds no house sets `UnitThought::Quest` and retries every `kSeekEvery` (`citizen_home.cpp:155-158`);
so with a Closed barracks the recruit shows `thought: quest` and `recruits` stays 0, and after the flip back it enters.
D6 redirect, `deliver.cpp:77-92` (abandon: new target costed, `Quest` thought, `Rethink` phase of `kRethinkTicks`;
`forced` is set when the any-store fallback picks a store not in Delivery) and `deliver.cpp:173-193` (the per-step
closed check, `closed = !toSource && !forced && !unit.insideHouse && found->deliveryMode != Delivery`).
Pairing rejection of a non-Delivery target: `delivery_target.cpp:62, 134, 213`, `logistics.cpp:138`.

## 5. Gaps

| Need | Gap | Smallest addition |
|---|---|---|
| Set a mode (D2, D4) | no order | `setDeliveryMode` order, section 1 |
| Read real mode, pending mode (D2, D3) | no reads | house conditions `deliveryMode`, `pendingMode`, names `delivery`, `closed`, `takeOut` (same data enum, exact match) |
| TakeOut (D5) | sim gate drops it (`world.cpp:1113`) | out of 9b; parser may still accept the name `takeOut` so 8b needs no vocabulary change |
| Serf target (D6 "redirected to X") | no unit read of its delivery target | not needed: pin the destination by end-state counts (`outputMin` of the second store / `inputMin` of the second house at a `by`), and the redirect by `carrying` plus `thought: quest` `during` a window; add a unit condition only if a test needs the exact heading |
| 5-tick `?` wait (D6) | none | `thought: quest` with `during: [a, b]` is expressible; the exact window needs a measured tick (measure with the implementer, a slice of its own per the contract) |
| Hand is the owner | `SetDeliveryMode` gate needs `owner == hand` | scenario houses have `owner: 0`, hand 0: fine |
| Town hall cap | none | town hall placeable, gold read by `inputMin/Max`; a serf turned back is seen as the gold staying in the store (`outputMin gold`) and the hall `inputMax gold <= 8` (cap is 8, `houses.json:21`, not 30) |
| Wares en route (cap counts `inTransitDemand`) | not readable | pin by the end state; the stricter reading (a serf stopped at the door with the ware) needs `carrying: gold` at a tick, expressible |
| Pending-after-flip equals real | `modeAt` cleared after the flip | reads of `pendingMode` and `deliveryMode` suffice; no `modeAt` read |

## 6. Suggested 9b scenario files (all hand 0, orders at `tick`, ticks measured by the implementer)

- `delivery_mode_flip_timer.json`: a house (e.g. bakery or sawmill with a store and serf) gets `closed` at c; reads
  `pendingMode` Closed from c, `deliveryMode` Delivery at c+9 and Closed at c+10 (D2, D3); a second order at c+5
  moves the flip to c+15 (restart).
- `delivery_mode_closed_stops_pairing.json`: a Closed house with open demand gets no new serf while a second house
  does; after `delivery` again, its ware arrives (D4, queued demand kept, returning re-requests nothing).
- `delivery_mode_closed_redirect.json`: a serf carrying toward a house closed mid-walk is redirected to a second
  accepting house or store; the first house receives none (D6; plus `thought: quest` `during` the pause).
- `delivery_mode_delivery_in_window.json`: close at c; a serf at the door within c..c+10 still delivers (D6/D2 "a
  delivery during c to c+10 is unaffected").
- `delivery_mode_closed_barracks_recruit.json`: a free recruit near a Closed barracks stays out (`thought: quest`,
  `recruits` 0), enters after `delivery` (D7; model `recruits_barracks.json`); optionally a school variant.
- `delivery_town_hall_gold_cap.json`: a town hall, a store with 20 gold, two serfs; the hall's gold ends at 8 (not
  30, not 20), the store keeps 12 (`inputMax gold 8`, `outputMin gold 12`), and no serf stays holding gold at the
  end (`carrying none`) (D8 town hall cap).
