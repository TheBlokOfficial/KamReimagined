Commit 53c81cd

# G5 slice 23 mapping: store ware accept flags and store page toggles (D8)

## Verdict

No flag exists anywhere in `sim` today. A store's demand is a constant: `World::openDemand` returns `kUnlimitedDemand` for any
store and ware, and there is no door-time acceptance check for stores (only the market has one). The flag is a filter, so
one `House` field plus checks in five places. The `SetDeliveryMode` chain (command, codec entry, `kNeedsHand`, `apply`,
owner and type gate, panel click in `game_input.cpp`) is the pattern. The store page grid is drawn in
`src/ui/src/house_panel.cpp` (the model is built in `src/game/src/house_panel.cpp`), so the slice also touches `ui`
(`house_panel.hpp`, `house_panel.cpp`), which the design row does not list. Save version is 63; adding the field bumps it
to 64 and needs a new row in `tests/sim/world_save_test.cpp` `kSaveVersions` (fingerprint test, `:313` is the last row).
Remake facts for sprite, hint and click are not in our research except sprite and position (layout note) and the click
(store note); hint id 1259 was found in Remake and is added below. One conflict with the spec is under "Findings".

## Spec extract

`docs/design/economy-g5-market-panel.md:145` (§5 D8), the store part: "Store: also abandons wares with a not-accept flag ...
Accept flags (store ware flags, ...) are firm G5 work (§8 slices 23 to 25); until they land the flags read as clear |
Observable".

`docs/design/economy-g5-market-panel.md:247` (§8): `| 23 | Store ware accept flags and the store page toggles (D8) | house.hpp,
command.hpp, command_codec.cpp, delivery_target.cpp, game/house_panel.cpp | 250 | 9b | toggle a ware in a store: serfs stop
bringing it |`. `:278` (§9 q3): flags closed by the owner on 2026-11-15 as firm work.

Research `docs/research/kam-remake/economy-store.md` (Polish; **O** = Observable):
- `:32` 2.1 Two per-ware arrays (28), default clear: `NotAcceptFlag` (red triangle) and `NotAllowTakeOutFlag` (orange). Both are saved (`KM_HouseStore.pas:18-19,91-92,255-256`).
- `:33` 2.2 UI: left click on a ware button toggles "not accept"; right click toggles "not take out" (out of scope here). **Shift + click** sets all 28 wares to the inverse of the clicked ware's state (`accepted := not Flag[ware]`, written to all). Flags are commands (synced in MP). Hint `TX_HOUSE_DELIVERY_PROHIBITED_HINT` (`KM_GUIGameHouse.pas:1550-1569`).
- `:34` 2.3 The `wtAll` pair of offer and demand is invalid while `NotAcceptFlag[ware]`; only a finished store; it affects future assignments only, wares already in the store stay (`KM_HouseStore.pas:260-263`, `KM_HandLogistics.pas:1228-1231`).
- `:35` 2.4 A serf already carrying a ware without a target skips stores that have the flag set for it, are closed or TakeOut, or are destroyed, when looking for a fallback store (`KM_HandLogistics.pas:1859-1870`).
- `:36` 2.5 A store not in Delivery accepts nothing either (D6 already in code).
- `:41` 2.10 The store's `wtAll` demand is not removed by flags; flags are a filter in validation, not a removal of demand or offers.
- `:53` 3.7 A **new store inherits both flag arrays from the player's first living store at activation, once**; later changes in the first do not propagate (`KM_HouseStore.pas:52-67`, verified at read time).
- `:56` 3.10 The cheat pattern in `ToggleNotAcceptFlag` is debug: do not port.

Layout `docs/research/kam-remake/economy-house-panel-layout.md:82-83`: `Image_Store_NotAccept` 12x12, rxGui sprite 49, at
(dX+20, dY) of the cell, visible when `NotAcceptFlag[ware]` (the orange one is sprite 676 at (dX, dY), out of scope).

Added from Remake (reference only, read directly) **Observable**:
- `KM_GUIGameHouse.pas:341-359`: the store cell is a 32x36 flat button at dX = 2 + ((I-1) mod 5)*36, dY = 19 + ((I-1) div 5)*42 under the page at y=76. The red triangle is `TKMImage(Panel_HouseStore, dX+20, dY, 12, 12, 49)`, `Hitable := False` (clicks pass to the button), hint `Format(gResTexts[TX_HOUSE_DELIVERY_PROHIBITED_HINT], [ware title])`. The button's own hint is `TX_HOUSE_STORE_BARRACKS_WARE_HINT`.
- `KM_TextIDs.inc:1469`: `TX_HOUSE_DELIVERY_PROHIBITED_HINT = 1259; //Delivery of %s is prohibited` (1260 is the take-out one).
- `KM_GUIGameHouse.pas:1545-1569`: only a selected store; Shift + left sends the all-wares toggle, left alone the single toggle, right buttons the take-out flags. Visible state is read each refresh from the flag (`:1682`).
- `KM_HouseStore.pas:260-263`: `ShouldAbandonDeliveryTo(ware) = inherited or NotAcceptFlag[ware]`, the same hook as the closed mode, so a serf walking to the store, or at its door, abandons exactly as for a store switched to Closed (redirect of a carried piece; in our code `abandon()`).

Not in our research: whether the red triangle also hides under a count of 0 (it is drawn on the cell regardless of count in Remake `:352`, no count test); whether a toggle by a non-owner is blocked (Remake `House_StoreItemClickShift` has no owner check beyond the selection, our SetDeliveryMode style owner gate applies).

## 1. Where a store's demand and acceptance are decided

There is no `accepts`/`canAccept`. Demand is read at pairing and at the open of a delivery; at the door only the market is checked.

`src/sim/src/world.cpp:830-847` `World::openDemand` (the single demand read; `logistics.cpp:135`, `delivery_target.cpp:66,136,213`, `openDelivery`):
```cpp
    std::uint16_t World::openDemand(EntityId<House> id, std::uint8_t ware) const noexcept {
        const House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        // A Wood or Stone site demands only its build wares (L2), a store site no unlimited ware.
        if (house == nullptr || ware >= kWareCount) {
            return 0;
        }
        if (isStore(m_houseTypes, *house)) {
            return kUnlimitedDemand;
        }
```
`world.cpp:849-861` `openDelivery` returns `{}` when `openDemand(target, ware) == 0`, or both are stores, or `storeTarget && storeBarred(...)`.

`src/sim/src/logistics.cpp:132-142` (assignment pass; a store target is only filtered by `demand == 0`, mode, store-to-store and the arms bar):
```cpp
                        const std::uint16_t demand = openDemand(targetId, ware);
                        // D4: a house not in Delivery keeps its demands but gets no serf.
                        if (target.owner != owner || targetId == sourceId || demand == 0 ||
                            target.deliveryMode != DeliveryMode::Delivery || (storeSource && storeTarget) ||
                            (storeTarget && armsBarred && isArmsWare(m_wares, ware)) ||
                            !roadConnected(from, to)) {
                            return;
```
`logistics.cpp:154-156`: `if (isStockTarget(m_houseTypes, target)) { taken = remaining; }` (a store takes everything offered).

`src/sim/src/world.cpp:1388-1390` the arms bar: `bool World::storeBarred(owner, ware) const { return isArmsWare(m_wares, ware) && ownsBarracks(owner); }`; `ware_slot.hpp:49` `isStore`.

Everything that picks a store: `delivery_target.cpp:54-83` (`findNewTarget`, rounds 0 other house, 1 store in Delivery, 2 any store forced; the store rounds do NOT call `openDemand`), `:111-166` `findBetterTarget` (store target allowed, filter at `:134-139`), `:168-279` `takeOrderFrom` (filter at `:210-217`), `logistics.cpp:132-142`, `world.cpp:852-861` `openDelivery`.

`src/sim/src/delivery_target.cpp:59-70` (round filter in `findNewTarget`; `open` = Delivery mode; store rounds skip `openDemand`):
```cpp
            m_houses.forEachAlive([&](EntityId<House> id, const House& house) {
                const TilePos door{...};
                const bool open = house.deliveryMode == DeliveryMode::Delivery;
                // The store just closed may be the last resort itself, then forced (D6).
                if (house.owner != carrier.owner || (id == delivery.target && round < 2) ||
                    isStore(m_houseTypes, house) != stores || (stores && barred) || (round < 2 && !open) ||
                    (round == 2 && open) || (!stores && openDemand(id, delivery.ware) == 0) ||
                    !m_terrain.containsTile(door.x, door.y) ||
                    m_passability.walkConnectAt(door.x, door.y, Passability::Walk) != area) {
                    return;
                }
```
`delivery_target.cpp:134-139` (`findBetterTarget`, old target included):
```cpp
            if (house.owner != source.owner || house.deliveryMode != DeliveryMode::Delivery ||
                id == delivery.source || (storeSource && storeTarget) || (storeTarget && barred) ||
                importance > current || (!old && openDemand(id, delivery.ware) == 0) ||
                !roadConnected(from, door)) {
                return;
            }
```
`delivery_target.cpp:210-217` (`takeOrderFrom`): `house.deliveryMode != DeliveryMode::Delivery || openDemand(id, ware) == 0 || (storeSource && storeTarget) || (storeTarget && barred) || !roadConnected(...)`.

## 2. Abandon at the door and the redirect

`src/sim/src/deliver.cpp:77-92` the abandon lambda (before pickup the record just closes; a carried piece gets `findNewTarget`, a `?` and a `Rethink` pause; `forced` only when the new target is not in Delivery, i.e. the round 2 store):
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
            *task = DeliverTask{...};
        };
```
`deliver.cpp:173-193` the per-step refusal (a walking serf is stopped by `closed` and `overMax`; `forced` skips both):
```cpp
            const bool closed = !toSource && !task->forced && found != nullptr && !unit.insideHouse &&
                                found->deliveryMode != DeliveryMode::Delivery;
            const bool overMax = [&] { if (toSource || task->forced || found == nullptr || unit.insideHouse || ... maxGold ...) return false; ... }();
            if ((closed || overMax) && task->walking && std::holds_alternative<WalkAction>(unit.action)) {
                // The step under way ends first; retried while an exchange or a push holds the walk.
                static_cast<void>(abandonWalk(id));
                return;
            }
```
`deliver.cpp:206-213` (at the door): `if ((closed && unit.tile != door) || overMax) { abandon(); return; }` (a Closed target does NOT turn a serf away who is already on the door tile: it enters and hands over).
`deliver.cpp:222-228` the market door check, the shape a store flag check would copy:
```cpp
            if (unit.tile == door && !toSource && isMarket(m_houseTypes, *found) &&
                (found->marketAmount == 0 || found->marketFrom != delivery.ware)) {
                // M10: ... checked at the door, so a serf already inside when the trade stops still hands the piece over (to Out).
                abandon();
                return;
            }
```
`deliver.cpp:107-109` pickup at a store source: `--house.stock[ware]; --house.reserved[ware];`. Hand-over at `deliver.cpp:283-296` (InTarget; stock added by the target-type branch below it, not read).

## 3. House store state, command pattern, save and hash

`src/sim/include/kr/sim/house.hpp:109-113`: `std::array<std::uint16_t, kWareCount> stock{}; reserved{};` (store and barracks only). `:174-176` the mode fields. Append the flag after `modeAt` (`house.hpp:176`):
`std::array<bool, kWareCount> notAccept{}` or a bitmask; the visit at `house.hpp:266-271` is the last block:
```cpp
            ar.value(self.deliveryMode);
            ar.value(self.pendingMode);
            ar.value(self.modeAt);
            ar.check(self.deliveryMode <= DeliveryMode::TakeOut && ... (self.modeAt != 0 || self.pendingMode == self.deliveryMode));
```
`House::operator==` is defaulted (`house.hpp:178`), so the field joins equality automatically. Hash: the state hash is derived from the same `visit` (no separate `hashState` list found for house fields; the grep for `deliveryMode` outside `delivery_target.cpp` hit only `house.hpp`, `world.cpp:141,1116-1126`, `citizen_home.cpp:133`, `deliver.cpp`, `logistics.cpp`, game files), so one `visit` line covers save and hash.

Save version: `src/sim/include/kr/sim/world_save.hpp:20` `kWorldSaveVersion = 63`; `tests/sim/world_save_test.cpp:313` last row `SaveVersion{63, 0x44C0'9948'9AAD'F2EEULL}, // DeliverTask forced (...D6)`; the fingerprint test (`:1139-1151`) fails until a row 64 with the new fingerprint is appended (never edit an old row).

World validity check pattern, `src/sim/src/world.cpp:134-145` (add: a flag only on a type with `accepts == Any` i.e. store):
```cpp
                valid = valid && (types.types[house.type].accepts != data::HouseAccepts::None ||
                                  types.types[house.type].market || none(house.stock));
                valid = valid &&
                        ((house.buildState == BuildState::Done && types.types[house.type].acceptsWares()) ||
                         (house.deliveryMode == DeliveryMode::Delivery && ... && house.modeAt == 0));
```

Command pattern (`SetDeliveryMode`, slice 6a):
- `src/sim/include/kr/sim/command.hpp:198-204` the struct; `:208-213` the variant (append only, the index is the codec's):
```cpp
    struct SetDeliveryMode { EntityId<House> house; DeliveryMode mode = DeliveryMode::Delivery; };
    using Command = std::variant<..., SetMarketWares, SetMarketAmount, SetDeliveryMode>;
```
- `src/sim/src/command_codec.cpp:127-130`:
```cpp
            } else if constexpr (std::is_same_v<T, SetDeliveryMode>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.mode);
                ar.check(command.mode <= DeliveryMode::TakeOut);
```
(the `SetMarketWares` entry at `:118-123` checks `command.ware < kWareCount` with `ar.check`; the final `else` is `static_assert(kAlwaysFalse<T>)`, so a missing entry fails to compile.)
- `src/sim/src/world.cpp:29-43` `kNeedsHand` list: append `|| std::is_same_v<T, SetStoreAccept>`.
- `src/sim/include/kr/sim/world.hpp:624` `void apply(std::uint8_t hand, const SetDeliveryMode& command);` (add the new overload next to it).
- Gate, `src/sim/src/world.cpp:1110-1118`:
```cpp
    void World::apply(std::uint8_t hand, const SetDeliveryMode& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            !m_houseTypes.types[house->type].acceptsWares() || command.mode > DeliveryMode::Closed) {
            return;
        }
        house->pendingMode = command.mode;
        house->modeAt = m_tick + kDeliveryModeDelay;
    }
```
A flag change is immediate in Remake (no 10-tick delay; only the delivery mode has `UPDATE_DELIVERY_MODE_DELAY`, research 2.5); set `m_logisticsDirty = true` as `updateDeliveryMode` does at `world.cpp:1127`.

## 4. Store page, model and the click path

Model build (sim state to UI), `src/game/src/house_panel.cpp:239-251`:
```cpp
        if (types[placed->type].accepts == data::HouseAccepts::Any) {
            // The grid follows the ware ids here, which is the order of Remake's STORE_RES_ORDER.
            for (std::size_t ware = 0; ware < wares.types.size() && ware < placed->stock.size(); ++ware) {
                const std::uint32_t count = placed->stock[ware];
                const data::WareDefinition& definition = wares.types[ware];
                model.store.push_back(
                    {.icon = definition.icon,
                     .counter = storeCounter(count),
                     .hint = count == 0 ? std::string()
                                        : std::to_string(count) + " " + texts.text(definition.nameText)});
            }
            return model;
        }
```
The page is shown to non-owners too (the repair and delivery model fields are gated by `placed->owner == localHand`, `:226-231`). Add a `bool notAccept` and a hint to `StoreCell` (`src/ui/include/kr/ui/house_panel.hpp:31-35`: `icon`, `counter`, `hint`; the same struct is the market cell, so the market leaves it false).

`src/ui/include/kr/ui/house_panel.hpp:157-175` `HouseAction` (append e.g. `StoreWare`, slot = ware id; `MarketWare` is the shape), `:178-181` `HousePanelAction { action; slot; }`, `:249-254` `Cell { panel, bevel, image, label }`, `:273` `std::array<Cell, kStoreCellCount> m_cells`.

Build of the 28 cells, `src/ui/src/house_panel.cpp:262-271` (the red triangle goes here as a 12x12 icon at (20, 0) of the cell, 12x12, sprite 49, created after `image` so it lies on top, and not hit-testable as in Remake `Hitable := False`; check `addIcon` at `house_panel.cpp:148-190` is non-hitable before relying on it):
```cpp
        for (std::size_t i = 0; i < m_cells.size(); ++i) {
            Cell& cell = m_cells[i];
            cell.panel = tree.addPanel(gridBox(kCellGrid, i), m_page);
            tree.control(cell.panel).visible = false;
            // TKMButtonFlat: its bevel and 0x40 hover veil lie under the icon and the counter.
            cell.bevel = tree.addFlatButton({0, 0, kCellWidth, kCellHeight}, render::kNoUiSprite, cell.panel);
            cell.image = addIcon(tree, {0, -kCellIconLift, kCellWidth, kCellHeight}, cell.panel);
            cell.label = tree.addLabel({0, kCounterTop, kCellWidth, 14}, {}, FontId::Game, cell.panel, TextAlign::Center);
        }
```
Apply per frame, `house_panel.cpp:587-597` (set the triangle's `visible` and sprite `iconOf(tree, 49)` from `data.notAccept`; `iconOf` takes a GUI.rxx number, `:148`).
`actionOf`, `house_panel.cpp:645-649` (the pattern for a per-ware cell; the store cells have none today, so an unhandled click on a store cell returns `nullopt`):
```cpp
        for (std::size_t ware = 0; ware < m_marketWares.size(); ++ware) {
            if (click.control == m_marketWares[ware].bevel) {
                return HousePanelAction{HouseAction::MarketWare, static_cast<std::uint8_t>(ware)};
            }
        }
```
`src/game/include/kr/game/panel_ui.hpp:29-36` `HouseClick { action; shift; slot; button; alt; ctrl; }`, so the button and Shift reach the game layer already.

Issuing from the panel, `src/game/src/game_input.cpp:254-271` and `:281-287` (loop over `update.house`; owner check first; both patterns):
```cpp
        for (const HouseClick& click : update.house) {
            const sim::House* house = session.world().houses().get(m_house);
            if (house == nullptr || house->owner != m_options.localHand) { continue; }
            ...
            if (click.action == ui::HouseAction::CycleDelivery) {
                const sim::DeliveryMode next = house->pendingMode == sim::DeliveryMode::Delivery ? ... Closed : Delivery;
                session.enqueue(m_options.localHand, sim::SetDeliveryMode{m_house, next});
                continue;
            }
            if (click.action == ui::HouseAction::MarketWare) {
                const bool to = click.button == platform::MouseButton::Right;
                session.enqueue(m_options.localHand, sim::SetMarketWares{m_house, side, click.slot});
                continue;
            }
```
For the Shift variant the issuing side can compute the target state from the clicked ware (`!house->notAccept[ware]` for all) and send one command with an `all` flag, or the sim command carries `accept` and `all`; Remake sends a toggle and the server inverts (a stale-state race in MP; sending the absolute state is deterministic either way).

## 5. Stop asking or reject at pairing (item 4)

Remake keeps the demand and filters it in validation (research 2.3, 2.10: "flags are a filter, not a removal of demand"), and also at the door (`ShouldAbandonDeliveryTo`). Our store has no demand to remove: `openDemand` returns the constant for every ware. The cheapest faithful shape is one predicate, e.g. `storeRefuses(house, ware)` = `house.notAccept[ware]` for a store, used (a) inside `openDemand`'s store branch (returns 0: covers `logistics.cpp:135`, `findBetterTarget` for a new target, `takeOrderFrom`, `openDelivery`), (b) in `findNewTarget` rounds 1 and 2 (they do not call `openDemand` for stores), (c) `findBetterTarget`'s `old` target (it skips the `openDemand` check for the old target, `:136`), and (d) the `closed`/`overMax`/door checks in `deliver.cpp:173-213` so a serf walking to or standing at the door turns back. Remake keeps the flag out of the `forced` any-store fallback (`KM_HandLogistics.pas:1859-1870` skips flagged stores), unlike our round 2 (D6 forces a Closed store as last resort, `delivery_target.cpp:63-66`); a flagged store should be skipped in round 2 too, or a piece may be forced into a store that refuses it.

Wares already stored stay (research 2.3): no change to `stock`/`offeredWares`. Queued deliveries are not cancelled: open ones are re-evaluated at the next pass because `openDelivery` and the pairing read `openDemand`; booked ones (record exists, serf walking) end through the abandon path in section 2.

## Findings for the implementer

1. Spec lists `delivery_target.cpp` but the flag must also be read in `world.cpp` (`openDemand`) and `deliver.cpp` (walk and door), and the panel in `src/ui/src/house_panel.cpp` plus `src/ui/include/kr/ui/house_panel.hpp`; the 250-line estimate is low if the Shift-all toggle and a test are included.
2. `storeBarred` and the flag both bar a store; `openDelivery` shows the shape.
3. D6 round 2 (any store, forced, `delivery_target.cpp:55-66`) conflicts with the flag unless flagged stores are excluded there (Remake excludes them).
4. Store-to-store is already barred everywhere, so the flag never matters for a store source.
5. Inheritance from the first store (research 3.7) belongs to the creation path of a finished store; where it hooks in was not mapped (find the house activation in `world.cpp`; not in this slice's row, decide with the owner whether to add).
6. Hint id 1259 ("Delivery of %s is prohibited"): not verified that `data::LocalizedTexts` carries id 1259; check before using. The row says the triangle's own hint, in Remake the triangle is non-hitable so the cell button's hint wins; our cell hint is "N Title" (empty at 0), so the hint of the triangle may be unreachable (Remake has the same).
