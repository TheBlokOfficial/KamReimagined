Commit 5f1307d

# G5 slice 25 mapping: armor workshop per-ware toggle (D8, §8 row 25)

Slices 23 and 24 are in. The accept command is now `SetHouseAccept` (renamed from SetStoreAccept), the save version is 70
(`world_save.hpp:20`), and `House::notAccept` / `notAcceptRecruit` exist. Quotes below are current code.

## Remake facts (verbatim, `docs/research/kam-remake/g5-barracks-armor-panel.md:27-33`)

**Armor workshop ware toggle (Observable).** Per-input flags for timber and leather, default accepted, saved; a click on
a ware row sends a house command applied when it executes (no extra delay found). Off: the demand stays queued but no
new pairing (completed house only) and a serf in flight abandons, exactly like a house not in Delivery mode (the two are
ORed); stock inside stays and is consumed. No link to the distribution caps. GUI: a "House needs" label and two ware
rows (icon, ware name as caption and hint, stock count) at panel (0, 76); the red triangle 49, 12 × 12 at
(TB_WIDTH − 12, 2 + i × LINE_HEIGHT) shows while the ware is refused; plain click only, no RMB or Shift
(`houses/KM_HouseArmorWorkshop.pas:12-79`, `KM_GUIGameHouse.pas:546-557, 955-965, 1475-1488`, `KM_Houses.pas:1001-1004`).

Design answer: "demand stops" = do NOT cancel queued demand (`openDemand[slot]`, `inTransitDemand`), block new pairing and
make in-flight serfs abandon, same as Closed/not-Delivery mode. This also means `updateInputDemand` needs no change
(the flag is not a distribution cap).

## 1. Command and codec (precedent, slice 23/24)

`src/sim/include/kr/sim/command.hpp:204-218`
```
    // economy-g5-market-panel.md D8: the hand's complete store or barracks accepts `ware` (or every ware it
    // takes with `all`) from the command's tick on, or refuses it. A barracks takes only arms wares.
    // Absolute, not a toggle, so a stale panel cannot invert it.
    struct SetHouseAccept {
        EntityId<House> house;
        std::uint8_t ware = 0;
        bool accept = true;
        bool all = false;
    };
    // ... D7, D8: the hand's complete barracks lets recruits in ... Absolute, like SetHouseAccept.
    struct SetBarracksRecruitAccept {
        EntityId<House> house;
        bool accept = true;
    };
```
Variant list `command.hpp:257`: `SetHouseAccept, SetBarracksRecruitAccept, SetWareDistribution, SetClosedForWorker, ...`
(append the new type at the end).

`src/sim/src/command_codec.cpp:132-140`
```
} else if constexpr (std::is_same_v<T, SetHouseAccept>) {
    EntityId<House>::visit(ar, command.house);
    ar.value(command.ware);
    ar.value(command.accept);
    ar.value(command.all);
    ar.check(command.ware < kWareCount);
} else if constexpr (std::is_same_v<T, SetBarracksRecruitAccept>) {
    EntityId<House>::visit(ar, command.house);
    ar.value(command.accept);
```
Hand gate list `src/sim/src/world.cpp:43-44`: `std::is_same_v<T, SetDeliveryMode> || std::is_same_v<T, SetHouseAccept> ||
... SetBarracksRecruitAccept> || ... SetWareDistribution> ||` (kNeedsHand; add the new type). Apply declarations
`world.hpp:662-664`. Codec test precedent `tests/sim/command_codec_test.cpp:100,189,254-255`.

Reuse option: `SetHouseAccept` could serve (ware id timber/leather; inputs identified by ware, a workshop has at most
2 inputs, no ware appears twice). Then only the gate in `apply` changes; no new command and no codec change. Its comment
and the codec check `ware < kWareCount` stay. A separate command is only needed if the owner wants a distinct name.

Apply `world.cpp:1214-1236` (the gate to extend):
```
void World::apply(std::uint8_t hand, const SetHouseAccept& command) {
    House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
    if (house == nullptr || house->owner != hand || !isStockTarget(m_houseTypes, *house) ||
        command.ware >= kWareCount) {
        return;
    }
    const bool barracks = sim::isBarracks(m_houseTypes, *house);
    // A barracks takes only arms wares, so only they carry a flag (KM_HouseBarracks.pas:259-271).
    if (barracks && !isArmsWare(m_wares, command.ware)) { return; }
    // D8: immediate, unlike the delivery mode; the next pass drops deliveries the house now refuses.
    if (command.all) { ... house->notAccept[ware] = !command.accept ... } else {
        house->notAccept[command.ware] = !command.accept;
    }
    m_logisticsDirty = true;
}
```
For the armor workshop: gate `buildState == Done`, an input of the type's economy row
(`wareSlot(m_houseEconomy, house->type, true, ware) < data::kHouseWareSlots`), and the type the armor workshop (a data
flag, not a type-id literal; the "toggle" is an Observable for this one house type in Remake, `KM_Houses.pas:1001-1004`).
`all` is not used (no Shift).

## 2. House state, save, hash

`house.hpp:181-190` (comment + fields):
```
// Store and barracks accept flags by ware id (D8), set by SetHouseAccept: a refused ware gets no new
// delivery, wares already stored stay. World checks that only a store or a barracks (arms wares only)
// refuses any.
std::array<bool, kWareCount> notAccept{};
...
bool notAcceptRecruit = false;
```
Visit `house.hpp:296-309` (current order; new fields go after `woodcutterMode`, the last):
```
for (auto& refused : self.notAccept) { ar.value(refused); }
ar.value(self.notAcceptRecruit);
...
ar.value(self.woodcutterMode);
ar.check(self.woodcutterMode <= WoodcutterMode::PlantOnly);
```
Cheapest state: reuse `notAccept` (already visited, 28 wide, indexed by ware) for production houses; then NO new field,
NO save layout change, NO version bump, only the validity rule must allow it (see below). If a separate field is
chosen, it is visited here and the bump is 71.

`world_save.hpp:20`: `inline constexpr std::uint32_t kWorldSaveVersion = 70;` History table
`tests/sim/world_save_test.cpp:237,323`: `SaveVersion{70, 0x0C88'2E15'F107'771AULL}, // House woodcutterMode (P10)`;
the test at `:1156-1161` demands `kSaveVersions.size() == kWorldSaveVersion`, so a bump adds a row 71 with the new
fingerprint. Hash: `world.cpp:2506-2509` `hashState` is `visit(HashArchive, *this)`, so any visited field is hashed
automatically.

World validity (load check) `world.cpp:146-148` rejects flags on non-store/barracks houses and must change if
`notAccept` is reused:
```
valid = valid &&
        (isStockTarget(types, house) || (none(house.notAccept) && none(house.notTakeOut))) &&
        (isBarracks(types, house) || !house.notAcceptRecruit);
```
(For a production house: allow `notAccept[w]` only for `w` in the row's inputs; `notTakeOut` stays store/barracks only.)
Inheritance (`world.cpp:701-716`) is store/barracks only; Remake has none for the armor workshop (not found in the
research), so none to add. Scenario setup `world.hpp:311-324` `setHouseTerms(... notAccept, notAcceptRecruit)` assigns
the whole array already (the translation gate at `scenario.cpp:496-511` fails a `refuse` on non-store/barracks and
would need to accept an armor workshop input).

## 3. Where the flag blocks a delivery

openDemand `world.cpp:915-933` (the single read for pairing, retarget, orders):
```
if (isStore(m_houseTypes, *house)) {
    // D8: a refused ware has no demand, so neither the pairing nor a retarget picks this store.
    return house->notAccept[ware] ? std::uint16_t{0} : kUnlimitedDemand;
}
if (sim::isBarracks(m_houseTypes, *house)) {
    return isArmsWare(m_wares, ware) && !house->notAccept[ware] ? kUnlimitedDemand : std::uint16_t{0};
}
if (isMarket(m_houseTypes, *house)) { return marketDemand(*house, ware); }
const std::size_t slot = inputSlot(m_houseEconomy, m_buildWares, *house, ware);
return slot < data::kHouseWareSlots ? house->openDemand[slot] : std::uint16_t{0};
```
Armor workshop change: the last line returns 0 when `house->notAccept[ware]` (completed house; a site's build slots
use `inputSlot` too, so test `buildState == Done`). `openDemand[slot]` itself stays (demand "stays queued").
Callers that then stop pairing: `logistics.cpp:145-150` (`demand == 0 ||` skip, plus `deliveryMode != Delivery`),
`delivery_target.cpp:153` (`((!old || isStockTarget(...)) && openDemand(id, ware) == 0)`: the OLD target is exempt
from the demand check except for stores, so a retarget would keep an armor workshop that has since refused; add the
refusal there for production houses), `delivery_target.cpp:254` (order bids), and `openDelivery` `world.cpp:938`
(`openDemand(targetId, ware) == 0` returns {}).

Serf in flight: `deliver.cpp:201-211`
```
// D8: a store or barracks refusing the ware stops taking it like a Closed one, a forced walk too,
// since the any-store fallback never picks a store that refuses the ware.
const bool refused = !toSource && found != nullptr && !unit.insideHouse &&
                     isStockTarget(m_houseTypes, *found) && found->notAccept[delivery.ware];
const bool closed = (!toSource && !task->forced && found != nullptr && !unit.insideHouse &&
                     found->deliveryMode != DeliveryMode::Delivery) ||
                    refused;
```
Then `deliver.cpp:233-238` abandons the walk (`abandonWalk`) when `closed && task->walking`, and `:255` calls `abandon()`
at the door only `(closed && unit.tile != door)`. To match Remake ("abandons like not-Delivery"): extend `refused` to
`... found->notAccept[delivery.ware]` for any completed target (drop the `isStockTarget` term, or OR a production
input check). A serf already inside delivers (`unit.insideHouse` excludes it). Stock inside stays and is consumed
(production reads `wareIn`, not the flag).

Dropped/blocked pending demands: nothing is dropped. For the store the pending demand is the unlimited sentinel (not
stored), for production houses the queued `openDemand` count remains and `inTransitDemand` booked by deliveries that
abandon is returned by `closeDelivery`/`releaseDemand` (`world.cpp:872-877`), which calls `updateInputDemand`.

## 4. How the input demand of a production house is created

Not per tick: event-driven. `world.cpp:828-855`:
```
void World::updateInputDemand(House& house) noexcept {
    // A site's slots hold build wares (L2), whose demand opens once at the walk-out end (S9) and stays.
    if (house.type >= m_houseEconomy.size() || house.buildState != BuildState::Done) { return; }
    ...
    for (std::size_t slot = 0; slot < inputs; ++slot) {
        const std::uint8_t ware = m_houseEconomy[house.type].inputs[slot];
        const std::int32_t totalCap = maxGold ? ... : std::int32_t{distributionCap(house.owner, ware, house.type)};
        const std::int32_t queued = house.openDemand[slot] + house.inTransitDemand[slot];
        const std::int32_t change = std::min(queuedCap - queued, totalCap - (house.wareIn[slot] + queued));
        ...
        house.openDemand[slot] = ... change > 0 ? open + change : open - std::min(open, -change);
        m_logisticsDirty = m_logisticsDirty || change > 0;
        if (!maxGold && change < -open) { markClosing(house, ware, slot, -change - open); }
```
Callers: `world.cpp:684,700,794,874,1317`, `deliver.cpp:145` (after a delivery), `house_work.cpp:861` (after production
consumes inputs), `school.cpp:177`, `inn.cpp:144`. So the demand keeps being topped up while a ware is refused (queued
count up to `kInputDemandCap`); that is Remake-consistent ("the demand stays queued"). Do not gate `updateInputDemand`
unless the owner wants queued demand cancelled; the single read point `openDemand()` is enough, and the Closed mode
(`deliveryMode`, `logistics.cpp:148`, `delivery_target.cpp:67,149,254`, `deliver.cpp:87,210`) is the model.

## 5. Panel UI

Armor workshop page is the ordinary page: lines from `game/src/house_panel.cpp:389-397` (`model.lines`, caption
"House needs", then `addWareLines`, `:66-77`: `{.text = name, .icon, .count}` per input slot). `ui::HouseLine`
`ui/include/kr/ui/house_panel.hpp:23-28`: `caption, text, icon, count` (no ware id, no refused flag).
`Line {panel, bevel, label, icons}` (`house_panel.hpp:252-258`) already has a `bevel` (clickable control candidate);
rows are `kLineHeight = 25` from `kCommonTop = 76`, `kLineBase = 2` (`ui/src/house_panel.cpp:22-25`). Lines have no click
path: `actionOf` (`ui/src/house_panel.cpp:~655-709`) returns actions for barracks/school/market/store/order cells only.

The store triangle precedent (draws and click) `ui/src/house_panel.cpp:49-51`:
```
// Image_Store_NotAccept: a 12x12 red triangle at (20, 0) of a refused cell (D8).
constexpr Box kRefusedBox{20, 0, 12, 12};
constexpr std::int32_t kRefusedIcon = 49;
```
created `:288` `cell.refused = tree.addImage(kRefusedBox, iconOf(tree, kRefusedIcon), cell.panel);` applied `:630`
`tree.control(cell.refused).visible = data.notAccept;` (barracks: `:220`, `:460`, recruit `:483`). Click mapping
`:697-701`:
```
for (std::size_t ware = 0; ware < m_cells.size(); ++ware) {
    if (click.control == m_cells[ware].bevel) {
        return HousePanelAction{HouseAction::StoreWare, static_cast<std::uint8_t>(ware)};
    }
}
```
`HouseAction` enum has `StoreWare`, `BarracksWare` (`house_panel.hpp:185-186`, slot = ware id). For the armor
workshop: add `HouseLine::ware` (id) and `refused`, a red triangle at (kPageWidth - 12, 2 + i * 25) per line (Remake
`TB_WIDTH - 12, 2 + i * LINE_HEIGHT`; i counts ware rows, caption excluded? verify against Remake, the research says
i is the row index), a `HouseAction::HouseInput` (or reuse an action) with slot = ware id.

Game input precedent `game/src/game_input.cpp:311-345`:
```
if (click.action == ui::HouseAction::StoreWare) {
    // D8 (GH:1550-1569): left flips the ware ...
    if (click.button == platform::MouseButton::Left && click.slot < sim::kWareCount) {
        session.enqueue(m_options.localHand,
                        sim::SetHouseAccept{.house = m_house,
                                            .ware = click.slot,
                                            .accept = house->notAccept[click.slot],
                                            .all = click.shift});
```
(absolute: sends the opposite of the current state). For the workshop: Left only, `all = false`, no Shift.
Model fill `game/src/house_panel.cpp:~319` (`page.recruitRefused = placed->notAcceptRecruit`) shows the read side.

## 6. Scenario vocabulary

Existing, can express the toggle with no new vocabulary if `SetHouseAccept` is reused:
- order `setHouseAccept` `{house, ware, accept, all}`: parser `src/data/src/scenario_file.cpp:770-785`, enum
  `scenario_file.hpp:155`, translation `src/game/src/scenario.cpp:985-991` (`sim::SetHouseAccept{*house, order.fromWareId,
  order.accept, order.all}`), ware key to id `scenario.cpp:692-699`. The README row `tests/data/scenarios/README.md:196`
  says the world skips the order for a house other than a store or barracks, so the README text must change.
- initial state: house field `refuse: [ware keys]` (`scenario.cpp:476-518` `setUpTerms`: `fail` for a type that is no
  store or barracks at `:503-505`; this gate must allow the armor workshop's inputs), `ScenarioHouse` in
  `scenario_file.hpp:105-110`.
- Existing scenarios for the shape: `tests/data/scenarios/store_refuse_runtime.json` (order at tick 40, expectations
  `outputMin`/`outputMax` by house), `barracks_refuse_recruit.json`, `barracks_refuse_recruit_walking.json`.
- Scenario for slice 25: armor workshop with a sawmill/tannery supply, `setHouseAccept {house, ware: "timber"
  | "leather", accept: false}`, expectation that its input stock stops growing (expect vocabulary for `wareIn`
  of a house input is not verified; `outputMin/outputMax` covers outputs and stores only).

## Findings for the implementer

1. Smallest design: reuse `SetHouseAccept` and `House::notAccept`; no new command, codec entry, field or save bump.
   Changes: apply gate, validity check `world.cpp:146-148`, `openDemand` last branch, `deliver.cpp:207` refusal,
   `delivery_target.cpp:153` old-target check, panel + game input, scenario gate (`scenario.cpp:503`) and README.
   If the owner wants a separate field, save is 71 with a new `kSaveVersions` row.
2. Row 25 in the spec lists `logistics.cpp`; the real read points are `world.cpp` (`openDemand`, apply, validity),
   `deliver.cpp`, `delivery_target.cpp`.
3. Armor workshop type identification: no data flag found in this slice; check `data::HouseTypeDefinition` for how
   the type is identified (the apply gate must not use a literal id).
4. Not verified: whether the expect vocabulary can read a house's input stock; the armor workshop input row index
   `i` in Remake counts ware rows only; Remake text ids for the hint (ware name as hint, per research).
