Commit 2b2ddce (main HEAD)

# G5 slice 8b-2 code map: store and barracks TakeOut evacuation, `notTakeOut` flag, `SetHouseTakeOut`

Refreshes the code half of `slice8b-map.md` (pinned c13a21b); its Remake rules (sec. 1: `KM_HouseStore.pas:266-277`,
`KM_HouseBarracks.pas:311-322`, `KM_HandLogistics.pas:1264-1282`, flag read only in evacuation, inheritance
`KM_HouseStore.pas:52-67`) are not repeated. Spec rule, `economy-g5-market-panel.md:142` (D5): "barracks and store: offers go only to a
market (any mode) or to a store or barracks in TakeOut (HP G1)"; D6 `:143`: "a store or barracks as the source checks `pendingMode`,
so from `c + 1`"; D8 `:145`: "Store: ... store-to-store evacuation in TakeOut. Barracks: warfare only, carries out as D5".

## Findings that change the plan

1. **Barracks offers in every mode, not only TakeOut** (spec D5 "to a market (any mode)"; Remake `KM_HouseBarracks.pas:317`,
   AddOffer on every add). So `offeredWares` must return `stock - reserved` for a barracks always, and the pair filter then keeps
   it away from store/barracks targets unless the source's real mode is TakeOut and `!notTakeOut[ware]`. Only a market target is
   open in any mode. Old map said "barracks offers in TakeOut"; that is too narrow.
2. **Six pair-rule places, not five.** The sixth is the save/validity check `world.cpp:473-476` (`pairValid ... !(isStore(source) &&
   isStore(target))`), which today rejects every store-to-store record and must accept an evacuation record. The reservation
   recount `world.cpp:487-499` also marks a barracks source `valid = false` (it falls to the input-slot branch) and needs a
   `stock`/`reserved` branch for barracks (`reserved[ware] == expected.stock`, `:525`, already compares per house).
3. **`isStore` excludes the barracks** (`ware_slot.hpp:49-52`, `accepts == Any`; barracks `== Arms`, `:55-58`; `isStockTarget` is
   both, `:61-63`). Every `(storeSource && storeTarget)` therefore never covers the barracks; the new rule needs `isStockTarget`
   for source and target, with barracks source also allowed to a market.
4. **Barracks equip ignores `reserved`.** `barracks.cpp:33` `canEquip`: `house.stock[ware] >= 1`, `:59-61` `--house->stock[ware]`.
   With an evacuation reservation the stock can fall below `reserved`, which breaks `world.cpp:148` (`reserved <= stock`). Needs
   either `stock - reserved >= 1` (market does this, `market.cpp:21,66`) or Remake's "consumed" (serf abandons at the source, as
   for an input piece `deliver.cpp:109`). Open decision for the implementer brief; consistent with 8b-1 would be `consumed`-style
   abandon, but equip then must not underflow `reserved`.
5. **The "no deliveries to a TakeOut store" gate needs no change.** It is the target gate `logistics.cpp:148-150`
   (`target.deliveryMode != DeliveryMode::Delivery`), `delivery_target.cpp:136` and `:216`, `:62-66` (round 0/1 need `open`). Remake
   also refuses a TakeOut target (`ShouldAbandonDeliveryTo`), and the evacuation target is a store/barracks in Delivery. The only
   8b-1 note is the comment `deliver.cpp:199-200`: "A store or barracks source: slice 8b-2".
6. **The `SetDeliveryMode` gate is already open** (`world.cpp:1200` allows `<= TakeOut`); stale comments: `command.hpp:199-200`,
   `world.hpp:660`, `tests/data/scenarios/README.md:195` ("magazyn i koszary na razie nie"), `game_input.cpp:287`.
7. **Save version**: current `kWorldSaveVersion = 68` (`world_save.hpp:20`), last row `world_save_test.cpp:321`; the flag array makes **69**.
   Command index: `SetClosedForWorker` is 29 (`command.hpp:242`); `SetHouseTakeOut` appends as 30.
8. **Store extra on the cost**: `pairExtra(..., storeSource, ...)` (`logistics_cost.hpp:46-61`, call sites `logistics.cpp:193,230,284`,
   `delivery_target.cpp:150,193`) adds `kStoreExtra` for a store source only; a barracks source gets none today. Remake behaviour for
   a barracks source's extra is not checked here.
9. Scenario expectation for `notAccept` does not exist (no `notAccept` in `scenario_expect.cpp`), so a flag test must observe
   deliveries (pattern: `store_refuse_ware.json`, `store_refuse_runtime.json`, `barracks_refuse_ware.json`).

## 1. Offers: `offeredWares`, `takeOutInput`

`src/sim/src/world.cpp:873-905`:
```cpp
    std::uint16_t World::offeredWares(EntityId<House> id, std::uint8_t ware) const noexcept {
        const House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        if (house == nullptr || ware >= kWareCount || house->buildState != BuildState::Done) { return 0; }
        if (isStore(m_houseTypes, *house)) {
            return static_cast<std::uint16_t>(house->stock[ware] - house->reserved[ware]);
        }
        const bool takeOut = house->deliveryMode == DeliveryMode::TakeOut;
        if (isMarket(m_houseTypes, *house)) {
            const std::int32_t in = takeOut ? house->stock[ware] - house->reserved[ware] : 0;
            return static_cast<std::uint16_t>(house->marketOut[ware] - house->marketOutReserved[ware] + in);
        }
        const std::size_t slot = wareSlot(m_houseEconomy, house->type, false, ware);
        if (slot < data::kHouseWareSlots) { return static_cast<std::uint16_t>(house->wareOut[slot] - house->reservedOut[slot]); }
        const std::size_t in = wareSlot(m_houseEconomy, house->type, true, ware);
        if (!takeOut || in >= data::kHouseWareSlots || sim::isBarracks(m_houseTypes, *house)) { return 0; }   // barracks: 0 today
        return static_cast<std::uint16_t>(std::max(takeOutInput(*house, in) - house->reservedIn[in], 0));
    }
```
A store already offers its stock in every mode (so a TakeOut store needs no offer change, only the pair filter). A barracks: add a
branch before the slot lookup returning `stock - reserved` (arms wares only matter; stock holds arms only). Offer read sites:
`logistics.cpp:44,140,190,244`, `delivery_target.cpp:209`, `world.cpp:930,1024`.

`sourceReservation` (`market.cpp:102-116`): `isStore` returns `source.reserved[ware]`; a barracks falls through to
`reservedIn[wareSlot(...)]` (an out-of-range index for a ware with no slot). Needs `isStockTarget` instead of `isStore` there:
```cpp
        if (isStore(m_houseTypes, source)) { return source.reserved[ware]; }
```

## 2. In-flight check and pickup, `src/sim/src/deliver.cpp`

Pickup, `:111-143` (barracks stock currently has no branch; a barracks source would fall to `wareSlot` and match nothing):
```cpp
                if (toSource && isStore(m_houseTypes, house)) {
                    --house.stock[delivery.ware];
                    --house.reserved[delivery.ware];
                } else if (toSource && isMarket(m_houseTypes, house)) { ... }
```
Change `isStore` to `isStockTarget` here. The `takeOutSlot` expression `:101-106` already excludes `isStockTarget`.

Source check, `:198-213` (comment says the store/barracks source is 8b-2):
```cpp
            const bool refused = !toSource && found != nullptr && !unit.insideHouse &&
                                 isStockTarget(m_houseTypes, *found) && found->notAccept[delivery.ware];
            const bool closed = (!toSource && !task->forced && found != nullptr && !unit.insideHouse &&
                                 found->deliveryMode != DeliveryMode::Delivery) || refused;
            const bool withdrawn =
                toSource && found != nullptr && !unit.insideHouse &&
                ((found->pendingMode != DeliveryMode::TakeOut &&
                  (isMarket(m_houseTypes, *found) ? found->reserved[delivery.ware] > 0
                                                  : takeOutSlot < data::kHouseWareSlots)) ||
                 consumed);
```
Used at `:226` (`abandonWalk` while walking) and `:248` (`abandon()` at the door, `abandon` at `:77-92`: before pickup it only closes the
record, so the demand stays queued). A new store/barracks source term: `toSource && isStockTarget(*found) && target is a stock target
(not market) && (pendingMode != TakeOut || notTakeOut[ware])`. The target is `m_houses.get(delivery.target)` (empty after a
forced/picked-up record; unpicked here, so target exists). `notTakeOut` is read live, like `notAccept` is for `refused`.

Hand-over to a barracks/store target `:338-339` (`isStockTarget` → `stock += 1`), unchanged. Cost ranking of the re-target:
`delivery_target.cpp:112-169` `findBetterTarget` (rule `:136-139`), `:171-224` `takeOrderFrom`.

## 3. Pair-rule places (the five plus the check)

```cpp
// logistics.cpp:149-152 (pass)
                        if (target.owner != owner || targetId == sourceId || demand == 0 ||
                            target.deliveryMode != DeliveryMode::Delivery || (storeSource && storeTarget) ||
                            (storeTarget && armsBarred && isArmsWare(m_wares, ware)) || !roadConnected(from, to)) {
// delivery_target.cpp:136-139 (findBetterTarget)
            if (house.owner != source.owner || house.deliveryMode != DeliveryMode::Delivery ||
                id == delivery.source || (storeSource && storeTarget) || (storeTarget && barred) ||
// delivery_target.cpp:215-218 (takeOrderFrom)
                    house.deliveryMode != DeliveryMode::Delivery || openDemand(id, ware) == 0 ||
                    (storeSource && storeTarget) || (storeTarget && barred) ||
// world.cpp:935-939 (openDelivery)
        const bool storeSource = isStore(m_houseTypes, source);
        const bool storeTarget = isStore(m_houseTypes, target);
        if ((storeSource && storeTarget) || (storeTarget && storeBarred(target.owner, ware))) { return {}; }
// world.cpp:473-476 (validity, delivery record)
                 !(isStore(m_houseTypes, *source) && isStore(m_houseTypes, *target)));
```
`delivery_target.cpp:52-67` (the any-store fallback of a picked-up piece) has no source: `isStore(house) != stores`, unchanged, as
the `findBetterTarget`/fallback target of an evacuation is still a Delivery-mode store/barracks via `openDemand` (`world.cpp:913-919`: store
demand unlimited unless `notAccept`; barracks demand unlimited for arms unless `notAccept`).
`armsBarred`/`storeBarred` (`world.hpp:772-775`, `world.cpp:1543`) bars arms to every store while a barracks exists; it also bars
a store-to-store evacuation of arms, which Remake may not; unverified.
One shared helper is warranted (rule: `stockSource && stockTarget` allowed iff `source.deliveryMode`/`pendingMode == TakeOut &&
!source.notTakeOut[ware]`; barracks source to non-market, non-stock target: never; to market: always; store source to barracks:
always, per Remake store rule only restricts a store target).

## 4. The accept flag as a template

- State `house.hpp:177-180` (`std::array<bool, kWareCount> notAccept{};` plus comment); archive `:286-288`
  (`for (auto& refused : self.notAccept) ar.value(refused);`); new field goes after `closedForWorker` `:293` (appending keeps order).
- Validity `world.cpp:145` `(isStockTarget(types, house) || none(house.notAccept))`: add the same line for `notTakeOut`.
- Command `command.hpp:205-213`; variant tail `:242`; codec `command_codec.cpp:132-137`:
```cpp
            } else if constexpr (std::is_same_v<T, SetHouseAccept>) {
                EntityId<House>::visit(ar, command.house); ar.value(command.ware); ar.value(command.accept);
                ar.value(command.all); ar.check(command.ware < kWareCount);
```
- Hand list `world.cpp:43-45` (`kNeedsHand`): add the new alternative; `World::apply` declaration `world.hpp:662`.
- Gate/apply `world.cpp:1207-1229`: owner, `isStockTarget`, `ware < kWareCount`, barracks only `isArmsWare`, absolute, `all` loop skipping non-arms for a
  barracks, `m_logisticsDirty = true`. `SetHouseTakeOut` mirrors it on `notTakeOut` (flag value `allow` = !notTakeOut). A TakeOut flag change can
  void unpicked records on the next pass; the in-flight check (sec. 2) reads it live.
- Inheritance `world.cpp:696-709` (`completeSite`, first other complete store/barracks of the owner, once):
```cpp
                    site.notAccept = first.notAccept;
                    site.notAcceptRecruit = first.notAcceptRecruit;
```
  add `site.notTakeOut = first.notTakeOut;`. The save test row `world_save_test.cpp:321` gets `SaveVersion{69, ...}` (hash from a run).
- Scenario setup state `world.hpp:307-324` `setHouseTerms(house, mode, notAccept, notAcceptRecruit)`; its only caller `game/src/scenario.cpp:503`.

## 5. Scenario vocabulary (template for the new flag)

- File struct `data/include/kr/data/scenario_file.hpp:109-110` (`refuse` list of ware keys, `refuseRecruits`); parse `data/src/scenario_file.cpp:1489-1523`
  (key list at `:1490-1491`, `refuse` array `:1502-1518`); validation in `game/src/scenario.cpp:465-507` `setUpTerms`
  (store/barracks only, arms only for a barracks, early return `:468` must include the new list).
- Orders: kind enum `scenario_file.hpp:150-157` (`SetHouseAccept`), fields `:196-203` (`fromWare`, `fromWareId`, `accept`, `all`),
  parser `scenario_file.cpp:766-781` (keys `house, ware, accept, all`), ware id fill `scenario.cpp:681-688`, translation
  `scenario.cpp:966-972` (`sim::SetHouseAccept{*house, order.fromWareId, order.accept, order.all}`), key list `scenario_file.cpp:447,478,522`
  (order name lists and error text).
- Docs `tests/data/scenarios/README.md:98-99` (`houses[].deliveryMode`, `houses[].refuse`), `:195-196` (`setDeliveryMode`, `setHouseAccept` rows).
- Scenario templates: `tests/data/scenarios/store_refuse_ware.json`, `store_refuse_runtime.json`, `barracks_refuse_ware.json`;
  TakeOut: `delivery_mode_takeout_house.json`, `takeout_market_in_stock.json`, `takeout_production_race.json`, `takeout_school_gold.json`.

## Not verified

- Remake store extra for a barracks source (`pairExtra`), and whether a store-to-store evacuation of arms is barred while a barracks exists.
- Behaviour when the flag turns on while an evacuation serf walks (code reads it live; Remake `ShouldAbandonDeliveryFromTo` reads it live too, per the old map).
- UI (`game_input.cpp:311-340`, `house_panel`) is 8b-3 and was not remapped.
