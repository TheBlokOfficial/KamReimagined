# G5 slice 20 map: panel checks (P7, P8, P9, P11)

Pinned to `main` HEAD `5f1307d`. Spec: `docs/design/economy-g5-market-panel.md` rows P7-P11 (lines 150-154); Remake facts:
`docs/research/kam-remake/g5-barracks-armor-panel.md:35-47`, `economy-g5-house-panel.md:33-48` (HP). Code: `src/game/src/house_panel.cpp`
(model), `src/ui/src/house_panel.cpp` (widgets), `src/game/src/game_input.cpp` (clicks).

## Differences (3)

**D1. P9 hungry worker: not implemented at all.**
Spec: worker button disabled, icon replaced by the inn's GUI icon, no text; hungry = condition below `UNIT_MIN_CONDITION` 360
(`g5-barracks-armor-panel.md:35-37`, HP 3.3). Current model sets the worker's own icon and only reads presence:
```
src/game/src/house_panel.cpp:260-262
        if (plan.worker) {
            model.workerIcon = kCitizenIconBase + *plan.worker;
            model.hasWorker = !placed->worker.empty();
```
```
src/ui/src/house_panel.cpp:539-543
        Control& worker = tree.control(m_worker);
        const bool closeButton = model.closedForWorker.has_value() && !confirm && !model->site;
        worker.visible = (model->site || !store) && model->workerIcon > 0 && !closeButton;
        worker.sprite = iconOf(tree, model->workerIcon);
        worker.enabled = model->hasWorker;
```
(the second line above is at :540 with `model->`.) The closable button (D9) has the same gap: `closeWorker.imageEnabled = !*model->closedForWorker && model->hasWorker;` (`ui/house_panel.cpp:551`), always clickable.
Change: add `bool workerHungry` and the inn's GUI icon (house type `inn` `guiIcon`, same field as `model.logoIcon` at `game/house_panel.cpp:197`) to `HousePanelModel` (`ui/include/kr/ui/house_panel.hpp:140-141`); in `housePanelModel` read the worker unit, if hungry set `workerIcon` = inn icon and the flag; in `apply` disable the plain button and the D9 close button (`enabled = false`, so no click) while hungry. Open: whether a hungry D9 button shows the closed red mark (spec silent; Remake research says "no text").

**D2. P11 damaged: the 8 fire levels are missing in the world.**
Spec: world draws 8 fire levels, one per `MaxHealth/8` of damage (`RH:1348-1363`, HP 3.5). Panel part (HP bar only) matches. `data::HouseAction::Fire1..Fire8` exist in the parsed HouseDat (`src/data/include/kr/data/house_dat.hpp:54-61`) but the renderer draws a fixed list without them:
```
src/render/src/world_sprite_layer.cpp:18-24
        // The animations of a finished house (house-render.md §3.1, §8; Fire is a burning house's), in KaM
        // Remake's TKMHouseActionType order, which is the order they are drawn in.
        constexpr std::array<data::HouseAction, 11> kHouseActions{
            data::HouseAction::Work1,    data::HouseAction::Work2, data::HouseAction::Work3,
            data::HouseAction::Work4,    data::HouseAction::Work5, data::HouseAction::Smoke,
            data::HouseAction::Flagpole, data::HouseAction::Idle,  data::HouseAction::Flag1,
            data::HouseAction::Flag2,    data::HouseAction::Flag3};
```
and `drawsAction` (`:27-42`) has no Fire case (default `true`). No other `Fire[1-8]` use in `src/`. Change: `HouseDrawItem` needs the damage level (0..8 from `House::damage` and max health, `sim::House::damage`, already public; `max` from `world.unitDefinitions().houseMaxHealth` as `game/house_panel.cpp:191,200`); add Fire1..Fire8 to the drawn list and to `drawsAction` as "level >= n" (exact cumulative-or-single and order to be taken from `house-render.md` / HP 3.5, not verified here). Touches `render` and the code that fills `HouseDrawItem` (not in this slice's file list).

**D3. P7 repair button shown only to the owner (check against Remake).**
```
src/game/src/house_panel.cpp:227-229
        if (placed->owner == localHand) {
            model.repair = placed->repair;
```
Spec: button on every complete house (P7, HP 2.1 "visible on every complete house"). Enemy/ally house panels hide the button here. Likely intended (the command is the owner's); the spec wording is ambiguous, so decide whether this is a mismatch. The same gating applies to delivery mode.

## Matches

- P7 geometry and icons: `kRepairBox{30, 42, 30, 30}`, icons 39 on / 40 off, hint 155 (`ui/house_panel.cpp:68-71`); default off from sim `House::repair`; hidden for sites (`repair` unset at `game/house_panel.cpp:225` early return) and during confirm (`ui/house_panel.cpp:377`). Click: `SetRepair{m_house, !house->repair}` (`game_input.cpp:278-279`).
- P8 confirm page: text 143 at (0,130) wrapped grey, Destroy 142 (hint 144) at y185, Cancel 135 at y220 (`ui/house_panel.cpp:79-85`); shown with name, flag, logo, worker icon, HP bar and for unbuilt houses (`confirmDemolish` is orthogonal to `site`, `ui/house_panel.cpp:362-369`; worker icon stays visible during confirm since `closeButton` requires `!confirm`).
- P8 Destroy/Cancel: Destroy enqueues `DemolishHouse`, both go to the Build tab, Shift keeps the eraser, selection cleared by `openBuild` (`game_input.cpp:441-448`, `:613-620`); erase mode click opens the page (`:729-737`, Ctrl+Shift demolishes at once).
- P8 under-construction page: text 141 at y110, wood 655 at (40,170), stone 654 at (100,170), `delivered/cost` labels, worker icon if the type has a worker, no repair/delivery/worker-close buttons, bar grows with progress (`game/house_panel.cpp:205-226`, `ui/house_panel.cpp:57-65,388-394`). Count label y is `kSiteCountY` (not checked against (60,210)/(120,210) here).
- P9 missing worker: `worker.enabled = model->hasWorker` is the grey state (`ui/house_panel.cpp:543`; D9 button `:551`). The 2400-tick message is not present (needs the message list; spec says "once it exists").
- P11 panel part: only the HP bar (`cur/max` caption, `game/house_panel.cpp:200-203`).

## Hunger in the sim (P9)

- Rule value: `data::UnitRules::hungryBelow` = 360 from data (`src/data/include/kr/data/unit_types.hpp:31,139`), read as `world.unitDefinitions().types.rules.hungryBelow`.
- Per-unit state: `Unit::condition` (int32; `sim/world.hpp:91` region, `unit.hpp`). Sim test `unit.condition < rules.hungryBelow`: `inn.cpp:158,216`, `deliver.cpp:370` (`>=` not hungry), and the thought read `shownThought` (`unit.hpp:945-957`, hungry also requires no other thought, so it is not usable as the panel test).
- Panel access needs no new sim read: `placed->worker` is an `EntityId<Unit>` (`sim/house.hpp:118`), `world.units().get(id)->condition` is public (same pattern as `world.houses().get`).
- Research settles the test: strictly `Condition < UNIT_MIN_CONDITION` (360), `g5-barracks-armor-panel.md:35-36`, citing `KM_Houses.pas:1454-1457`, `KM_Units.pas:2050-2053`, `KM_Defaults.pas:372`. The research gives the citation and the threshold, not a verbatim quote of `RH:1454-1457` and not whether it applies to a worker who is away from the house (not verified; the sim's `hungryBelow` makes both the same value). Remake's HP 3.3 test `GH:656-666` is the panel gate; `economy-g4-people-ui.md:54` adds the inn has no worker.
