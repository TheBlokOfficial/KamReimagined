# G5 slice 21 (woodcutter modes) code map

Pinned to `93ae641` (main), not updated. Excerpts are verbatim; `...` marks cut lines.

## Files

- `src/sim/include/kr/sim/command.hpp` (struct :229-240, variant :244-251)
- `src/sim/src/command_codec.cpp` (visitCommand :148-155)
- `src/sim/src/world.cpp` (kNeedsHand :31-45, apply :1237-1281, dispatch :2105-2115, hashState :2480)
- `src/sim/include/kr/sim/world.hpp` (apply decls :663-667, planWoodcutterWork :1068-1070)
- `src/sim/include/kr/sim/house.hpp` (exhausted :123, fields :176-194, visit :200-301)
- `src/sim/include/kr/sim/world_save.hpp:20` (kWorldSaveVersion = 69)
- `src/sim/src/house_work.cpp` (setExhaustion :392, planFieldWork :403, planWoodcutterWork :670-758)
- `src/game/src/game_input.cpp` (click handling :273-345), `src/game/src/house_panel.cpp` (model :227-274)
- `src/ui/include/kr/ui/house_panel.hpp` (model :132-164, HouseAction :167-188), `src/ui/src/house_panel.cpp`
- Scenario vocabulary of a command: `src/data/include/kr/data/scenario_file.hpp:158`, `src/data/src/scenario_file.cpp:796`, `src/game/src/scenario.cpp:980-985`
- No woodcutter page exists today; the woodcutter is a generic economy page (lines + worker icon + exhausted text).

## Command declaration and variant (command.hpp)

```cpp
// :227
    // economy-g5-market-panel.md D9: toggles House::closedForWorker of the hand's complete house whose type
    // has a worker (not the barracks); the worker search skips a closed house.
    struct SetClosedForWorker {
        EntityId<House> house;
    };
    ...
    struct SetHouseTakeOut {
        EntityId<House> house;
        std::uint8_t ware = 0;
        bool allow = true;
        bool all = false;
    };

    // The alternative index is part of the command codec (command_codec.hpp), so alternatives are only ever
    // appended.
    using Command =
        std::variant<SetVertexHeight, ... SetHouseAccept, SetBarracksRecruitAccept, SetWareDistribution, SetClosedForWorker,
                     SetHouseTakeOut>;
```

New command goes at the end of the variant after `SetHouseTakeOut`. An enum like `DeliveryMode` (house.hpp:70) is the precedent for a mode value.

## Codec (command_codec.cpp:128-155)

```cpp
            } else if constexpr (std::is_same_v<T, SetDeliveryMode>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.mode);
                ar.check(command.mode <= DeliveryMode::TakeOut);
            } else if constexpr (std::is_same_v<T, SetHouseTakeOut>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.ware);
                ar.value(command.allow);
                ar.value(command.all);
                ar.check(command.ware < kWareCount);
            } else {
                static_assert(kAlwaysFalse<T>, "visitCommand: a Command alternative without an encoding");
```

A missing branch fails to compile (static_assert).

## Gate and apply (world.cpp)

```cpp
// :30-45 kNeedsHand: add the new type to this || chain
            ...
            std::is_same_v<T, SetClosedForWorker> || std::is_same_v<T, SetHouseTakeOut>;

// :1266
    void World::apply(std::uint8_t hand, const SetClosedForWorker& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            house->type >= m_houseEconomy.size() || !m_houseEconomy[house->type].worker.has_value() ||
            sim::isBarracks(m_houseTypes, *house)) {
            return;
        }
        // D9: immediate; seekHome skips a closed house, so a reopened one is findable from the next tick.
        house->closedForWorker = !house->closedForWorker;
        ...
    }

// :2105 dispatch: commands are applied at the end of the tick, after updateHouses()/updateUnits()
        for (const IssuedCommand& issued : m_pending) {
            std::visit(
                [this, &dirty, hand = issued.hand](const auto& c) {
                    if constexpr (kNeedsHand<std::remove_cvref_t<decltype(c)>>) {
                        apply(hand, c);
                    ...
// :2480
    void World::hashState(core::StateHasher& hasher) const noexcept {
        core::HashArchive archive(hasher);
        visit(archive, *this);
    }
```

hashState is the World archive `visit`, so a House field added to `House::visit` is hashed and saved at once. Declaration: `void apply(std::uint8_t hand, const SetClosedForWorker& command);` at world.hpp:667.

## House state and save (house.hpp)

```cpp
// :49 exhausted reasons (NoTrees is the woodcutter's)
    enum class HouseExhaustion : std::uint8_t { None, NoTrees, Stone, Coal, Iron, Gold, FishTooFar, CannotCatch };
// :123
        HouseExhaustion exhausted = HouseExhaustion::None;
// :188
        // The owner closed the house for its worker (D9), toggled by SetClosedForWorker: ...
        bool closedForWorker = false;
// visit tail :293-300 (new fields are appended here; closedForWorker and notTakeOut were the last two)
            ar.value(self.notAcceptRecruit);
            for (std::size_t slot = 0; slot < data::kHouseWareSlots; ++slot) {
                ar.value(self.reservedIn[slot]);
            }
            ar.value(self.closedForWorker);
            for (auto& kept : self.notTakeOut) {
                ar.value(kept);
            }
        }
// :224 exhausted is saved with a range check
            ar.value(self.exhausted);
            ar.check(self.exhausted <= HouseExhaustion::CannotCatch);
// DeliveryMode precedent for an enum field with a range check, :284
            ar.value(self.deliveryMode);
            ...
            ar.check(self.deliveryMode <= DeliveryMode::TakeOut && ...
```

`world_save.hpp:20`: `inline constexpr std::uint32_t kWorldSaveVersion = 69;` Bump it for the new field (a version other than the current is UnsupportedVersion, world_save.hpp:26). `House` has a defaulted `operator==` (:196).

## Work plan: plant vs fell and the exhausted flag (house_work.cpp)

```cpp
// :392
    void World::setExhaustion(EntityId<House> home, House& house, HouseExhaustion reason) {
        if (reason == HouseExhaustion::None) {
            house.exhausted = reason;
        } else if (house.exhausted == HouseExhaustion::None) {
            house.exhausted = reason;
            m_events.emplace_back(HouseExhausted{...});
        }
    }
// :403 planFieldWork: Chop and Plant kinds both go to planWoodcutterWork (the woodcutter's economy has both
// fieldWork entries; a type is identified as woodcutter by economy.fieldWork holding Chop and Plant)
        case data::FieldWorkKind::Chop:
        case data::FieldWorkKind::Plant:
            return planWoodcutterWork(id, house, economy, lost);
// :670
    WorkTask World::planWoodcutterWork(EntityId<Unit> id, House& house, const data::HouseEconomy& economy,
                                       const WorkTask* lost) {
        ...
        const auto work = [&](data::FieldWorkKind kind) {
            return std::ranges::find(economy.fieldWork, kind, &data::FieldWork::kind) !=
                   economy.fieldWork.end();
        };
        // C5: a new target keeps the lost plan's action.
        const bool canChop =
            lost != nullptr ? lost->field == FieldAction::Chop : work(data::FieldWorkKind::Chop);
        const bool canPlant =
            lost != nullptr ? lost->field == FieldAction::Plant : work(data::FieldWorkKind::Plant);
        ...
                if (canChop) {
                    if (const std::optional<TilePos> stand = fellingStand(tile, area)) {
                        trees.push_back({.target = tile, .stand = *stand});
                    }
                }
                if (canPlant && canPlantAt(tile, area) && !lockedAt(*this, tile)) {
                    (m_treeRules.isStump(m_terrain.objectAt(x, y)) ? stumps : empty)
                        .push_back({.target = tile, .stand = tile});
                }
        ...
        // T3: a full trunk output forces planting; felling wins above 8 trees, with no spot, or with
        // probability n / (n + p/15).
        const std::size_t spots = stumps.size() + empty.size();
        const auto trunk =
            std::ranges::find(economy.fieldWork, data::FieldWorkKind::Chop, &data::FieldWork::kind);
        const std::size_t trunkSlot = trunk != economy.fieldWork.end() && trunk->product
                                          ? slotOf(economy.outputs, *trunk->product)
                                          : data::kHouseWareSlots;
        bool plant = lost != nullptr
                         ? lost->field == FieldAction::Plant
                         : trunkSlot != data::kHouseWareSlots && house.wareOut[trunkSlot] >= kMaxWareOut;
        if (lost == nullptr && !plant && trees.size() <= kChopAlwaysAbove && spots > 0) {
            const auto chopShare = static_cast<std::int32_t>(15 * trees.size());
            plant = random(WorkSalt::ChopOrPlant).below(chopShare + static_cast<std::int32_t>(spots)) >=
                    chopShare;
        }
        // H6: reported once when setting out to fell, cleared by any tree; no spot to plant is no exhaustion.
        if (lost == nullptr && anyTree) {
            house.exhausted = HouseExhaustion::None;
        } else if (lost == nullptr && canChop && !plant) {
            // The plan is the worker's at its home.
            setExhaustion(m_units.get(id)->home, house, HouseExhaustion::NoTrees);
        }
        const std::vector<FieldSpot>& list = !plant ? trees : (stumps.empty() ? empty : stumps);
        if (list.empty()) {
            return {};
        }
```

Constants: `kMaxWareOut = 5` (:33), `kChopAlwaysAbove = 8` (:35). `WorkSalt::ChopOrPlant` is `RngDomain` salt 1 (rng_domain.hpp:41).

Where a mode hooks in (inference): `canChop`/`canPlant` at :681-684 take `mode` (when `lost == nullptr`), so FellOnly gives canPlant=false (plant stays false, the random draw is skipped as spots=0) and PlantOnly gives canChop=false (trees empty; then `plant` must be forced true, since the trunk-slot rule only forces it at 5 trunks). PlantAndFell keeps :726-739 unchanged. The H6 branch at :743 needs `canChop` and stays correct for FellOnly (`!plant` always). A lost plan (C5) keeps its action, which is the "running action is not interrupted" rule. With a changed `canPlant`, a PlantOnly house with no spot gets no exhaustion in our code (see Remake below).

## Apply of the exhausted reset (spec: a switch to a single mode clears the flag)

No existing code resets `house.exhausted` outside `planWoodcutterWork:742` and `setExhaustion(None)`; the new `apply` sets `house->exhausted = HouseExhaustion::None` directly (as :742 does, without an event).

## Page buttons: closed-for-worker as the precedent for a new house page

```cpp
// ui/house_panel.hpp:158 model fields
        std::optional<bool> closedForWorker;
        std::string workerHint;
// :167 HouseAction (append new ones)
        BarracksRecruit, // the recruit cell
        ToggleClosed     // the worker button (D9)
// ui/house_panel.cpp:72-78 boxes
        constexpr Box kDeliveryBox{0, 42, 30, 30};
        constexpr Box kClosedMarkBox{78, 42, 12, 12};
// :182-185 build
        m_repair = tree.addButton(kRepairBox, render::kNoUiSprite, m_page);
        m_delivery = tree.addButton(kDeliveryBox, render::kNoUiSprite, m_page);
        m_closeWorker = tree.addButton(kCloseWorkerBox, render::kNoUiSprite, m_page);
        m_closedMark = tree.addImage(kClosedMarkBox, iconOf(tree, kRefusedIcon), m_page); // over the button
// :380 apply (icon from a table by model value, hint text)
        Control& delivery = tree.control(m_delivery);
        delivery.visible = model->delivery.has_value() && !confirm;
        if (model->delivery) {
            delivery.sprite = iconOf(tree, kDeliveryIcons[std::min<std::size_t>(*model->delivery, 2)]);
            delivery.hint = texts.text(kDeliveryHintText);
        }
// :633 actionOf
        if (click.control == m_delivery) {
            return HousePanelAction{HouseAction::CycleDelivery};
        }
        if (click.control == m_closeWorker) {
            return HousePanelAction{HouseAction::ToggleClosed};
        }
```

The page's box constants sit at ui/house_panel.cpp:72+ (page-local coordinates; `kCommonTop` is the body top, :117 uses it for the barracks). A radio group has no precedent there: the market/barracks cells are buttons plus frames (`tree.addFrame`, :308). The delivery button is a click-cycling button with LMB/RMB direction (the exact precedent for the cycling flat button).

## Game side: model and click to command

```cpp
// game/house_panel.cpp:233 the exhausted text in the model
        if (const std::uint32_t reason = exhaustedTextId(placed->exhausted); reason != 0) {
            model.exhaustedText = texts.text(reason);
        }
// :255-274 economy page: `plan = economy[placed->type]` (data::HouseEconomy); plan.fieldWork holds the kinds
        const data::HouseEconomy& plan = economy[placed->type];
        if (plan.worker) {
            model.workerIcon = kCitizenIconBase + *plan.worker;
            ...
            if (placed->owner == localHand && types[placed->type].accepts != data::HouseAccepts::Arms && ...
                model.closedForWorker = placed->closedForWorker;
// game_input.cpp:273-294 click loop
        for (const HouseClick& click : update.house) {
            const sim::House* house = session.world().houses().get(m_house);
            if (house == nullptr || house->owner != m_options.localHand) {
                continue;
            }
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
```

The cycle is the template for the Plant and fell / Fell only / Plant only button: LMB +1, RMB +2 (mod 3), from the sim's current mode (here `house->woodcutterMode`, applied without delay, so no pending field is needed). Exhausted text ids: game/house_panel.cpp:26-29 (`NoTrees` 178).

## Scenario vocabulary (tests are scenario files, ADR-0017)

`data::ScenarioOrderKind::SetClosedForWorker` (scenario_file.hpp:158) is parsed at scenario_file.cpp:796 and turned into `sim::SetClosedForWorker{*house}` at game/scenario.cpp:980-985; a `SetWoodcutterMode` order needs the same three places, plus a house expectation like `closedForWorker` (game/scenario_expect.cpp:390-399) for a `woodcutterMode` / exhausted check.

## Remake lookup, r16397 reference copy (read-only)

Observable (the player sees these):
- Three modes, default ChopAndPlant: `src/houses/KM_HouseWoodcutters.pas:11` `TKMWoodcutterMode = (wmChopAndPlant, wmChop, wmPlant);` set in the constructor at :43. Saved at :52, :61.
- Command is applied at its tick like any gic command: `src/game/gip/KM_GameInputProcess.pas:1037` `gicHouseWoodcutterMode: TKMHouseWoodcutters(srcHouse).WoodcutterMode := TKMWoodcutterMode(IntParams[1]);`
- Switching to Chop or Plant (not to ChopAndPlant) re-arms the depleted message: `KM_HouseWoodcutters.pas:87-91`: `if (fWoodcutterMode <> aWoodcutterMode) and (aWoodcutterMode in [wmChop, wmPlant]) then ResourceDepleted := False;`
- GUI: `src/gui/pages_game/KM_GUIGameHouse.pas:1112-1139` `House_WoodcutterChange`; the radio index 0/1/2 gives ChopAndPlant/Chop/Plant; button textures 310 (ChopAndPlant), 51 (Chop) at :1132-1139 (Plant: next lines, not read).
- Mode choice: `src/units/tasks/KM_UnitTaskMining.pas:90-109` `ChooseToCutOrPlant`: wmChop -> taCut; wmPlant -> taPlant; wmChopAndPlant -> taPlant when `CheckWareOut(wtTrunk) >= MAX_WARES_IN_HOUSE` else taAny.
- Plant-only with no place sets the depleted flag: `KM_UnitWorkPlan.pas:277-282`: on no result, `taCut:` if `not gTerrain.CanFindTree(...)` then `ResourceDepleted := True`; `taPlant:` `if HW.WoodcutterMode = wmPlant then ResourceDepleted := True; //No place for trees to plant`. So in Remake a Plant-only house reports "depleted" when nothing can be planted; the Plant and fell house with a full trunk output (taPlant by the ware rule) does not.

Internal (not visible):
- `KM_UnitWorkPlan.pas:187-232` `ChooseTree`: `FindTree` (KM_Terrain.pas:2823-2868) fills the tree list only for `aPlantAct in [taCut, taAny]` and the plant lists only for `[taPlant, taAny]`, so taCut never plants and taPlant never cuts. The `taAny` to cut/plant conversion (:201-205) is `treeList.Count > 8` or no plant spot or `Random < n / (n + p/15)` gives cut; otherwise plant (stumps first, then empty spots, :214-231). This is what our :726-739 already implements, and FellOnly/PlantOnly are the taCut/taPlant inputs.
- `KM_UnitWorkPlan.pas:262` calls `ChooseTree(aLoc, KMPOINT_ZERO, MiningRange, aPlantAct, ...)` with `aPlantAct` from `ChooseToCutOrPlant`; the mode is read per plan (the plan is built when the woodcutter leaves, so a running action is not interrupted).
- Also in Remake: `KM_Houses.pas:986` reads `WoodcutterMode = wmPlant` in a house-type check (not read further); AI and script setters (`KM_CityPlanner.pas:458-462`, `KM_ScriptingActions.pas:3276-3316`) are out of scope.
