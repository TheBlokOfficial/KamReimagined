# Slice 18 code map, closed for worker (pinned to main 4aee10a)

Spec: `docs/design/economy-g5-market-panel.md` D9 (l.146), D10 (l.147), D12 (l.149), tick sequence (l.162-165), X1/X2/X5
(l.171-175), slice row 18 (l.261), slice 19 (l.262). Facts below are verified from the code at the paths given.

## 1. House state, save, hash, version

`src/sim/include/kr/sim/house.hpp:171-183` (add `bool closedForWorker = false;` after `notAcceptRecruit`, line 183):

```cpp
        DeliveryMode deliveryMode = DeliveryMode::Delivery;
        DeliveryMode pendingMode = DeliveryMode::Delivery;
        std::uint32_t modeAt = 0;
        std::array<bool, kWareCount> notAccept{};
        bool notAcceptRecruit = false;
        friend bool operator==(const House&, const House&) = default;
```

`house.hpp:273-283`, the end of `House::visit` (append `ar.value(self.closedForWorker);` after line 282):

```cpp
            ar.value(self.deliveryMode);
            ar.value(self.pendingMode);
            ar.value(self.modeAt);
            ar.check(...);
            for (auto& refused : self.notAccept) { ar.value(refused); }
            ar.value(self.notAcceptRecruit);
        }
```

There is no separate `hashState` entry list. `World::hashState` (`src/sim/src/world.cpp:2397-2400`) runs `visit(archive, *this)`
through `HashArchive`, so the one `visit` line covers save, hash and the schema fingerprint.

`src/sim/include/kr/sim/world_save.hpp:20`: `inline constexpr std::uint32_t kWorldSaveVersion = 66;` so the bump is to 67.
`tests/sim/world_save_test.cpp:233-236` holds `kSaveVersions` (append-only, one row per version, new
`worldSchemaFingerprint`), checked at lines 1144-1156 (`size() == kWorldSaveVersion`, last row == current fingerprint).
The slice must append a row there.

## 2. Command, codec, dispatch

`src/sim/include/kr/sim/command.hpp:205-237`: the latest alternatives are `SetHouseAccept`,
`SetBarracksRecruitAccept`, `SetWareDistribution` (last). Append `SetClosedForWorker` at the end of the variant (line 237):

```cpp
    struct SetBarracksRecruitAccept {
        EntityId<House> house;
        bool accept = true;
    };
    ...
                     SetRallyPoint, OrderGroupFeed, SetMarketWares, SetMarketAmount, SetDeliveryMode,
                     SetHouseAccept, SetBarracksRecruitAccept, SetWareDistribution>;
```

Codec `src/sim/src/command_codec.cpp:138-150` (a new `else if constexpr` goes before the `static_assert` at line 148):

```cpp
            } else if constexpr (std::is_same_v<T, SetBarracksRecruitAccept>) {
                EntityId<House>::visit(ar, command.house);
                ar.value(command.accept);
            } else if constexpr (std::is_same_v<T, SetWareDistribution>) { ... }
            } else {
                static_assert(kAlwaysFalse<T>, "visitCommand: a Command alternative without an encoding");
```

`SetClosedForWorker{house}` is a toggle (D9), so only `EntityId<House>::visit(ar, command.house);`. Test:
`tests/sim/command_codec_test.cpp:106` (the list of every alternative, `decoded->at(28)` at line 179); append at index 29.

Gate list `src/sim/src/world.cpp:30-44` (`kNeedsHand`): add `|| std::is_same_v<T, SetClosedForWorker>` after
`SetWareDistribution` (line 44). Dispatch is `std::visit` at `world.cpp:2022-2032` (commands apply last in the tick, after
`updateUnits`, `updateHouses`, `updateSchools`), so no change there. Declaration next to `world.hpp:661` (`void apply(std::uint8_t hand, const SetDeliveryMode& command);`).

Model for the apply, `world.cpp:1170-1178` and `1204-1211`:

```cpp
    void World::apply(std::uint8_t hand, const SetDeliveryMode& command) {
        House* house = m_houses.isAlive(command.house) ? m_houses.get(command.house) : nullptr;
        if (house == nullptr || house->owner != hand || house->buildState != BuildState::Done ||
            !m_houseTypes.types[house->type].acceptsWares() || command.mode > DeliveryMode::Closed) {
            return;
        }
        ...
    void World::apply(std::uint8_t hand, const SetBarracksRecruitAccept& command) {
        ... house->notAcceptRecruit = !command.accept;
```

Gate to write: alive, own hand, `buildState == Done`, `m_houseEconomy[type].worker.has_value()` and not a barracks
(`sim::isBarracks(m_houseTypes, *house)`; a barracks has `worker` set because it is a recruit house, so the barracks
exclusion must be explicit). Then flip the flag and adjust `open` (section 4).

## 3. Worker search

Sole caller of the search: `src/sim/src/citizen_home.cpp:124-174` (`World::seekHome`, full scan by slot; `assignWorker` at
`world.cpp:1407-1419` is only called from line 167 here and has no search of its own). The filter to extend,
`citizen_home.cpp:130-147`:

```cpp
        m_houses.forEachAlive([&](EntityId<House> houseId, const House& house) {
            // A site would be picked, refused by assignWorker and sought again every time.
            if (house.owner != unit.owner || house.buildState != BuildState::Done ||
                house.type >= m_houseEconomy.size()) {
                return;
            }
            // B2: a barracks takes any number of recruits, so it has no free post to check.
            const bool barracks = hostsRecruit(house, unit.type);
            if (!barracks && (!house.worker.empty() ||
                              m_houseEconomy[house.type].worker != static_cast<std::uint8_t>(unit.type))) {
                return;
            }
```

Add `!barracks && house.closedForWorker` to the early-return (D7 line 143-147 is the model for a per-kind skip). Optional
belt-and-braces: `assignWorker` condition at `world.cpp:1410-1413` (`!house->worker.empty() || ...`), add `|| house->closedForWorker`.
Reopen timing (`c'+1` findable): the flag is read at search time and the search runs in `updateUnits` before commands apply
(`world.cpp:2018` vs `2022`), so a command at tick c' is seen by the search of c'+1 with no extra code.

Slice 19 hook (not in scope). The analog already exists: `updateGoHome`, `citizen_home.cpp:59-69`, the `notAcceptRecruit`
block that drops the home and re-seeks:

```cpp
        if (task->phase == HomePhase::Walk && !unit.insideHouse &&
            m_houses.get(unit.home)->notAcceptRecruit) {
            if (!std::holds_alternative<WalkAction>(unit.action) || abandonWalk(id)) {
                unit.home = {};
                *task = GoHomeTask{};
            }
```

For a worker the reads belong in the same function (walking outside, `task` GoHomeTask) and in `updateWork`
`src/sim/src/house_work.cpp:762-770` (worker inside / working; `if (!unit.insideHouse || unit.home.empty() || m_houses.get(unit.home)->worker != id)`),
plus `updateHouses` (`citizen_home.cpp:103-121`) for the idle/empty house state. A worker released with `releaseWorker`
(`world.cpp:1421-1436`) clears `house->worker` and `unit->home`.

## 4. HandStats open

`src/sim/include/kr/sim/hand_stats.hpp:10-16` (`HouseStats{quantity, wip, open}`; `HandStats::visit` line 39 checks
`open <= quantity`). `open` changes at exactly three sites:

- `world.cpp:671-674` (house placed complete): `++stats.quantity; ++stats.open;`
- `world.cpp:701-704` (`completeSite`): `--stats.wip; ++stats.quantity; ++stats.open;`
- `world.cpp:1762-1768` (`destroyHouse`):

```cpp
        HouseStats& stats = m_handStats[destroyed.owner].houses[destroyed.type];
        if (destroyed.buildState == BuildState::Done) {
            --stats.quantity;
            --stats.open;
        } else {
            --stats.wip;
        }
```

Surprise: line 1765 `--stats.open` is unconditional. A closed house already left `open` at the toggle, so a destroyed
closed house would take `open` below the true count (u16 underflow, or `open > quantity` caught by the save check).
Change to `if (!destroyed.closedForWorker) --stats.open;`. The toggle apply does
`closedForWorker = !closedForWorker; closedForWorker ? --stats.open : ++stats.open;` on `m_handStats[house->owner].houses[house->type]`.
Slice 14a's brute-force recount test (ST1/ST2) exists as a spec item; check `tests/sim` for it when writing the slice test.

## 5. House panel, button, icon, hint, triangle

Layout today (`src/ui/src/house_panel.cpp`):

```cpp
 20  constexpr Box kWorkerBox{60, 41, 32, 32};          // the worker icon is a plain image
 49  // Image_Store_NotAccept: a 12x12 red triangle at (20, 0) of a refused cell (D8).
 50  constexpr Box kRefusedBox{20, 0, 12, 12};
 51  constexpr std::int32_t kRefusedIcon = 49;
 65  constexpr Box kRepairBox{30, 42, 30, 30};
 66-68 kRepairOnIcon 39, kRepairOffIcon 40, kRepairHintText 155
 69  constexpr Box kDeliveryBox{0, 42, 30, 30};
 70  constexpr std::array<std::int32_t, 3> kDeliveryIcons{37, 38, 664};
 71  constexpr std::uint32_t kDeliveryHintText = 153;
165  m_worker = addIcon(tree, kWorkerBox, m_page);
175  m_repair = tree.addButton(kRepairBox, render::kNoUiSprite, m_page);
176  m_delivery = tree.addButton(kDeliveryBox, render::kNoUiSprite, m_page);
211  cell.refused = tree.addImage(kBarracksRefusedBox, iconOf(tree, kRefusedIcon), cell.panel);
277  cell.refused = tree.addImage(kRefusedBox, iconOf(tree, kRefusedIcon), cell.panel);
```

Apply, `house_panel.cpp:364-375` (repair and delivery buttons) and `525-529` (worker icon):

```cpp
        Control& delivery = tree.control(m_delivery);
        delivery.visible = model->delivery.has_value() && !confirm;
        if (model->delivery) {
            delivery.sprite = iconOf(tree, kDeliveryIcons[std::min<std::size_t>(*model->delivery, 2)]);
            delivery.hint = texts.text(kDeliveryHintText);
        }
        ...
        const bool store = !model->store.empty() || market;
        Control& worker = tree.control(m_worker);
        worker.visible = (model->site || !store) && model->workerIcon > 0;
        worker.sprite = iconOf(tree, model->workerIcon);
        worker.enabled = model->hasWorker;
```

Click mapping `house_panel.cpp:611-617` (`actionOf`: `click.control == m_delivery` returns `HousePanelAction{HouseAction::CycleDelivery}`).
Header `src/ui/include/kr/ui/house_panel.hpp`: model fields `workerIcon`, `hasWorker` (138-139), `repair` (153),
`delivery` (156), `recruitRefused` (104, the barracks triangle bool in `BarracksPage`); `enum class HouseAction` 162-182
(add `ToggleClosed`); controls `m_repair`/`m_delivery` at 225-226 (add `m_closedMark`).

Plan for the button: `m_worker` today is a non-interactive `addIcon` (an image, `panel_kit.hpp:50-54`) at (60, 41, 32, 32),
shown on site pages and on every non-store page, greyed by `enabled = hasWorker`. D9 wants a 30 x 30 button at (60, 42) on
the owner's complete houses with a worker type except the barracks, but the site page (P8, no buttons) keeps the plain icon.
So either change `m_worker` to a button (`tree.addButton`, as `m_repair`) and make it interactive only on the complete page,
or add a second control `m_closeButton` at (60, 42, 30, 30) and keep `m_worker` for sites; pick one in the brief.
The triangle: `tree.addImage({78, 42, 12, 12}, iconOf(tree, kRefusedIcon), m_page)`, visible while closed (same
`kRefusedIcon = 49`, lines 50-51; the store/barracks triangles are children of a cell, so use `m_page` as the parent here).

Game side: `src/game/src/house_panel.cpp` fills the model. Line 226-231 (owner-only buttons):

```cpp
        if (placed->owner == localHand) {
            model.repair = placed->repair;
            if (types[placed->type].acceptsWares()) {
                model.delivery = static_cast<std::uint8_t>(placed->pendingMode);
            }
        }
```

and lines 257-261 where the worker is set: `if (plan.worker) { model.workerIcon = kCitizenIconBase + *plan.worker; model.hasWorker = !placed->worker.empty(); }`
(`kCitizenIconBase = 141`, line 48). The barracks page is built at 262-322 and must not get the button; it carries `recruitRefused`
(line 305). Click, `src/game/src/game_input.cpp:273-290`:

```cpp
        for (const HouseClick& click : update.house) {
            const sim::House* house = session.world().houses().get(m_house);
            if (house == nullptr || house->owner != m_options.localHand) { continue; }
            if (click.action == ui::HouseAction::ToggleRepair) {
                session.enqueue(m_options.localHand, sim::SetRepair{m_house, !house->repair});
                continue;
            }
            if (click.action == ui::HouseAction::CycleDelivery) { ... session.enqueue(m_options.localHand, sim::SetDeliveryMode{m_house, next}); continue; }
```

Add `if (click.action == ui::HouseAction::ToggleClosed) { session.enqueue(m_options.localHand, sim::SetClosedForWorker{m_house}); continue; }`.
Grey states (D9): grey while closed, and when open without a worker (`hasWorker == false`); the hungry state is slice 20
(P9). Hint: spec says 1029; the delivery hint constant is 153 (`house_panel.cpp:71`); research ref
`docs/research/kam-remake/economy-g5-house-panel.md:21` (HP 1.17, `GH:195-198,612-613,1037-1049`).

## 6. Scenario vocabulary

Not present. `rg ClosedForWorker|closedForWorker` over `src` and `tests` finds nothing (only docs). Existing vocabulary to
mirror: order kind enum `src/data/include/kr/data/scenario_file.hpp:154` (`SetDeliveryMode`), parse names
`src/data/src/scenario_file.cpp:442-444, 473-475, 518` and per-kind parse `:749`, translation to the command
`src/game/src/scenario.cpp:938-959` (`sim::SetDeliveryMode{*house, ...}`, `sim::SetBarracksRecruitAccept{*house, order.accept}`),
house reads in expectations `src/game/src/scenario_expect.cpp:365-439` and parse of the expectation keys
`scenario_file.cpp:1051, 1069, 1120, 1316`, house start-state keys `scenario_file.cpp:1430-1444` and
`scenario.cpp:449-485`. Docs: `tests/data/scenarios/README.md:195-197` (orders table), `:311` (expectation keys).
CLAUDE.md says a slice that needs missing scenario vocabulary adds it first: `setClosedForWorker` order (toggle, `{house}`),
expectation `closedForWorker` (bool) and probably a stats `open` read (`statsHouses`, spec l.214-215).
