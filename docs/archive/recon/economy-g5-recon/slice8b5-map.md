# Slice 8b-5 code map

Pinned to 93ae641 (main), not updated. Excerpts are verbatim, trimmed; paths are under `src/`.

## 1. storeBarred and delivery mode / accept flag

`sim/src/world.cpp:1561-1571`
```cpp
bool World::ownsBarracks(std::uint8_t owner) const {
    bool owns = false;
    m_houses.forEachAlive([&](EntityId<House>, const House& house) {
        owns = owns || (house.owner == owner && sim::isBarracks(m_houseTypes, house));
    });
    return owns;
}
bool World::storeBarred(std::uint8_t owner, std::uint8_t ware) const {
    return isArmsWare(m_wares, ware) && ownsBarracks(owner);
}
```
Declared `sim/include/kr/sim/world.hpp:773-776`. isBarracks = type has non-empty `equips` (`world.cpp:1557`).

Call sites of `storeBarred` (all take `owner` + `ware`; none looks at the source):
- `world.cpp:942-943` openDelivery: `... || (isStore(m_houseTypes, target) && storeBarred(target.owner, ware))`
- `delivery_target.cpp:58` (newTarget, carrier's piece): `const bool barred = storeBarred(carrier.owner, delivery.ware);` used at `:71` `(stores && barred)`
- `delivery_target.cpp:137` (findBetterTarget): `storeBarred(source.owner, delivery.ware)`, used at `:152` `(storeTarget && barred)`

Same rule duplicated inline WITHOUT calling storeBarred (must change too):
- `logistics.cpp:116` `const bool armsBarred = ownsBarracks(owner);` used `:147` `(storeTarget && armsBarred && isArmsWare(m_wares, ware))`
- `delivery_target.cpp:246` `const bool armsBarred = ownsBarracks(source.owner);`, `:251` `const bool barred = armsBarred && isArmsWare(m_wares, ware);`, used `:256` `(storeTarget && barred)` (takeOrderFrom)
- `deliver.cpp:208-210` is a separate abandon check on `found->notAccept[delivery.ware]` / `deliveryMode` (not barred); not read in detail.

Real delivery mode vs pending: `sim/include/kr/sim/house.hpp:175` `DeliveryMode deliveryMode = DeliveryMode::Delivery;` (real, `pendingMode` is applied at `world.cpp:1305-1306`). Per-ware accept: `house.hpp:181` `std::array<bool, kWareCount> notAccept{};` (true = refuses). A barracks "accepts" an arms ware when `!house.notAccept[ware]` (`world.cpp:924-925`):
```cpp
if (sim::isBarracks(m_houseTypes, *house)) {
    return isArmsWare(m_wares, ware) && !house->notAccept[ware] ? kUnlimitedDemand : std::uint16_t{0};
```
Barracks-in-Delivery test elsewhere: `house.deliveryMode == DeliveryMode::Delivery` (e.g. `logistics.cpp:145`, `delivery_target.cpp:67,149,255`). Completeness: ownsBarracks does not check buildState; the comment says "complete barracks" (site notAccept copied at `world.cpp:709-711`).

## 2. pairExtra and costs

`sim/src/logistics_cost.hpp:33,37-38` `kStoreExtra = 100000; // +1000`, `kBarracksFullExtra = 1000000; // +10000 from a store into a full barracks`, `kBarracksFull = 50`.

`logistics_cost.hpp:46-65`
```cpp
[[nodiscard]] inline std::int32_t pairExtra(const data::HouseTypeTable& types,
        std::span<const data::HouseEconomy> economy, const BuildWares& build, bool storeSource,
        const House& target, std::uint8_t ware) noexcept {
    if (isBarracks(types, target)) {
        return storeSource && target.stock[ware] > kBarracksFull ? kBarracksFullExtra : 0;
    }
    if (isStore(types, target)) {
        return kStoreExtra;
    }
    const std::size_t slot = inputSlot(economy, build, target, ware);
    return (storeSource ? kStoreExtra : 0) +
           (slot < data::kHouseWareSlots && target.buildState == BuildState::Done
                ? kWareInExtra * target.wareIn[slot] : 0);
}
```
Reading: store demand gets +1000 for any source (incl. barracks source), so a barracks->store pair already has it. Store source into a non-store, non-barracks target gets +1000. Store source into a barracks gets no +1000 (barracks is the warfare demand), only the +10000 when full. A store->store pair gets +1000 once (not +2000), as Remake's formula is additive per condition: the store-target branch returns early, so the "source is a store and demand is not barracks warfare" +1000 is NOT added on top for store->store (Remake would give +2000 if both apply; check against the research). `storeSource` = `isStore(types, source)` (barracks is not a store: `logistics.cpp:131`, `delivery_target.cpp:131,205`). Barracks source: no extra, as wanted.

Callers: `logistics.cpp:187-191` (pass), `delivery_target.cpp:166-170` (findBetterTarget), `:224-229` (takeOrderFrom). newTarget (`delivery_target.cpp:77-94`) uses no pairExtra at all (only noise), so the carried piece from a store gets no +1000 there.

## 3. UI

Store no-take-out triangle: `ui/src/house_panel.cpp:52-54`
```cpp
// Image_Store_NotAllowTakeOut: a 12x12 orange triangle at (0, 0) of a cell whose take-out is refused.
constexpr Box kNoTakeOutBox{0, 0, 12, 12};
constexpr std::int32_t kNoTakeOutIcon = 676;
```
Creation `:286-287` (store cell): `cell.refused = tree.addImage(kRefusedBox, iconOf(tree, kRefusedIcon), cell.panel);` / `cell.noTakeOut = tree.addImage(kNoTakeOutBox, iconOf(tree, kNoTakeOutIcon), cell.panel);`
Show `:627-628`: `tree.control(cell.refused).visible = data.notAccept;` / `tree.control(cell.noTakeOut).visible = data.notTakeOut;`
Model `ui/include/kr/ui/house_panel.hpp:35-36` StoreWare `bool notAccept`, `bool notTakeOut`; `Cell` struct `:264-271` has `refused` and `noTakeOut` ControlIds.
Game fills `game/src/house_panel.cpp:250-251`: `.notAccept = placed->notAccept[ware], .notTakeOut = placed->notTakeOut[ware]`.

Barracks cells: `ui/src/house_panel.cpp:127` `constexpr Box kBarracksRefusedBox{16, 0, 12, 12}; // the red triangle of a refused cell (D8)`; cell size 28x38 (`:122-123`). Lambda `:211-222` (shown above in the listing) creates panel, bevel, image, label, then only `cell.refused` (`:220`); no noTakeOut. Show `:448-459` sets `.refused.visible = data.notAccept` and `m_barracksWareIds[i] = data.ware`. The recruit cell uses the same lambda `:230` and shows only `.refused` at `:480`. So adding `cell.noTakeOut` in the lambda would also create one on the recruit cell, which must stay hidden (never set visible; controls default visible, check).
Model `hpp:89-96` BarracksWare has `notAccept` only (add `notTakeOut`). Game fill `game/src/house_panel.cpp:308-315`: `.pressed = ..., .ware = static_cast<std::uint8_t>(ware), .notAccept = placed->notAccept[ware]});` (add `.notTakeOut = placed->notTakeOut[ware]`).

Click mapping `ui/src/house_panel.cpp:667-674`
```cpp
for (std::size_t i = 0; i < m_barracksWares.size(); ++i) {
    if (click.control == m_barracksWares[i].bevel) {
        return HousePanelAction{HouseAction::BarracksWare, m_barracksWareIds[i]};
    }
}
if (click.control == m_barracksRecruitCell.bevel) {
    return HousePanelAction{HouseAction::BarracksRecruit};
}
```
(`hpp:184-186` StoreWare/BarracksWare "Shift says all wares".) Button and shift come from `click.button`, `click.shift`.

Input handling `game/src/game_input.cpp:311-339`
```cpp
if (click.action == ui::HouseAction::StoreWare) {
    if (click.button == platform::MouseButton::Left && click.slot < sim::kWareCount) {
        session.enqueue(m_options.localHand, sim::SetHouseAccept{.house = m_house, .ware = click.slot,
                            .accept = house->notAccept[click.slot], .all = click.shift});
    } else if (click.button == platform::MouseButton::Right && click.slot < sim::kWareCount) {
        session.enqueue(m_options.localHand, sim::SetHouseTakeOut{.house = m_house, .ware = click.slot,
                            .allow = house->notTakeOut[click.slot], .all = click.shift});
    }
    continue;
}
if (click.action == ui::HouseAction::BarracksWare) {
    // D8: as the store; Shift writes the arms wares only (the sim decides).
    if (click.button == platform::MouseButton::Left && click.slot < sim::kWareCount) {
        session.enqueue(... sim::SetHouseAccept{... .all = click.shift});
    }
    continue;
}
if (click.action == ui::HouseAction::BarracksRecruit) { ... left only ... }
```
Sim already supports barracks take-out: `sim/src/world.cpp:1237-1255` SetHouseTakeOut accepts any `isStockTarget` house, rejects a non-arms ware for a barracks, `all` writes arms wares only. `stockPairAllowed` already reads `source.notTakeOut` for a barracks source (`world.cpp:1573-1580`).
