Commit 03193f5

# G5 slice 8a mapping: per-type delivery rules (D8)

## Verdict

Market (M10) is already true. Barracks (warfare only) and store (accepts any, minus the arms bar) are already true
without flags. Town hall is missing (no max gold, demand cap is the generic 5, not 30 / its own max). School: no
override needed, generic input demand holds (already true). So 8a reduces to the town hall rule, plus pinning tests
for the others. No clause conflicts with the code.

## Spec extract

`docs/design/economy-g5-market-panel.md:145` (§5 D8):
> | D8 | Per-type rules | Store: also abandons wares with a not-accept flag, store-to-store evacuation in TakeOut. Barracks: warfare only, carries out as D5. Town hall: gold only, and it refuses a delivery above the maximum gold counting wares en route (HP G1). Market: M10. Accept flags (store ware flags, barracks accept and recruit-accept) and the armor workshop per-ware toggle are firm G5 work (§8 slices 23 to 25); until they land the flags read as clear | Observable |

Slice row (`:243`):
> | 8a | Per-type rules of market, school, store, barracks without flags, town hall (D8) | `house_work.cpp`, `logistics.cpp`, `market.cpp` | 120 | 7 | a market and a town hall refuse what they should |

M10 (`:60`):
> | M10 | Accept | The market accepts a delivery only while its delivery mode is Delivery, `amount` > 0 and the ware is From; otherwise the serf abandons the delivery (MK §1.3). A ware that arrives with no trade for it (cancelled in flight, other ware) goes to Out and is offered at once | Observable |

R3 (`:94`, relevant to the town hall cap): "...`distr` 0 asks for none (... the Town Hall uses its own gold max, not a ratio). Houses without a setting use 5..."

Research `docs/research/kam-remake/economy-g5-house-panel.md`:
- `:60` Store: also abandons wares with `NotAcceptFlag`. Store-to-store evacuation continues only while the source is TakeOut and `NotAllowTakeOutFlag` is clear (`HouseStore.pas:260-277`).
- `:61` Barracks: accepts only warfare wares and not `NotAcceptFlag`; carries out only to Market (any mode), Store or Barracks, and to the latter two only in TakeOut (`HouseBarracks.pas:297-322`).
- `:62` Market: also refuses when trade amount is 0 or the ware is not the selected "from" ware (`HouseMarket.pas:312-315`). TakeOut offers the incoming-ware pool and a ware arriving in TakeOut is offered at once.
- `:63` School: no override; TakeOut only adds or removes the gold offer when training starts or is cancelled, the gold in training is not evacuated (`HouseSchool.pas:144,237`). Town hall: gold only, and refuses above max gold counting en-route (`HouseTownHall.pas:200-205`).
- `:64` ... already queued demands (cap 5 per ware, town hall 30) ...
- `economy-g5-distribution.md:32`: `toLimit = 5 - needed` (30 for Town Hall); `:37` Town Hall "distribution" is its own gold max, not a ratio (`KM_HouseTownHall.pas:87-90`). The max value itself is not stated in these docs (not found).

## 1. Hand-over accept or refuse, and abandon

There is no `accepts` / `canAccept` function. Refusal is only the market check at the door; demand is checked at
pairing (`openDemand`) and at `openDelivery`.

`src/sim/src/deliver.cpp:77-92` (abandon: redirect or close):
```cpp
        const auto abandon = [&] {
            const DeliveryTarget next = delivery.pickedUp ? findNewTarget(id, delivery) : DeliveryTarget{};
            if (next.house.empty() && next.unit.empty()) {
                static_cast<void>(closeDelivery(recordId));
                return;
            }
            retargetDelivery(recordId, next.house, next.unit);
            unit.thought = UnitThought::Quest;
            // D6: only the any-store fallback picks a store not in Delivery.
            const bool forced =
                !next.house.empty() && m_houses.get(next.house)->deliveryMode != DeliveryMode::Delivery;
            *task = DeliverTask{.delivery = recordId,
                                .phase = DeliverPhase::Rethink,
                                .ticksLeft = kRethinkTicks,
                                .forced = forced};
        };
```
`deliver.cpp:173-215` (door checks; mode check `closed` at 175-181 and 197-200, market check at 209-215):
```cpp
            const bool closed = !toSource && !task->forced && found != nullptr && !unit.insideHouse &&
                                found->deliveryMode != DeliveryMode::Delivery;
            ...
            if (closed && unit.tile != door) {
                abandon();
                return;
            }
            ...
            if (unit.tile == door && !toSource && isMarket(m_houseTypes, *found) &&
                (found->marketAmount == 0 || found->marketFrom != delivery.ware)) {
                // M10: a market takes only its From while trades are left; checked at the door, so a serf
                // already inside when the trade stops still hands the piece over (to Out).
                abandon();
                return;
            }
```
Hand-over into the target, `deliver.cpp:275-299` (never refuses; routes by type):
```cpp
            House& target = *m_houses.get(delivery.target);
            const bool site = target.buildState != BuildState::Done;
            const bool traded = isMarket(m_houseTypes, target) && target.marketAmount > 0 &&
                                target.marketFrom == delivery.ware;
            if (traded) {
                target.stock[delivery.ware] = plusOne(target.stock[delivery.ware]);
            } else if (isMarket(m_houseTypes, target)) {
                target.marketOut[delivery.ware] = plusOne(target.marketOut[delivery.ware]);
            } else if (isStockTarget(m_houseTypes, target)) {
                target.stock[delivery.ware] = plusOne(target.stock[delivery.ware]);
            } else if (const std::size_t slot =
                           inputSlot(m_houseEconomy, m_buildWares, target, delivery.ware);
                       slot < data::kHouseWareSlots) {
                target.wareIn[slot] = plusOne(target.wareIn[slot]);
                startTraining(target); // S4: on the gold's delivery tick
```
Redirect target search: `delivery_target.cpp:52-67` (rounds 0, 1, 2: houses with `openDemand > 0` and Delivery,
then stores in Delivery, then any store). A town hall refusal would reuse `abandon()` the same way as the market.

## 2. Market accept (M10): already true (built in 2b)

- Door refusal: `deliver.cpp:209-215` above (amount 0 or ware not From; mode via `closed` 175-181).
- Hand-over to Out for no trade: `deliver.cpp:281-286` above.
- Demand only for From while amount > 0, `src/sim/src/market.cpp:90-100`:
```cpp
    std::uint16_t World::marketDemand(const House& house, std::uint8_t ware) const noexcept {
        const data::MarketRatio* ratio = marketRatio(house.marketFrom, house.marketTo);
        if (ratio == nullptr || ware != house.marketFrom || house.marketAmount == 0) {
            return 0;
        }
        const std::int32_t required = std::int32_t{house.marketAmount} * ratio->from - house.stock[ware] -
                                      house.marketOut[ware] - house.marketInFlight;
        const std::int32_t room = std::int32_t{kMaxMarketInFlight} - house.marketInFlight;
        return static_cast<std::uint16_t>(std::max(std::min(required, room), 0));
    }
```
Dispatch from `world.cpp:825-842`, `openDemand` (market at 837-838). Offers are Out only
(`offeredWares`, `world.cpp:813-818`). Market in a non-Delivery mode: rejected by pairing (`logistics.cpp:137-138`)
and in flight (`deliver.cpp:175`). Nothing missing here. Note: TakeOut offering the In stock is D5 / slice 8b.

## 3. Town hall: MISSING

No special case anywhere in `src/sim` (grep for town hall / gold found only school start and mine code). Town hall
is data: `assets_src/houses/houses.json:21` `"key": "town_hall", ... "inputs": ["gold"], "outputs": []` (no `accepts`,
no market flag), so it takes the generic input path: `openDemand` falls to `world.cpp:840-841`
(`inputSlot` ... `house->openDemand[slot]`), and the demand is raised by `updateInputDemand`, `world.cpp:173-174, 780-797`:
```cpp
        constexpr std::int32_t kInputDemandCap = 5;
        ...
            const std::int32_t queued = house.openDemand[slot] + house.inTransitDemand[slot];
            const std::int32_t change =
                std::min(kInputDemandCap - queued, kInputDemandCap - (house.wareIn[slot] + queued));
```
Gold: only gold is an input, so "gold only" holds (a non-gold ware has no slot, `openDemand` 0). Missing: the
max-gold limit (R3 `distr` / own gold max) and the 30 cap, with en-route counted (`wareIn + inTransitDemand` already
counts en route for the generic formula). Also the door check: no refusal for an over-max arrival. Wares en route are
counted in `queued` (open + in transit) only for the 5 cap. No `House` max-gold field exists. Hooks: a town-hall cap
constant in `updateInputDemand` (`world.cpp:785-789`, `kInputDemandCap` is per call, not per type) and an
over-max refusal branch next to the market one at `deliver.cpp:209`. The max gold value is not in the docs read
(unknown; the research gives only "30" as the demand limit); needs the reviewer or the researcher.

## 4. Barracks and store: already true

Barracks warfare only, `world.cpp:834-836`:
```cpp
        if (sim::isBarracks(m_houseTypes, *house)) {
            return isArmsWare(m_wares, ware) ? kUnlimitedDemand : std::uint16_t{0};
        }
```
Store accepts any (`world.cpp:831-833`, `kUnlimitedDemand`), but not an arms ware while the hand has a barracks,
and never from a store: `world.cpp:1383-1385` `storeBarred`, `world.cpp:847-856` (openDelivery rejects
store-to-store and barred), `logistics.cpp:137-141`, `delivery_target.cpp:65,134-135,212-214`. Barracks carry-out
(only to market, or store/barracks in TakeOut) is D5, slice 8b; a Closed store or barracks supplies (slice 7).
Flags are firm later slices 23-25 and read as clear.

## 5. School gold demand: already true

`houses.json:16` school `inputs: ["gold"]` goes through the generic `updateInputDemand` (cap 5, `world.cpp:174,
785-796`); no queue-based gating, matching research ("School: no override"). Training start on a gold delivery,
`deliver.cpp:293` and `school.cpp:124-133`. Gold in training stays in `wareIn[0]` (`school.cpp:12`). TakeOut gold
offer (D5) is slice 8b.

## Hooks for 8a

- Town hall max gold and the 30 cap: `world.cpp:785-789` (demand), `deliver.cpp:209-215` (door refusal, same
  `abandon()`), per-type data in `houses.json:21` (a max-gold field would belong in data, not code).
- The slice row names `house_work.cpp`, `logistics.cpp`, `market.cpp`, but none of the current code lives there for
  these rules; the real files are `world.cpp`, `deliver.cpp`, `houses.json` / `house_types.cpp`.
