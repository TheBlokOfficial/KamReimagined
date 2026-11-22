Commit 7572d43

# G5 slices 6a and 6b: code map

Line numbers are those of `main` at 7572d43. The spec's own line references are stale: the tick is now `world.cpp:1833-1899`
(spec says 1794-1826), the pass is at `world.cpp:1880` (spec 1841) and `m_logisticsDirty` is at `world.hpp:804` and
`world.hpp:1252` (spec 765).

## 1. Spec extract

Source: `docs/design/economy-g5-market-panel.md`.

**Tick order** (line 26): Verified in `World::tick` (`world.cpp:1794-1826`): regeneration, trees and fields, groups, units, houses,
schools, projectiles, then the commands of the tick, then the sweep. Commands therefore apply after the units and houses
of tick c and are first seen by them at c+1, exactly Remake's order (HP "Gaps closed"). The panel still shows a
command's value at once (the UI keeps the clicked value until the sim value applies, as in G4 §4).

| # | Element | Design | Type |
|---|---|---|---|
| D1 | Button | 30 × 30 at (0, 42) on every complete own house of a type that accepts wares (store, barracks, school, market, town hall, houses with inputs), hint 153. Icon by the pending mode: Delivery 37, Closed 38, TakeOut 664. LMB cycles Delivery, Closed, TakeOut, RMB reverses (HP 1.1, 1.2, 1.4). TakeOut is pending the owner (§9 question 9): until decided the cycle has Delivery and Closed only | Observable |
| D2 | Command | `SetDeliveryMode{house, mode}`: sets `pendingMode` and `modeAt = c + 10` (`UPDATE_DELIVERY_MODE_DELAY`); a second click overwrites both and restarts the timer (HP 1.7). The panel icon follows `pendingMode` at once. Gate: own hand, complete house of a type with the button | Observable |
| D3 | Flip | In `updateHouses` of tick `modeAt` (after `updateUnits`, as in Remake) the real mode becomes `pendingMode`; leaving TakeOut first removes its offers, entering it offers the stock (HP 1.9, 1.13). The same mode as before does nothing. Serfs see the new mode from `c + 11`, except a store or barracks as source (D6). Our tick order gives this without extra code (Tick order above) | Internal |
| D4 | Closed or TakeOut | Real mode not Delivery: the demands of the house are rejected by the pairing, so no new serf is assigned; queued demands and stock stay, the house keeps working, outputs are offered as usual (HP 1.11, 1.15). Returning to Delivery re-requests nothing: the queued demands become pairable at the next pass. Our pairing does not run every tick: it runs when `m_logisticsDirty` is set by a change or in the every-tick test mode (`world.hpp:765`, `world.cpp:1841`), so the flip at `c + 10` must set the dirty flag, and the pass runs after the houses of the tick, so the returned house is paired in the pass of `c + 10` (a serf walks from `c + 11`). Remake's restart cadence was not traced; the check is the owner's feel in the game after slice 6b | Observable |

Slice rows (`§8`, lines 240-241):

| # | Goal | Files (main) | Lines | After | Owner checks in game |
|---|---|---|---|---|---|
| 6a | Delivery mode, sim: `SetDeliveryMode` with codec and gate, `pendingMode`, `modeAt`, flip with the dirty flag, pairing rejection (D2-D4) | `house.hpp`, `command.hpp`, `command_codec.cpp`, `world.cpp`, `logistics.cpp` | 220 | 2b | with 6b |
| 6b | Delivery mode, button and icon cycling (D1) | `game/house_panel.cpp`, `ui/house_panel.cpp` | 120 | 6a | click the button: after 1 s a house stops receiving wares |

Tick sequence, mode change (line 156): c = click tick, applied after the houses of tick c: c `pendingMode` and `modeAt` set,
the icon changes; c+1 to c+10 the real mode is unchanged, deliveries to the house go on, but a serf at a store or barracks as
the source already sees `pendingMode` from c+1 (D6); c+10 the house flips in `updateHouses` after the units moved,
TakeOut offers appear on the same tick and the pairing of that tick (after the houses) uses the new mode; c+11 the serfs
see it.

## 2. House fields, visit, save version

`src/sim/include/kr/sim/house.hpp:153-166` (market fields, last in the struct; `repair` is at :123):

```cpp
        // Market (economy-g5-market-panel.md M5): ... SetMarketAmount. World checks that only a type with `market` holds any.
        std::uint8_t marketFrom = kNoWare;
        std::uint8_t marketTo = kNoWare;
        std::uint16_t marketAmount = 0;
        std::array<std::uint16_t, kWareCount> marketOut{};
        std::array<std::uint16_t, kWareCount> marketOutReserved{};
        std::uint8_t marketInFlight = 0;

        friend bool operator==(const House&, const House&) = default;
```

`house.hpp:168-170` and the tail `:240-255`. One `visit` serves save, load and hash: `World::hashState` is
`visit(HashArchive, *this)` (`world.cpp:2220-2223`), so a field added to `House::visit` is saved and hashed.

```cpp
        template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
            ar.value(self.type);  ... (field by field, `ar.value(x)`, `ar.check(cond)` for ranges)
            ar.value(self.marketAmount);
            ar.check(self.marketAmount <= kMaxMarketAmount &&
                     (self.marketAmount == 0 || (self.marketFrom != kNoWare && self.marketTo != kNoWare)));
            for (std::size_t ware = 0; ware < kWareCount; ++ware) {
                ar.value(self.marketOut[ware]);
                ar.value(self.marketOutReserved[ware]);
                ar.check(self.marketOutReserved[ware] <= self.marketOut[ware]);
            }
            ar.value(self.marketInFlight);
        }
```

Save version: `src/sim/include/kr/sim/world_save.hpp:20`: `inline constexpr std::uint32_t kWorldSaveVersion = 61;`
(a mismatch is UnsupportedVersion, no migration; `world_save.cpp:18,27`).

Per-house validity checks live in the world's visit, `world.cpp:120-148` (for example `:135-137` demands that market
fields are empty on a non-market). A new invariant (for example "`modeAt == 0` when `pendingMode == deliveryMode`", and a
real or pending mode other than Delivery only on a type with the button) belongs next to them:

```cpp
                valid = valid && (types.types[house.type].market ||
                                  (house.marketFrom == kNoWare && house.marketTo == kNoWare &&
                                   house.marketAmount == 0 && none(house.marketOut)));
```

## 3. Command template (market)

`command.hpp:181-205` (alternatives are only appended; the index is part of the codec):

```cpp
    enum class MarketSide : std::uint8_t { From, To };
    struct SetMarketWares { EntityId<House> house; MarketSide side = MarketSide::From; std::uint8_t ware = 0; };
    struct SetMarketAmount { EntityId<House> house; std::int16_t delta = 0; };
    using Command =
        std::variant<SetVertexHeight, ..., SetRallyPoint, OrderGroupFeed, SetMarketWares, SetMarketAmount>;
```

Codec `command_codec.cpp:118-130` (one `visitCommand` branch per alternative, `static_assert` otherwise; enum members are
written with `ar.value` and range-checked with `ar.check`):

```cpp
            } else if constexpr (std::is_same_v<T, SetMarketWares>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.side);
                ar.value(command.ware);
                ar.check(command.side <= MarketSide::To);
                ar.check(command.ware < kWareCount || command.ware == kNoWare);
            } else if constexpr (std::is_same_v<T, SetMarketAmount>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.delta);
            } else {
                static_assert(kAlwaysFalse<T>, "visitCommand: a Command alternative without an encoding");
```

World side, three places:

1. `world.cpp:30-42`: `kNeedsHand<T>` is a `||` list of command types that get the issuing hand; the last line is
   `std::is_same_v<T, SetMarketWares> || std::is_same_v<T, SetMarketAmount>;`. A hand command not in the list is called
   as `apply(c, dirty)` and fails to compile.
2. `world.hpp:620-624`: `void apply(std::uint8_t hand, const SetMarketWares& command);` declarations.
3. Gate and apply, `market.cpp:41-49` (gate helper), `:141-155` (apply):

```cpp
    House* World::marketOf(std::uint8_t hand, EntityId<House> id) noexcept {
        House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            !m_houseTypes.types[house->type].market || m_marketRatios.wareKeys.empty()) {
            return nullptr;
        }
        return house;
    }
    void World::apply(std::uint8_t hand, const SetMarketWares& command) {
        House* house = marketOf(hand, command.house);
        if (house == nullptr || ...) { return; }
        ...
        m_logisticsDirty = true;
    }
```

The command is dispatched in `World::tick` at `world.cpp:1854-1865` (after `updateHouses`, so `m_tick` equals c while
applying). The older, simpler template (`SetRepair`) is `world.cpp:1087-1098`: `setRepair(hand, id, on)` checks only
`alive` and `owner == hand`, and `apply` calls it. There is no "own complete house" helper for non-market houses;
`SetDeliveryMode` needs a gate of its own (owner, `buildState == Done`, type has the button).

Scenario orders are a separate vocabulary slice (9a); `game/scenario.cpp:795-881` shows where they are built from
`sim::` commands. Out of 6a.

## 4. updateHouses, the dirty flag, the pass

`src/sim/src/citizen_home.cpp:91-108` (the only `updateHouses`; it is the unstaffed-house message check):

```cpp
    void World::updateHouses() {
        m_houses.forEachAlive([this](EntityId<House> id, House& house) {
            // A construction site has no workplace yet, so it cannot be unstaffed.
            if (house.buildState != BuildState::Done || house.type >= m_houseEconomy.size() ||
                !m_houseEconomy[house.type].worker.has_value()) {
                return;
            }
            ... unstaffedTicks / HouseUnstaffed event ...
        });
    }
```

Caution: it returns early for every house without a worker (store, market, school, town hall, inn), so the flip cannot
go below that `return`; it must come first in the lambda, or be its own pass called next to it.

`World::tick`, `world.cpp:1849-1883` (the order the flip relies on):

```cpp
        updateGroups();
        updateUnits();
        updateHouses();
        updateSchools();
        updateProjectiles();
        for (const IssuedCommand& issued : m_pending) { ... apply(hand, c) ... }
        m_pending.clear();
        ...
        updateBuilderAssignment();
        if (logisticsDue()) {
            updateLogistics();
            m_logisticsDirty = false;
        }
```

`world.hpp:804`: `[[nodiscard]] bool logisticsDue() const noexcept { return m_logisticsDirty || m_logisticsEveryTick; }`.
`world.hpp:1250-1253`: `bool m_logisticsDirty = true;` (not saved or hashed; a loaded world starts dirty).
Setting it is one line, `m_logisticsDirty = true;` (about 25 sites, for example `market.cpp:154`). `updateHouses`
runs before the pass of the same tick, so a flip there with the flag set is paired in the pass of c+10, as D4 wants.

## 5. Pairing

`openDemand` is the single read of a house's demand: `world.cpp:820-837`.

```cpp
    std::uint16_t World::openDemand(EntityId<House> id, std::uint8_t ware) const noexcept {
        const House* house = m_houses.isAlive(id) ? m_houses.get(id) : nullptr;
        if (house == nullptr || ware >= kWareCount) { return 0; }
        if (isStore(m_houseTypes, *house)) { return kUnlimitedDemand; }
        if (sim::isBarracks(m_houseTypes, *house)) { return isArmsWare(m_wares, ware) ? kUnlimitedDemand : std::uint16_t{0}; }
        if (isMarket(m_houseTypes, *house)) { return marketDemand(*house, ware); }
        const std::size_t slot = inputSlot(m_houseEconomy, m_buildWares, *house, ware);
        return slot < data::kHouseWareSlots ? house->openDemand[slot] : std::uint16_t{0};
    }
```

The pass, `logistics.cpp:119-179`: per source house, per ware with an offer, over every target house (`targetId` is the
house id, so the demand knows its house directly):

```cpp
                    m_houses.forEachAlive([&](EntityId<House> targetId, const House& target) {
                        const TilePos to = doorOf(target);
                        const bool storeTarget = isStore(m_houseTypes, target);
                        const std::uint16_t demand = openDemand(targetId, ware);
                        if (target.owner != owner || targetId == sourceId || demand == 0 ||
                            (storeSource && storeTarget) ||
                            (storeTarget && armsBarred && isArmsWare(m_wares, ware)) ||
                            !roadConnected(from, to)) {
                            return;
                        }
```

The `open` re-check inside the pass (`logistics.cpp:43-48`) also calls `openDemand(pair.target, pair.ware)`.

Other callers of `openDemand`: `world.cpp:842` (`openDelivery`, creates the delivery record),
`delivery_target.cpp:63` (`findNewTarget`, redirect of a carrying serf), `:132` (`findBetterTarget`, at pickup), `:207`
(`takeOrderFrom`). `deliver.cpp` does not call it (a serf at the door delivers; D6 "always delivers" holds).

Hook choice. Rejecting inside `openDemand` (return 0 when the house's real mode is not Delivery) is one line and covers
the pass, `openDelivery`, redirects and better-target at once; it leaves `house.openDemand[]` and `stock` untouched, so D4
"queued demands stay, returning to Delivery re-requests nothing" holds by construction. A check only at
`logistics.cpp:136` would leave `openDelivery` and the redirect paths paired to a closed house (those belong to slice 7,
D6, so the choice between the two is a decision for the implementer: the narrower is the pass only). `openDemand` is
`const` and `noexcept`, and `House::deliveryMode` is a plain field read, so the change fits.

## 6. Which houses accept wares

No predicate exists. What exists:

- `data::HouseTypeDefinition` (`data/house_types.hpp:98-123`): `accepts` (`HouseAccepts::None/Any/Arms`, :77, :115),
  `market` (:114), `inputs` (:108), `trains`, `equips`.
- `sim/src/ware_slot.hpp:49-74`: `isStore` (accepts Any, Done), `isBarracks` (accepts Arms, Done), `isStockTarget`
  (either), `isMarket` (market, Done), `usesDemandSlot`.
- `world.cpp:780`: `std::min(m_houseEconomy[house.type].inputs.size(), data::kHouseWareSlots)` is the count of input
  slots of an economy row (same data as `inputs`).

From `assets_src/houses/houses.json`: store `"accepts": "any"` (id 11), barracks `"accepts": "arms"` (21), marketplace
`"market": true` (28), school `inputs: ["gold"]` (13), town hall `inputs: ["gold"]` (18), inn has four inputs (26);
quarry, vineyard have `inputs: []`. So "a type that accepts wares" is exactly
`accepts != None || market || !inputs.empty()` over `HouseTypeDefinition`, which matches the spec's list with no hand-kept
table. Spec X3 proposes a `houses.json` flag instead; the derived predicate gives the same set today, so a flag is not
needed for 6a/6b (a design choice for the orchestrator). A construction site must be excluded (`buildState == Done`).

## 7. UI

Layout. `ui/src/house_panel.cpp` builds every control once in the `HousePanel(UiTree&)` constructor and shows or hides
them in `apply`. Repair button as the template (all coordinates are in page coordinates, GUI sprite ids from GUI.rxx):

`ui/src/house_panel.cpp:62-65`:

```cpp
        constexpr Box kRepairBox{30, 42, 30, 30};
        constexpr std::int32_t kRepairOnIcon = 39; // GUI.rxx
        constexpr std::int32_t kRepairOffIcon = 40;
        constexpr std::uint32_t kRepairHintText = 155;
```

Create, `:168`: `m_repair = tree.addButton(kRepairBox, render::kNoUiSprite, m_page);` (member `ControlId m_repair` at
`ui/house_panel.hpp:214`). Show, `:353-358`:

```cpp
        Control& repair = tree.control(m_repair);
        repair.visible = model->repair.has_value() && !confirm;
        if (model->repair) {
            repair.sprite = iconOf(tree, *model->repair ? kRepairOnIcon : kRepairOffIcon);
            repair.hint = texts.text(kRepairHintText);
        }
```

Click to action, `:590-592`: `if (click.control == m_repair) { return HousePanelAction{HouseAction::ToggleRepair}; }`.
So the icon convention is: a plain GUI.rxx index passed to `iconOf(tree, index)`, hint is `texts.text(id)`. Icons 37 and 38
and hint 153 follow the same convention (`kDeliveryBox{0, 42, 30, 30}`, `kDeliveryIcons{37, 38, 664}`, hint 153); icon 664 is
used by the site page already as an `iconOf` argument range (`kWoodIcon = 655`, `kStoneIcon = 654`).

Model and action enums, `ui/house_panel.hpp`:

- `:127-152` `HousePanelModel`: `std::optional<bool> repair;` at :149 ("none: no button"). A delivery-mode field is added
  the same way (for example `std::optional<std::uint8_t> deliveryMode;`, none = no button).
- `:155-171` `enum class HouseAction` (append a `CycleDelivery`; it ends with `MarketPlus`).
- `:174-177` `HousePanelAction{action, slot}`.

Click to input, `game/include/kr/game/panel_ui.hpp:29-36` `HouseClick{action, shift, slot, button, alt, ctrl}`;
`game/src/panel_ui.cpp:160-167` copies `click.button` into it, so RMB is available (the market ware cells already use it).
The command is issued in `game/src/game_input.cpp:254-262`:

```cpp
        for (const HouseClick& click : update.house) {
            const sim::House* house = session.world().houses().get(m_house);
            if (house == nullptr || house->owner != m_options.localHand) { continue; }
            if (click.action == ui::HouseAction::ToggleRepair) {
                session.enqueue(m_options.localHand, sim::SetRepair{m_house, !house->repair});
                continue;
            }
            ... MarketMinus/Plus -> SetMarketAmount; MarketWare: `click.button == platform::MouseButton::Right`
```

So the new branch computes the next mode from `house->pendingMode` (read from the sim, so "the panel follows
`pendingMode` at once" needs no UI state: the sim state changes at c, one tick after the click, which is the same frame
for a 60 Hz UI or a frame later; spec's "UI keeps the clicked value until the sim applies" would need extra state).

Model build, `game/src/house_panel.cpp:183-235` `housePanelModel`. The repair flag is set at :226-228 for the own
house, before the market early-return (:232-235) and the store early-return (:236-248), so a delivery-mode field set
next to it is shown on every page:

```cpp
        if (placed->owner == localHand) {
            model.repair = placed->repair;
        }
        ...
        if (types[placed->type].market) { model.market = marketPage(...); return model; }
        if (types[placed->type].accepts == data::HouseAccepts::Any) { ... return model; }
```

The site page returns at :204-225 before this, so a construction site gets no button without extra code.

## 8. Findings and conflicts

- Nothing for delivery mode exists in the code (grep: no `deliveryMode`, `pendingMode`, `modeAt`, `DeliveryMode`).
- `updateHouses` skips houses without a worker (store, market, school, town hall, inn, barracks types with
  `worker.has_value()` aside), so the flip must be placed before that early return or in a separate pass. Spec D3's "in
  `updateHouses`" works if so.
- Spec line references in D4 are stale (see top).
- The spec's "TakeOut offers appear on the same tick" is slice 8b; 6a needs only Delivery and Closed with a plain flip.
- The pairing-rejection point `openDemand` is shared with the redirect and pickup paths (`delivery_target.cpp`), which are
  slice 7 (D6). Rejecting in `openDemand` would pull some D6 behaviour into 6a; rejecting at `logistics.cpp:136` plus
  the `open` lambda (:43-48) keeps 6a narrow. Either meets D4.
- A flip with `modeAt` should compare `m_tick >= modeAt` (not `==`), so a loaded or odd state cannot skip the flip;
  `m_tick` is incremented at the start of `tick()` (`world.cpp:1834`), so a command applied in tick c with
  `modeAt = m_tick + 10` flips when `updateHouses` runs in tick c+10.
- Save: `House::visit` and `kWorldSaveVersion` 61 to 62; the world's per-house validity block (`world.cpp:120-148`) gets
  the invariants.
