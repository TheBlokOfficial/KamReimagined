# ADR-0023 slice 6 map

Pinned to commit 058f6ac (main). Line numbers are from that tree.

## 1. Definitions (`src/sim/src/ware_slot.hpp:48-86`)

`ware_slot.hpp` is under `src/sim/src/`, not in `include/`. `deliveryKind` and the single-kind predicates are inline there and take `const data::HouseTypeTable&`.

```cpp
enum class DeliveryKind : std::uint8_t { Slots, Store, Barracks, Market };

[[nodiscard]] inline DeliveryKind deliveryKind(const data::HouseTypeTable& types, const House& house) noexcept {
    const data::HouseTypeDefinition& type = types.types[house.type];
    return house.buildState != BuildState::Done       ? DeliveryKind::Slots
           : type.accepts == data::HouseAccepts::Any  ? DeliveryKind::Store
           : type.accepts == data::HouseAccepts::Arms ? DeliveryKind::Barracks
           : type.market                              ? DeliveryKind::Market
                                                      : DeliveryKind::Slots;
}
// Single-kind tests for the callers not on deliveryKind yet; ADR-0023 slices 4-6 remove them.
isStore(types, house)        == (deliveryKind == Store)
isBarracks(types, house)     == (deliveryKind == Barracks)
isStockTarget(types, house)  == isStore || isBarracks
isMarket(types, house)       == (deliveryKind == Market)
usesDemandSlot(types, house) == (deliveryKind == Slots)      // :84-86
refusesInputs(types, house)  == Done && type.inputToggle     // :79-81
isArmsWare(wares, ware)      // group == Arms, :89
```

`stockPairAllowed` is a World member, not a free function (`src/sim/src/world.cpp:789-796`; declared `world.hpp:789`). A second, different `World::isBarracks(const House&)` is at `world.cpp:771-773`. It tests `!equips.empty()` and ignores build state.

```cpp
bool World::stockPairAllowed(const House& source, const House& target, std::uint8_t ware,
                             DeliveryMode mode) const noexcept {
    const bool evacuates = mode == DeliveryMode::TakeOut && ware < kWareCount && !source.notTakeOut[ware];
    if (sim::isBarracks(m_houseTypes, source)) {
        return isMarket(m_houseTypes, target) || (evacuates && isStockTarget(m_houseTypes, target));
    }
    return !isStore(m_houseTypes, source) || !isStore(m_houseTypes, target) || evacuates;
}
```

Callers (all use `source.deliveryMode`): `delivery_target.cpp:148,247`, `logistics.cpp:147`, `world.cpp:477`, `deliver.cpp:213`.

## 2. Load validation and restated ladders

### Pair check (`src/sim/src/world_check.cpp:301-308`)

```cpp
// L20: a piece in hand needs no source, and has no target while its carrier rethinks; it may go
// to any store, its own source too. A store or barracks evacuation (D5) stays valid until its
// serf sees the source leave TakeOut, so only the pairs no mode allows are invalid.
const bool pairValid =
    delivery.pickedUp || (source != nullptr && !delivery.targetUnit.empty()) ||
    (source != nullptr && target != nullptr && delivery.source != delivery.target &&
     (!sim::isBarracks(m_houseTypes, *source) || isMarket(m_houseTypes, *target) ||
      isStockTarget(m_houseTypes, *target)));
```

Today's restated rule:
- A barracks source may go to a market or a store/barracks target.
- Every other source may go to any target.
- Source and target must differ.
- There is no store-to-store rule. A store-to-store record stays valid whatever the mode.

### Recount in `deliveriesMatchHouses` (`world_check.cpp:272-379`)

- `:319-331`, source side: `isStockTarget(*source)` adds to `stock`. Else `isMarket(*source)` adds to `marketOut`. Else a slot test via `wareSlot(...)` for out, then in.
- `:336`, `sim::isBarracks(*target) && !isArmsWare(...)` makes the save invalid.
- `:340-348`, target side: `isMarket(*target)` counts `marketInFlight`. Else `usesDemandSlot(*target)` with `inputSlot` counts `inTransit`, or is invalid if there is no slot.
- `:358-364`, per house: `isMarket(house)` switches the reserved/marketOut comparison.

### House validation (`world_check.cpp:87-113`)

```cpp
valid = valid && (types.types[house.type].accepts != data::HouseAccepts::None ||
                  types.types[house.type].market || none(house.stock));       // :87-88
valid = valid && ((house.buildState == BuildState::Done && types.types[house.type].acceptsWares()) ||
                  (house.deliveryMode == DeliveryMode::Delivery &&
                   house.pendingMode == DeliveryMode::Delivery && house.modeAt == 0));   // :92-95
// refusesOnlyInputs lambda :97-107 (notAccept[w] only if refusesInputs && wareSlot(in) < kHouseWareSlots)
valid = valid && (isStockTarget(types, house) || (refusesOnlyInputs() && none(house.notTakeOut))) &&
        (isBarracks(types, house) || !house.notAcceptRecruit);                // :108-110
for (ware...) valid = valid && (isBarracks(types, house) || house.reserved[ware] <= house.stock[ware]); // :112-114
```

### `world_commands.cpp` (rights)

- `:40-49` SetHouseAccept: `refusesInputs` branch (armor workshop, per input, no `all`).
- `:50` `if (!isStockTarget(...)) return;`
- `:53-57` `barracks = sim::isBarracks(...)`, and a non-arms ware is rejected for a barracks.
- `:59-67` `all` loops over wares with `!barracks || isArmsWare`.
- `:73` SetHouseTakeOut: `!isStockTarget`.
- `:77-87` the same barracks arms-only restriction. It sets `notTakeOut[ware] = !allow`.
- `:93` SetBarracksRecruitAccept uses `sim::isBarracks`.
- `:104` SetClosedForWorker uses `sim::isBarracks`.

No `refusableWares` and no `pairPossible` exist anywhere in `src`. They appear only in docs.

Other `isBarracks` and `isStore` users outside slice 6 (not listed in the brief): `world_save.cpp:308`, `world_houses.cpp:84,88`, `deliver.cpp:108`, `delivery_target.cpp:71,130,140,201,244`, `logistics.cpp:132,142`, `world.cpp:478`, `barracks.cpp`. The `:78-107` hits are `World::isBarracks`.

## 3. The test (`tests/sim/world_save_test.cpp:1500-1554`)

```cpp
TEST_CASE("loadWorld lets a barracks hold and be delivered arms only (load validation 4)", "[sim][save]") {
    using kr::sim::Delivery;
    using kr::sim::House;
    const auto barracksWorld = [] {
        kr::data::HouseTypeTable types = houseTypes();
        types.types[0].accepts = kr::data::HouseAccepts::Any;
        types.types.push_back(types.types[0]);
        types.types[1].id = 1;
        types.types[1].key = "barracks";
        types.types[1].accepts = kr::data::HouseAccepts::Arms;
        kr::data::WareTable wares;
        wares.types = {{.id = 0, .key = "timber"},
                       {.id = 1, .key = "sword", .group = kr::data::WareGroup::Arms}};
        return World(Terrain(16, 16), kSeed, std::move(types), unitDefinitions(), passabilityRules(),
                     treeRules(), std::vector<kr::data::HouseEconomy>(2), {}, wares);
    };
    World world = barracksWorld();
    const EntityId<House> store = world.insertBuiltHouse(0, 0, 14, 14);
    const EntityId<House> barracks = world.insertBuiltHouse(1, 0, 6, 6);
    REQUIRE_FALSE(store.empty());
    REQUIRE_FALSE(barracks.empty());
    REQUIRE(world.addStoreWares(store, 0, 1));
    REQUIRE(world.addStoreWares(store, 1, 1));
    const EntityId<Delivery> delivery = world.openDelivery(store, 1, barracks); // a sword for the barracks
    REQUIRE_FALSE(delivery.empty());
    const std::vector<std::byte> saved = kr::sim::saveWorld(world);
    World loaded = barracksWorld();
    REQUIRE(kr::sim::loadWorld(saved, loaded) == ReadError::None);

    const auto patched = [&](const std::vector<std::byte>& from, const std::vector<std::byte>& to) {
        return loadPatched(saved, from, to, barracksWorld());
    };
    // Timber in the barracks' stock, and reserved there.
    const House held = *world.houses().get(barracks);
    House stocked = held;
    stocked.stock[0] = 1;
    CHECK(patched(recordOf(held), recordOf(stocked)) == ReadError::InvalidValue);
    House reserved = held;
    reserved.reserved[0] = 1;
    CHECK(patched(recordOf(held), recordOf(reserved)) == ReadError::InvalidValue);

    // The delivery carries timber instead of the sword; the store's reservation follows, so only the target
    // is wrong.
    const House offered = *world.houses().get(store);
    House swapped = offered;
    std::swap(swapped.reserved[0], swapped.reserved[1]);
    Delivery timber = *world.deliveries().get(delivery);
    const Delivery sword = timber;
    timber.ware = 0;
    std::vector<std::byte> bytes = saved;
    replaceOnce(bytes, recordOf(offered), recordOf(swapped));
    replaceOnce(bytes, recordOf(sword), recordOf(timber));
    World target = barracksWorld();
    CHECK(kr::sim::loadWorld(bytes, target) == ReadError::InvalidValue);
}
```

Helpers: `recordOf(const T&)` gives the record bytes, `replaceOnce(bytes, from, to)` patches a byte vector, and `loadPatched(saved, from, to[, World])` loads the patched save (the optional World defaults to `makeWorld()`). Their definitions are not excerpted here; take the signatures from the top of the test file. Fixtures: `makeWorld()`, `houseTypes()`, `kSeed`, `unitDefinitions()`, `passabilityRules()`, `treeRules()`.

Evacuation record, fields of `Delivery` (`src/sim/include/kr/sim/delivery.hpp:14-28`): `source` (EntityId<House>), `ware` (u8), `target`, `carrier` (empty until taken), `pickedUp`, `targetUnit`, `closing`. There is no phase field on the record. The phase is the carrier's `DeliverTask` (`task->phase`, `task->delivery`). An uncarried record (`carrier` empty, `pickedUp` false) validates without a unit.

To build the barracks evacuation case in the test:
- `world.openDelivery(barracks, sword(1), store)`, with the barracks holding a sword via `addStoreWares(barracks, 1, 1)` and the mode set to TakeOut.
- Then revert the source's mode in the saved bytes: patch `House::deliveryMode`/`pendingMode` back to Delivery via `recordOf(house)`.
- Alternatively, build the save in Delivery mode and patch the record.
- Check how `openDelivery` and the mode command are reached before writing the test.

## 4. House fields (`src/sim/include/kr/sim/house.hpp:176-190`)

- `DeliveryMode deliveryMode`, `DeliveryMode pendingMode`, `std::uint32_t modeAt` (the pending change takes effect at tick modeAt).
- `std::array<bool, kWareCount> notAccept` (refusals).
- `std::array<bool, kWareCount> notTakeOut` (keep-in, i.e. keepIn).
- `bool notAcceptRecruit`.
- The archive check is at `:283-297`. Enum values go up to `DeliveryMode::TakeOut`.

## Design findings

- None of slice 6 has landed: no `pairPossible` and no `refusableWares` in `src`.
- `ware_slot.hpp` is in `src/sim/src`, not an include dir, so `pairPossible` can sit next to `deliveryKind` there. The signature `pairPossible(DeliveryKind source, DeliveryKind target)` is mode-free and free-standing.
- The restated pair rule is `world_check.cpp:304-308` (see section 2).
- `stockPairAllowed` also forbids store-to-store outside evacuation. The load check must not, since that would reject saves accepted today.
- `isStockTarget` and `isBarracks` still serve both the load validation and the `world_commands` rights. `usesDemandSlot` is already a `deliveryKind == Slots` test.
- Recount sites: `world_check.cpp:319-331`, `:336`, `:340-348`, `:358`, plus the house validation at `:87-113`. Rights sites: `world_commands.cpp:50-67`, `:73-87`.
