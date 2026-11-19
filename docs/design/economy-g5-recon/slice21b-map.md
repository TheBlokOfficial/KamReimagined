# G5 slice 21b (woodcutter page and scenario vocabulary) code map

Pinned to `5f1307d` (main), not updated. Excerpts are verbatim; `...` marks cut lines. Slice 21a state is in
[slice21-map.md](slice21-map.md); its sim part is merged (see Sim read).

## Spec facts

`docs/design/economy-g5-market-panel.md:153` (row P10, long line) and `docs/research/kam-remake/economy-g5-house-panel.md:51-53`:

```
**Woodcutter page** (`GH:525-537,712-724,1098-1146`). Flat button 32x32 at (0,64) and a 3-entry radio group at (38,64): "Plant and fell" (616, icon 310), "Fell only" (617, icon 51), "Plant only" (1028, icon 666). LMB cycles forward, RMB back; each click sends `gicHouseWoodcutterMode` with no delay and the page reads the real mode back. Default plant and fell. Below: "Delivers" row with trunk only. **Observable**
```

`g5-barracks-armor-panel.md` has no woodcutter content (grep: none). market-panel.md:207: "Woodcutter (pending owner): Fell only never plants; Plant only never cuts."
Exact layout from the research: the radio group is a 3-entry TKMRadioGroup at (38,64) (one entry per mode, text 616/617/1028), the 32x32 flat button at (0,64) shows the current mode's icon (310/51/666). Pixel row spacing of the radio entries is not in the research; page coordinates are the house page's own (kCommonTop = 76 is the body top, so y=64 is above it, next to the worker/logo row at y=41..73, i.e. page-absolute as for kRepairBox y=42).

## Sim read (merged in 21a)

```cpp
// house.hpp:75
    enum class WoodcutterMode : std::uint8_t { PlantAndFell, FellOnly, PlantOnly };
// house.hpp:198-200 (House field)
        WoodcutterMode woodcutterMode = WoodcutterMode::PlantAndFell;
// command.hpp:244-246
    struct SetWoodcutterMode {  ...  EntityId<House> house;  WoodcutterMode mode = WoodcutterMode::PlantAndFell;
// world.cpp:1284-1303 apply: own hand, Done, house type has Chop and Plant fieldWork; immediate
        if (command.mode != house->woodcutterMode && command.mode != WoodcutterMode::PlantAndFell) {
            house->exhausted = HouseExhaustion::None;
        }
        house->woodcutterMode = command.mode;
// house_work.cpp:680-686
        const bool canChop = lost != nullptr ? lost->field == FieldAction::Chop
                                             : work(data::FieldWorkKind::Chop) &&
                                                   house.woodcutterMode != WoodcutterMode::PlantOnly;
        const bool canPlant = lost != nullptr ? lost->field == FieldAction::Plant
                                              : work(data::FieldWorkKind::Plant) &&
                                                    house.woodcutterMode != WoodcutterMode::FellOnly;
```

The woodcutter house is identified by `economy.fieldWork` holding Chop and Plant (`world.houseEconomy()[type].fieldWork`, `data::FieldWorkKind`). The game side can use the same test, or compare the type key.

## How the woodcutter is shown now (game/house_panel.cpp)

No woodcutter page: it is the generic economy page. Worker icon + D9 close button (:259-274), no inputs, output lines "Delivers" (kDeliversText 140) with trunk, exhausted text 178 under the last line.

```cpp
// game/house_panel.cpp:22,48-49 text/icon constants
        constexpr std::uint32_t kDeliversText = 140;
        constexpr std::int32_t kCitizenIconBase = 141; // GUI.rxx: a citizen's button icon is 141 + type id
        constexpr std::uint32_t kClosedForWorkerHintText = 1029; // %s: the worker's unit name (D9)
// :227-235 owner-only controls, exhausted text
        if (placed->owner == localHand) {
            model.repair = placed->repair;
            if (types[placed->type].acceptsWares()) {
                model.delivery = static_cast<std::uint8_t>(placed->pendingMode);
            }
        }
        if (const std::uint32_t reason = exhaustedTextId(placed->exhausted); reason != 0) {
            model.exhaustedText = texts.text(reason);
        }
// :255-262 economy page start
        const auto& economy = world.houseEconomy();
        if (placed->type >= economy.size()) { return model; }
        const data::HouseEconomy& plan = economy[placed->type];
        if (plan.worker) {
            model.workerIcon = kCitizenIconBase + *plan.worker;
            model.hasWorker = !placed->worker.empty();
// :398-401 Delivers row (outputs), :432-434 plain lines for non-order houses
        if (!plan.outputs.empty()) {
            model.lines.push_back(
                {.caption = true,
                 .text = texts.text(kDeliversText) + "(x" + std::to_string(plan.resProduction) + "):"});
            ...
            } else {
                addWareLines(model, plan.outputs, placed->wareOut, wares, texts);
            }
        }
```

A woodcutter has no inputs, so its lines are: slot 0 "Delivers(xN):" caption at y = kCommonTop + 2 = 78, slot 1 the trunk row (ui/house_panel.cpp:23-24, 573 formula `kCommonTop + kLineBase + slot * kLineHeight`, kLineHeight 25). The page controls at y=64 sit above this in the free band 74..78 only for 32 px height, so they overlap the first line (78) by 18 px: the Delivers lines must move down for the woodcutter, as the school moves its lines (`ui/house_panel.cpp:560-562`: `if (school) { tree.control(line.panel).box.y = i == 0 ? kSchoolCaptionY : kSchoolGoldY; }`). Remake's own page puts the woodcutter's controls into a separate sub-panel above Panel_House_Common (research GH:712-724). Verify the common top offset when sizing; the unresolved question is whether our common section begins at 76 for the woodcutter (kCommonTop comment `ui/house_panel.cpp:19`: "y below is that of Panel_House_Common (76) plus the offset").

## UI: model, boxes, apply, actionOf

```cpp
// ui/house_panel.hpp:155-165 (model tail, add `std::optional<WoodcutterPage> woodcutter` here)
        std::optional<bool> repair;           // the repair button's state; none: no button (a site)
        std::optional<std::uint8_t> delivery;
        std::optional<bool> closedForWorker;
        std::string workerHint;
        bool confirmDemolish = false;
// :167-189 HouseAction (append after ToggleClosed)
        StoreWare,       // a store cell (slot: the ware id); Shift says all wares
        BarracksWare,    // an arms cell (slot: the ware id); Shift says all wares
        BarracksRecruit, // the recruit cell
        ToggleClosed     // the worker button (D9)
// :191-195
    struct HousePanelAction { HouseAction action = HouseAction::ToggleRepair; std::uint8_t slot = 0; };
// the page's page-specific struct precedent, :99-112 BarracksPage / :73-83 SchoolPage; model `std::optional<BarracksPage> barracks; // set: the page is the barracks'`
// :220+ private ControlIds, e.g.
        ControlId m_delivery = kNoControl;
        ControlId m_closeWorker = kNoControl;
        ControlId m_closedMark = kNoControl;
```

```cpp
// ui/src/house_panel.cpp boxes (page coordinates, :68-78)
        constexpr Box kRepairBox{30, 42, 30, 30};
        constexpr Box kDeliveryBox{0, 42, 30, 30};
        constexpr std::array<std::int32_t, 3> kDeliveryIcons{37, 38, 664}; // Delivery, Closed, TakeOut
        constexpr std::uint32_t kDeliveryHintText = 153;
        constexpr Box kCloseWorkerBox{60, 42, 30, 30};
// :20-22 worker/logo/common
        constexpr Box kWorkerBox{60, 41, 32, 32};
        constexpr Box kLogoBox{90, 41, 32, 32};
        constexpr int kCommonTop = 76;
// :159-161
        render::UiSpriteId iconOf(const UiTree& tree, std::int32_t number) {
            return number > 0 ? tree.gui(number) : render::kNoUiSprite;
        }
// build (:182-185)
        m_delivery = tree.addButton(kDeliveryBox, render::kNoUiSprite, m_page);
// flat button + "down" (pressed) state, the barracks cell (:211-224) and school waiting slots (:207)
            cell.bevel = tree.addFlatButton({0, 0, box.width, box.height}, render::kNoUiSprite, cell.panel);
            ...
        tree.control(m_barracksRecruitCell.bevel).down = true;
// pressed look driven by model (:456-457)
                tree.control(cell.bevel).hint = data.hint;
                tree.control(cell.bevel).down = data.pressed;
// labels (:169,186): tree.addLabel(box, text, FontId::Grey|Outline|Game, parent, TextAlign::Left|Center|Right)
```

No radio widget exists: `grep -i radio src/ui/include` is empty; the only flat-button factory is `widgets.hpp:191 ControlId addFlatButton(Box box, render::UiSpriteId icon, ControlId parent = kNoControl);`. The market and barracks wares are flat buttons with `.down` as the pressed state (hint above), with no exclusive-group logic (the sim, not the toolkit, holds the choice).

```cpp
// apply of an icon button with hint text (:382-387, the delivery button; copy for the woodcutter mode button)
        Control& delivery = tree.control(m_delivery);
        delivery.visible = model->delivery.has_value() && !confirm;
        if (model->delivery) {
            delivery.sprite = iconOf(tree, kDeliveryIcons[std::min<std::size_t>(*model->delivery, 2)]);
            delivery.hint = texts.text(kDeliveryHintText);
        }
// text ids drawn into a control: tree.control(m_destroy).text = texts.text(kDestroyText); (:372-374)
// a label's text for a radio entry: tree.control(id).text = texts.text(616); the hint likewise `.hint`
// actionOf (:636-645), by control id; button and Shift come with the click, not with actionOf
        if (click.control == m_repair) { return HousePanelAction{HouseAction::ToggleRepair}; }
        if (click.control == m_delivery) { return HousePanelAction{HouseAction::CycleDelivery}; }
        if (click.control == m_closeWorker) { return HousePanelAction{HouseAction::ToggleClosed}; }
// slot-carrying precedent (:681-685)
            if (click.control == m_schoolWaiting[i]) {
                return HousePanelAction{HouseAction::SchoolSlot, static_cast<std::uint8_t>(i + 1)};
            }
```

Text and sprite sources: `texts.text(id)` is `data::LocalizedTexts` (TX ids, Remake numbering); gui sprite numbers go through `iconOf(tree, n)` = `tree.gui(n)` (GUI.rxx index). 310, 51, 666 for the icons, 616, 617, 1028 for the texts are plain numbers like 37/38/664 and 153 above.

## Game: click to command (game_input.cpp:273-294) and the cycle template

```cpp
        for (const HouseClick& click : update.house) {
            const sim::House* house = session.world().houses().get(m_house);
            if (house == nullptr || house->owner != m_options.localHand) { continue; }
            ...
            if (click.action == ui::HouseAction::ToggleClosed) {
                session.enqueue(m_options.localHand, sim::SetClosedForWorker{m_house});
                continue;
            }
            if (click.action == ui::HouseAction::CycleDelivery) {
                // Delivery, Closed, TakeOut for the left button, the reverse for the right
                // (HP 1.1, 1.2, 1.4).
                const int mode = static_cast<int>(house->pendingMode);
                const int step = click.button == platform::MouseButton::Right ? 2 : 1;
                const auto next = static_cast<sim::DeliveryMode>((mode + step) % 3);
                session.enqueue(m_options.localHand, sim::SetDeliveryMode{m_house, next});
                continue;
            }
// Shift: `click.shift` (StoreWare, :311-327): .all = click.shift. Left/Right: click.button == platform::MouseButton::Right.
```

For the woodcutter: `house->woodcutterMode` (real, immediate; no pending field), LMB step 1, RMB step 2 mod 3, `sim::SetWoodcutterMode{m_house, next}`. Shift is unused on this page. If a radio entry is clicked directly (3 entries), use the slot of `HousePanelAction` as the target mode and send it as is (Remake's radio: index 0/1/2 gives the mode, `KM_GUIGameHouse.pas:1112-1139`, from slice21-map).

## Scenario vocabulary: where a house order lives (setDeliveryMode = enum value; setClosedForWorker = bare)

Four places plus README; a mode-bearing order like `setWoodcutterMode {house, mode}` copies `setDeliveryMode`.

```cpp
// data/include/kr/data/scenario_file.hpp:88-89 enum for the value; 132-160 order kinds (append after SetHouseTakeOut :159)
    enum class ScenarioDeliveryMode : std::uint8_t { Delivery, Closed, TakeOut };
        SetClosedForWorker,
        SetHouseTakeOut
    };
// :201 order field (`mode` is shared by kind; add a ScenarioWoodcutterMode field)
        ScenarioDeliveryMode mode = ScenarioDeliveryMode::Delivery; // SetDeliveryMode
// data/src/scenario_file.cpp:446-451 kKindKeys (hand-order names; kFirstHandKind = 7 :452)
                                                                        "setClosedForWorker",
                                                                        "setHouseTakeOut"};
// :454-484 the allowed-keys list of an order object repeats the names (also add there)
                                                 "setClosedForWorker",
                                                 "setHouseTakeOut"})) {
// :520-528 the "needs exactly one of ..." message lists the kinds ("setClosedForWorker, setHouseTakeOut (found ")
// :757-769 parse of a house + mode order
            case ScenarioOrderKind::SetDeliveryMode: {
                static constexpr std::array<std::string_view, 3> kModeNames{"delivery", "closed", "takeOut"};
                JsonValue modeValue;
                if (!isObject(body, bodyPath) || !keys(body, bodyPath, {"house", "mode"}) ||
                    !stringMember(body, "house", bodyPath, order.target) ||
                    !checkId(body.find("house"), memberPath(bodyPath, "house"), order.target,
                             {IdKind::House}) ||
                    !required(body, "mode", bodyPath, modeValue) ||
                    !readName(modeValue, memberPath(bodyPath, "mode"), kModeNames, order.mode, m_error)) {
                    return false;
                }
                break;
            }
// :814-822 setClosedForWorker (switch is exhaustive: a new enumerator without a case fails to compile)
// game/src/scenario.cpp:976-984 translation (also :1006-1012 for ClosedForWorker)
            case data::ScenarioOrderKind::SetDeliveryMode: {
                const auto house = idOf<sim::EntityId<sim::House>>(ids, order.target);
                if (!house || world.houses().get(*house) == nullptr) {
                    return std::nullopt;
                }
                static_assert(static_cast<int>(sim::DeliveryMode::TakeOut) ==
                              static_cast<int>(data::ScenarioDeliveryMode::TakeOut));
                return sim::SetDeliveryMode{*house, static_cast<sim::DeliveryMode>(order.mode)};
            }
```

The orders are given in a scenario as `{ "tick": N, "hand": 0, "setDeliveryMode": { "house": "<id>", "mode": "closed" } }` (a hand order has `hand` and exactly one kind key, `scenario_file.cpp:490-535`).

Expectation for the mode (a read-back; needed to pin the page's real-mode read, optional for the two scenarios). The nearest enum precedent is `deliveryMode`:

```cpp
// scenario_file.cpp:1115-1119 kHouseConditions (a name list for allowed condition keys, size is the template arg), also :1180-1190 (the full key list) and :1276-1285 (third list)
                "eaters",    "marketIn",  "marketOut",     "deliveryMode", "pendingMode", "closedForWorker",
                "hasWorker", "workState", "noTakeOut"};
// :1203 name table, :1503-1504 parse
                     optionalName(value, "deliveryMode", path, kDeliveryModeNames, h.deliveryMode) &&
                     optionalName(value, "pendingMode", path, kDeliveryModeNames, h.pendingMode);
// scenario_file.hpp:300-328 ScenarioHouseExpect: `std::optional<ScenarioDeliveryMode> deliveryMode; // the real mode`
// game/src/scenario_expect.cpp:372-379 name tables + static_asserts, :477-493 evaluator
            for (const bool pending : {false, true}) {
                const auto& wanted = pending ? want.pendingMode : want.deliveryMode;
                if (!wanted) { continue; }
                const std::string key = pending ? "pendingMode" : "deliveryMode";
                if (house == nullptr) { add(out, subject + "is destroyed, " + key + " unknown"); continue; }
                const auto held = static_cast<std::size_t>(pending ? house->pendingMode : house->deliveryMode);
                if (held != static_cast<std::size_t>(*wanted)) {
                    add(out, subject + key + " = " + kDeliveryModeNames[held] + ", expected " +
                                 kDeliveryModeNames[static_cast<std::size_t>(*wanted)]);
                }
            }
// bool flag precedent (scenario_expect.cpp:390-399): flag("closedForWorker", want.closedForWorker, house->closedForWorker);
```

A scenario-file-level `houses[]` placement start state (`houses[].deliveryMode`, scenario_file.hpp:106-108, parsed :1626-1640, applied game/scenario.cpp:479-515) is optional for woodcutter mode; not needed for these two scenarios (the order at tick 1..2 suffices).

README vocabulary rows (Polish, `tests/data/scenarios/README.md`):

```
:195 | `setDeliveryMode` | `{ "house": "<id domu>", "mode": "delivery" \| "closed" \| "takeOut" }` | `SetDeliveryMode` | tryb przełącza się po 10 tickach, ...
:199 | `setClosedForWorker` | `{ "house": "<id domu>" }` | `SetClosedForWorker` | przełącza `closedForWorker` domu (bez wartości, jak przycisk panelu); dom nieistniejący: rozkaz pominięty; świat pomija rozkaz dla domu bez przycisku zamknięcia |
:314 | `deliveryMode`, `pendingMode` | `"delivery"`, `"closed"` lub `"takeOut"` | rzeczywisty tryb dostaw (`House::deliveryMode`) i oczekujący na przełączenie (`House::pendingMode`), dokładne dopasowanie; zniszczony dom jest błędem warunku |
:315 | `closedForWorker`, `hasWorker` | `true` / `false` | dom zamknięty dla pracownika (`House::closedForWorker`); ...
:303 | `exhausted` | `none`, `noTrees`, ... | powód wyczerpania domu z pracą w polu (drwal, ...); zniszczony dom jest błędem |
:306 | `outputMin`, `outputMax` | obiekt towar → liczba 0–65535 | zapas w slocie wyjścia z tym towarem `>= n` / `<= n`; zniszczony dom jest błędem |
:323 | `treesMin`, `treesMax` | liczba ≥ 0 | liczba kafli z rosnącym lub dorosłym drzewem (sadzonka wliczona, pniak nie) `>=` / `<=` n; `treesMin <= treesMax` |
```
(`saplingsMin`/`saplingsMax` are in the same area-condition list, scenario_file.cpp:1120-1121.) The README order table is at :180-200; add a `setWoodcutterMode` row after :199. Also `tools/README.md` and `docs/architecture/overview.md` are "kept current" per the contract; grep found no scenario vocabulary there for these orders.

## Existing woodcutter scenarios and reads for plant vs cut

`tests/data/scenarios/`: `woodcutter_chop.json`, `woodcutter_plant.json`, `woodcutter_exhausted.json`, `woodcutter_door_blocked.json`, `woodcutter_shared_tree.json`, `closed_worker_woodcutter_outside.json`; unit test `tests/sim/woodcutter_plan_test.cpp` (tests/CMakeLists.txt:114). Template (woodcutter_plant.json, terrain rows of 20 `"...."` omitted here):

```json
{
  "format": 1,
  "description": "A woodcutter in bare grass land has no tree to fell, so it walks out and plants a sapling. ...",
  "seed": 1,
  "localHand": 0,
  "terrain": { "legend": { ".": "grass" }, "rows": [ 20 rows of 20 chars ] },
  "players": [ { "hand": 0 } ],
  "houses": [ { "id": "hut", "type": "woodcutter", "owner": 0, "at": [9, 10] } ],
  "units": [ { "id": "cutter", "type": "woodcutter", "owner": 0, "at": [9, 12] } ],
  "expect": [
    { "at": 16, "unit": "cutter", "onTile": [9, 11], "insideHouse": false },
    { "by": 25, "unit": "cutter", "insideHouse": true },
    { "by": 240, "area": [0, 0, 19, 19], "saplingsMin": 1 }
  ]
}
```

woodcutter_chop.json: legend `"T": { "tile": "grass", "object": "grown_tree" }`, five trees in range 10, expects `{ "by": 340, "area": [0, 0, 19, 19], "treesMax": 4 }` and `{ "by": 480, "house": "hut", "outputMin": { "trunk": 1 } }`. Timings measured: inside at 21, first sapling at 197, tree gone at 284, trunk home at 395, deadlines +20 % (descriptions of those files).

Reads that show planting vs cutting (all exist; `at`/`by` are tick conditions, a bare `at` is an exact tick):
- Cutting: area `treesMax` falls (n-1) and house `outputMin { "trunk": 1 }` rises; planting: area `saplingsMin` (sapling counts in `treesMin`/`treesMax` too, "sadzonka wliczona", so use `saplingsMin/Max` for planting and compare `treesMax` only where no sapling can count: a sapling raises treesMin).
- "Fell only never plants": terrain with trees plus bare grass; order `setWoodcutterMode fellOnly` at tick 1; expect at a late tick `saplingsMax: 0` and `outputMin trunk >= 1`. In bare grass: no tree to fell, so the house would only be exhausted: `exhausted: "noTrees"` (planting not possible; H6, house_work.cpp:743 reports it).
- "Plant only never cuts": terrain with trees; order `setWoodcutterMode plantOnly`; expect `treesMin: <initial count>` (no tree felled; planting only adds) with `saplingsMin: 1`, and `outputMax { "trunk": 0 }`.
Caveats for the implementer: a lost-plan action is kept (C5), the first plan is made when the worker leaves the house after tick ~21, so the order at tick 1 or 2 applies to the first plan (apply is at the end of the tick, `world.cpp` dispatch :2105-2115 in slice21-map.md); full trunk output (kMaxWareOut = 5) forces planting only in PlantAndFell mode, so FellOnly with 5 trunks never plants (no limit on stock beyond the house's 5-trunk cap). A scenario's `outputMax`/`outputMin` use the physical stock (README :306).

## Design findings

- No radio widget in `src/ui`; build the "radio group" as three flat buttons (`addFlatButton`, `.down` = chosen mode, as the barracks arms cells) each with a label/hint (texts 616/617/1028), plus the 32x32 icon flat button at (0,64) cycling LMB +1 / RMB +2 mod 3 like `CycleDelivery` (game_input.cpp:286-294).
- Page model: `std::optional<WoodcutterPage>` in `HousePanelModel` (mode as `std::uint8_t`, from `house->woodcutterMode`, set for the owner's complete woodcutter), plus new `HouseAction`s (`CycleWoodcutter`, `WoodcutterMode` with the slot = mode); append after `ToggleClosed`.
- The generic Delivers lines start at y=78 and overlap the y=64..96 controls: shift them for this page like the school does (`box.y` override, ui/house_panel.cpp:560-562).
- Scenario: `setWoodcutterMode {house, mode}` needs enum `ScenarioWoodcutterMode` (fellOnly, plantOnly, plantAndFell; same order as `sim::WoodcutterMode`, with static_assert like game/scenario.cpp:981), kinds list + allowed-keys + message in scenario_file.cpp (:446-451, :454-484, :520-528), a parse case (copy :757-769), a translation case (copy scenario.cpp:976-984), README row after :199; optional house expectation `woodcutterMode` (copy deliveryMode at scenario_file.cpp:1115,1180,1203,1276,1503 and scenario_expect.cpp:477-493, README :314).
