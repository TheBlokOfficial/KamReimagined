Commit ae0bf16

# G5 slice 11 mapping: ratios (distribution) page

## Verdict

The Ratios tab (index 1) already exists as a button and nothing opens for it: `tabClicked` fires, `m_statsOpen` becomes
false, no page shows. Slice 11 copies the stats page chain: `ui::RatiosPanel` (model, controls, hit test), `PanelUi::showRatios`
plus a `PanelUpdate` field, a `m_ratiosOpen` flag and `showRatios` in `GameInput`, then `session.enqueue(...SetWareDistribution)`.
No track bar widget exists in `src/ui` (`ControlKind`: Panel, Image, Button, Bevel, Label, PercentBar, ImageStack, Frame,
`widgets.hpp:74-83`), and the tree reports only completed clicks on release (`UiUpdate`, `widgets.hpp:144-156`), no drag. The
page needs a new `ControlKind::TrackBar` or a row of six step buttons; see Decisions. The `world.hpp` and command facts come
from worktree `agent-a287c6eff917db8a3`, slice 10, not yet on main.

## Spec extract

`docs/design/economy-g5-market-panel.md:106-113` (§3 ratios page) and `:250` (§8 row 11: `| 11 | Ratios page: second tab, ware tabs, rows, track bars issuing the command | game/panel_ui.cpp, new ui/ratios_panel.hpp/.cpp, game_input.cpp | 290 | 10 | lower iron for the armor smithy: it stops asking |`):

> Opened by the second tab of the side panel (hint text 103), panel at (TB_PAD, 44), 332 high. Tab row of four 32 x 32 ware buttons at `x = 40 * i`, y 20 in order iron, coal, timber, corn, the last opened tab remembered by the UI. Header: ware icon (0, 72), title (36, 72). Rows per ware 2, 4, 2, 3: house icon 32 x 32 at (0, 122 + 50 K), track bar at (36, 116 + 50 K) of width 140 with range 0..5 and the house name as caption; the slot order is `RES_RATIO_HOUSE`. Each change sends `SetWareDistribution`. No sliders hint. Mission locks and the "not available" row do not exist yet ... Disabled in tactic missions and for a lost multiplayer game; neither exists yet, so deferred. Read-only in replay and spectate. Track bar step (assumed 1) and its exact drawing are checked against the installed game.

R1 (`:92`) table order and defaults come from the data file; R2 (`:93`) command by indices into the data table; R4 (`:95`) lowering closes unassigned demands at once (this is what the owner check sees).

## Research facts (Observable) `docs/research/kam-remake/economy-g5-distribution.md:69-79`

- Tab: hint 103 "To distribution of wares" (`:71`); tab icon GUI `439 + 1` = 440, box `tabBox(1, h)` (`gui-gameplay-layout.md:45,51`).
- Ware tabs: 4 buttons 32x32, x = 40*i, y = 20, icon = ware GUIIcon, hint = ware title; default tab is the first with an unblocked house; the last tab is remembered (`:72`).
- Header: ware icon 32x18 at (0, 72), ware title label at (36, 72), font outline (`:73`).
- Rows: house icon 32x32 at (0, 122 + 50K); track bar at (36, 116 + 50K), width 140, caption width 150, font grey, range 0..5; caption = house name (`:74`). Slot order `:75`: iron: weapon smithy, armor smithy; coal: iron smithy, metallurgist, weapon smithy, armor smithy; timber: armor workshop, weapon workshop; corn: mill, swine farm, stables. Our data file carries the same order (`ware_distribution.hpp:16-24`).
- Not-available row (question-mark GUI 41, text 337) needs mission locks: out of scope (`:76`).
- Change: any drag fires the change at once, one command per change of value; replay/spectate read-only (`:78`).

## Filled from Remake (reference only) Observable

`D:\Projekty\kam_remake_ref\src\gui\pages_game\KM_GUIGameRatios.pas:71-99` confirms the layout above and adds: the first header image uses sprite 327 as a placeholder (`:84`), `Image_RatioPic[K].ImageAnchors := [anBottom]`, label `Label_RatioHead` at (36, baseline - 8) width 148 (`:87`), `Position` of each bar is set from the hand's value on every tab switch (`:136`). Tab switch hides all non-button children then shows header and the rows of the ware (`:116-147`).

`src\controls\KM_ControlsTrackBar.pas` (the control the page uses), r16397 behaviour:

- `:76,84` track height 20, step 1, min/max 0/5 here. With a caption the control is 20 + 20 high and the track starts at y + 20 (`:113-127`); the caption (grey font here) is drawn at the control's left, grey `$FF888888` disabled, white enabled (`:233,247`). So the bar of row K occupies y 116+50K .. 156+50K, caption on top 20 px, track below it.
- Draw (`:250-261`): three bevels over the track: left of the range (alpha 0.3), the range (full width here, since range = 0..5, with 2 px inset top and bottom), right (empty). A thumb = GUI sprite 132 stretched to `ThumbWidth` x its sprite height, drawn at `x = round((Width - ThumbWidth) * (Position - min) / (max - min))` (`Mix` is `x1*t + x2*(1-t)`, `KromUtils.pas:345-353`, so 0 is left, 5 is right), at the track top; the value digit is centred on the thumb at `y + trackTop + 3` in the slider font (metal).
- `ThumbWidth` = width of "5" in the metal font + `THUMB_WIDTH_ADD` 24 (`:100-102`, `:57`).
- Mouse (`:159-195`): a press calls `MouseMove` at once, a move with the left button held and Y inside the track (`0..20` from the track top) sets `newPos = clamp(min + round((X - AbsLeft - ThumbWidth/2) / (Width - ThumbWidth - 4) * (max - min) / step) * step)`; `OnChange` fires only when the value changes. So it is a click-and-drag slider, a press outside the track strip does nothing.
- Wheel (`:198-228`): over the bar, `newPos = pos - step * wheelSteps`, clamped, fires `OnChange`. Remake's wheel direction sign is not checked here.
- No hint on the bars (`economy-g5-distribution.md:77`).

## Code map

### Tabs

`src/game/include/kr/game/panel_layout.hpp:37-43`: `kTabCount = 4`, `kTabIconSprite = 439`, `kTabHintText = 102`, `kTabPadX = 9`, `kTabStepX = 46`. `panel_ui.hpp:61-62`: `kBuildTab = 0`, `kStatsTab = 2` (add `kRatiosTab = 1`). So ratios = tab index 1, between Build and Stats; hint text 102 + 1 = 103 is already wired in `panel_ui.cpp:20-22`. `panel_ui.hpp:42-44`: `PanelUpdate` has `tabClicked`, `buildTabClicked`, `statsTabClicked`; add `ratiosTabClicked` and the actions (`std::vector<RatioChange>`, say).

### PanelUi (`src/game/src/panel_ui.cpp`)

- `:39` `m_stats = ui::StatsPanel(m_tree);` created after the army/house/build panels, before `m_back`; add `m_ratios` the same way.
- `:64-67` `relayout`: `m_stats.place(m_tree, kGroupPageX, top + kGroupPageOffsetY)`; add `m_ratios.place` (same origin; (TB_PAD, 44) = the other pages' origin, to be confirmed against `kGroupPageX/OffsetY`).
- `:89-97` the pattern to copy:

```cpp
void PanelUi::showStats(const ui::StatsPanelModel* model) {
    if (model != nullptr) {
        m_group.reset();
        m_army.apply(m_tree, m_texts, nullptr, m_flagFrame);
        m_house.apply(m_tree, m_texts, nullptr, m_flagFrame);
    }
    m_stats.apply(m_tree, model);
    m_statsShown = model;
}
```

  Note `showStats` hides neither the build page nor another tab page; a new `showRatios` must also hide stats when opened (and `showStats` hides ratios), or `GameInput` must call both every frame as it already does for `showStats` (`game_input.cpp:233-235`: `showSelection`, `showBuild`, `showStats` each frame).
- `:143-173` `update`: after `m_tree.update(input)` it loops `update.clicks`; the stats part (`:168-172`) is guarded by `m_statsShown != nullptr` and left button, and asks the panel `houseOf(click, model)`. Ratios needs the same loop for the ware tabs (`ratios.tabOf(click)`) and, if built from step buttons, `ratios.changeOf(click, model)`.

### StatsPanel structure (`src/ui/include/kr/ui/stats_panel.hpp`, `src/ui/src/stats_panel.cpp`)

- Model structs (`StatsPanelModel` rows of houses and units; `:20-47`), page constants (`:49-57`), class holding only `ControlId`s (`:70-100`): ctor `StatsPanel(UiTree&)` adds a hidden page via `addPage` (`panel_kit.hpp:15`, `stats_panel.cpp:62`) and a fixed pool of controls (`kMaxIcons = 48` cells) all `visible = false`; `place(tree, x, y)` = `placePage`; `apply(tree, const Model*)`: `if (!showPage(tree, m_page, model != nullptr)) return;` then fills the pool (`:81-152`); `houseOf(click, model)` recomputes the pool index in `apply`'s order and compares with `click.control` (`:154-171`).
- Helpers in `panel_kit.hpp`: `addPage`, `placePage`, `showPage`, `gridBox`, `addIcon` (centred sprite, no anchors; `:15-54`).
- Labels via `tree.addLabel(box, text, FontId::Grey, page, TextAlign)`; fonts available: `FontId::Metal`, `Outline`, `Grey` (as used in `panel_ui.cpp:31-32`, `stats_panel.cpp:69`).

### Widgets: nearest to a track bar

`ControlKind::PercentBar` (`widgets.hpp:80,136`, `addPercentBar`, bar 0..1 with caption over it) is display only. `Button` with `down` (`widgets.hpp:101`) and `ImageStack` (`:138-141`, `count` icons in columns, `highlight`) are the clickable pieces. The tree's click model: press on a control, completed on release over the same control (`widgets.hpp:191-195`); `UiUpdate.clicks` carries only `{control, button, modifiers}`, no coordinates, so a drag or a click position within a control cannot be read from it. `UiTree::pressed()` and `hovered()` (`:201-203`) are public, and `platform::Input::pointer()` is available (`panel_ui.cpp:148`).

### game_input (`src/game/src/game_input.cpp`)

- `:222-250` `updateUi`: `m_statsOpen` flag (`:229-231` closes it when a map selection appears), `showSelection/showBuild/showStats` before `panel->update(...)`; `:237-245` on `tabClicked`: clears selection and `m_statsOpen = update.statsTabClicked`, then re-shows. A `m_ratiosOpen = update.ratiosTabClicked` goes here; `openBuild` (`:549-550`) sets `m_statsOpen = false` and needs the same for ratios; same at `:229-231` for map selection. Tab clicked again while open: stats stays open (`statsTabClicked` true again), no toggle; same for ratios.
- `:493-547` `showStats` builds the model from the sim each frame: `world.handStats(m_options.localHand)`, `world.houseTypes().types` (`HouseTypeDefinition::key`, `.guiIcon`, `.scriptId` name text id via `panel.texts().text(scriptId)`), then `panel.showStats(&m_statsModel)`. Ratios does the same from `world.wareDistribution()` (rows: `ware` key, `id`, `slots[i].houseType/house/initial`) and `world.wareDistribution(hand, row, slot)`; ware tab icon and title from `WareDefinition::icon` and `nameText` (`ware_types.hpp:28-35`) via `world.wares` or the table the game session holds (not located: the stats code does not need wares; look up where `sim.wares` is reachable from `GameSession`/`world`).
- Panel action to sim command, the market buttons (`:254-286`):

```cpp
for (const HouseClick& click : update.house) {
    const sim::House* house = session.world().houses().get(m_house);
    if (house == nullptr || house->owner != m_options.localHand) { continue; }
    ...
    if (click.action == ui::HouseAction::MarketMinus || click.action == ui::HouseAction::MarketPlus) {
        session.enqueue(m_options.localHand, sim::SetMarketAmount{m_house, orderDelta(click)});
        continue;
    }
```

  The ratios case is the same shape: `session.enqueue(m_options.localHand, sim::SetWareDistribution{row, slot, value})`. Read-only in replay/spectate: check how `session.enqueue` and `m_options` treat replay (not checked here; `updateUi` has no spectate guard visible in the range read).

### Sim side (worktree `agent-a287c6eff917db8a3`, not on main)

- `src/sim/include/kr/sim/command.hpp:220-227`: `struct SetWareDistribution { std::uint8_t ware = 0; std::uint8_t house = 0; std::uint8_t value = 0; };` The comment (`:220-222`): "`house` of row `ware`": both are indices into the table, not ware id and house type id: `ware` = row index, `house` = slot index; an out-of-table slot or a value above `kMaxDistribution` is dropped.
- `world.hpp:157-168`: `std::uint8_t wareDistribution(std::uint8_t hand, std::size_t row, std::size_t slot) const` (0..5, starts at the slot default) and `const data::WareDistribution& wareDistribution() const noexcept` (the table). `world.hpp:165` `distributionCap(hand, ware, houseType)` by ids (not needed by the page).
- `src/data/include/kr/data/ware_distribution.hpp:26-45`: `kDistributionRows = 4`, `kDistributionSlots = 4`, `kMaxDistribution = 5`; `DistributionRow {ware (key), id, slots}`, `DistributionSlot {house (key), houseType (id), initial}`.

## Decisions for the implementer

1. **Track bar widget.** Options: (a) a new `ControlKind::TrackBar` in `UiTree` with press-drag handling and `Control::value`; (b) a page-local bar built from existing controls, with the page reading `UiTree::pressed()` and the pointer each frame. Recommended (a), small: kind enum, `percent`-like `position`/`min`/`max` fields, draw = three bevels plus sprite 132 thumb plus a digit label, and `update` sets the position on press and while held, reporting a `UiChange{control, value}` list beside `clicks`. Reason: drag is the observable behaviour (`KM_ControlsTrackBar.pas:159-195`); `UiClick` has no coordinates, so (b) is hacky. Size risk: this probably pushes the slice past 290 lines; the widget part can be its own commit.
2. **Command indices.** `SetWareDistribution{ware, house, value}` takes the row and the slot index of the table, not ids (`command.hpp:220-222`). The model must carry row and slot indices.
3. **Ware tab memory.** "Last opened tab remembered by the UI": a `GameInput` or `RatiosPanel` member, default 0 (iron); no locks exist, so the default rule "first unblocked" is tab 0.
4. **Step 1 and thumb arithmetic** are now read (step 1; thumb position and mouse mapping above), so the "assumed" note in the spec is resolved.
5. **Tab toggling.** Clicking the Ratios tab while open keeps the page open (as stats); selecting something in the map or opening Build closes it (mirror `m_statsOpen` at `game_input.cpp:229-231,549-550`).

## Missing or unverified

- Header image box: spec says (0, 72) 32x18; Remake computes `HEADER_BASELINE_Y - HEADER_IMAGE_SIZE / 2` (`GR:81-84`); constants not read, so the exact y of the header icon and label is unconfirmed (research gives 72 for both).
- GUI sprite 132 size (thumb height) not read; the thumb width needs the width of "5" in `FontId::Metal` from our font metrics. Wheel sign and focus not verified.
- Where `ware_types` (`WareTable`) is reachable from `GameInput`/`PanelUi` for icons and titles: not located.
- How `GameSession::enqueue` behaves in replay or spectate (read-only requirement): not checked.
- Frame-by-frame look of the track bevels (alpha 0.3 outer, 2 px inset) is from code, not a screenshot.
