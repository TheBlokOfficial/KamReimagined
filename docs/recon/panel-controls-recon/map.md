# Panel controls slice map: B-080, B-020, B-111

Made at `45a5f80d`. Read-only pass: nothing was built or run. Remake = `D:\Projekty\kam_remake_ref` (r16397),
behaviour only. Supersedes the B-080 and B-020 sections of `../ui-pack-recon/map.md`.

| Item | Read / write (lines) | Module files |
|---|---|---|
| B-080 wheel and press-and-hold on order rows | ~500 / ~90 | `ui/widgets.*`, `ui/number_field.cpp`, `ui/house_panel.*`, `game/panel_ui.*`, `game/game_input.cpp` |
| B-111 flag stops on pause | ~40 / ~4 | `game/game_input.cpp`, `game/panel_ui.hpp` |
| B-020 goal icons on Single Map | ~800 / ~210 | `content/map_locations.*`, `content/kr_map*`, `content/map_catalog.cpp`, `menu/*`, `game/shell.cpp` |

B-080 and B-111 share files: one agent. B-020 is disjoint and can run in parallel. Each item removes its row from
`docs/backlog.md` (lines 32, 33, 35).

What aged in the old map: `ui::NumberField` now implements press-and-hold (200 / 100 ms) for editor steppers
(`src/ui/src/number_field.cpp:51-78`); our own map format reads its catalogue entry separately
(`src/content/src/map_catalog.cpp:88-136`); the match honours only goal conditions 3, 4, 6, 7, 8.

## B-080 order rows

### Behaviour (Observable unless marked)
| Fact | Value | Source |
|---|---|---|
| Wheel reacts | `-`, `+`, the row's ware bar | `src/controls/KM_ControlsWaresRow.pas:133-135` |
| Wheel step | 1 per notch, Shift x10, up adds; Ctrl/Alt ignored | same `:167-188` |
| Hold reacts | `-` and `+` only | same `:136-137` |
| Hold timing | repeats after > 200 ms, every 100 ms UI update | `src/controls/KM_Controls.pas:1192-1212`; `src/KM_Main.pas:573,602-605` |
| Hold / click step | left 1; right or Alt 10; Shift+left 100; Shift+right 1000; Ctrl ignored; keys read at each repeat | `KM_ControlsWaresRow.pas:141-159,191-210`; `src/utils/KM_UtilsExt.pas:67-84` |
| Pointer leaves | repeat pauses, resumes on return while held | `KM_Controls.pas:598-609` |
| Release after a repeat | no extra step; click sound once | `KM_Controls.pas:612-626` |
| Market `-`/`+` | click only | `src/gui/pages_game/KM_GUIGameHouse.pas:323-328` |

Click steps already match (`orderDelta`, `src/game/src/game_input.cpp:74-82`). Layout does not change.

### Design
Put repeat and wheel into `UiTree`, so held clicks arrive as ordinary `UiClick`s and keep the `HouseClick` path.
(`NumberField` returns a summed int and ignores Alt, so it does not fit the rows; leave its logic as it is.)

### Signatures
`src/ui/include/kr/ui/widgets.hpp`
```cpp
inline constexpr std::int64_t kHoldDelayMs = 200;   // number_field.cpp uses these instead of its own
inline constexpr std::int64_t kHoldRepeatMs = 100;
// in Control
bool repeats = false; // Button: held over itself, it reports further clicks; the release then reports none
bool wheels = false;  // reports wheel notches under the pointer
struct UiWheel { ControlId control = kNoControl; int steps = 0; platform::Modifiers modifiers; }; // up > 0
// in UiUpdate
std::vector<UiWheel> wheels;
// UiTree private
std::int64_t m_repeatAtMs = 0;
bool m_repeated = false;
ControlId m_wheelControl = kNoControl;
float m_wheelCarry = 0.0F;
```
`src/ui/include/kr/ui/house_panel.hpp`, next to `actionOf` (`:246`):
`[[nodiscard]] std::optional<HousePanelAction> wheelActionOf(const UiWheel& wheel) const;`
`src/game/include/kr/game/panel_ui.hpp:52`, `HouseClick`: `int wheel = 0; // signed notches; 0 for a click`

### Steps
1. `UiTree::update` button loop (`src/ui/src/widgets.cpp:783-840`): on press set
   `m_repeatAtMs = nowMs + kHoldDelayMs`, `m_repeated = false`. Still held and not released: if `repeats`,
   `clickable(m_pressed)`, `m_hovered == m_pressed` and `nowMs >= m_repeatAtMs`, push
   `UiClick{m_pressed, button, {shift, ctrl, alt as down now}, pointerX, pointerY}`, set
   `m_repeatAtMs = nowMs + kHoldRepeatMs`, `m_repeated = true`.
2. Release branch (`:827-834`): when `m_repeated`, set `clickSound` but push no click.
3. Wheel, in the same function: with `m_pressed == kNoControl` and the hovered control `wheels`, add
   `input.scroll().y` to `m_wheelCarry` and emit the whole part (pattern: `column_list.cpp:63-66`); reset the carry
   when the hovered control changes. Positive scroll is up (`widgets.cpp:736-737`).
4. `house_panel.cpp:285-294`: `repeats` and `wheels` on `row.minus`/`row.plus`, `wheels` on `row.ware.bevel`
   (already hit-testable: `fillRow` gives it a hint, `:861`).
5. `wheelActionOf`: any of those three controls of row `slot` gives `{HouseAction::OrderPlus, slot}`
   (mirror `actionOf`, `:758-832`).
6. `panel_ui.cpp`, after the click loop (`:1072-1210`): per `update.wheels`, push
   `{.action, .shift = wheel.modifiers.shift, .slot, .wheel = wheel.steps}` to `result.house`.
7. `orderDelta`: first, if `click.wheel != 0` return `wheel * (shift ? 10 : 1)` clamped to int16. The call site
   (`game_input.cpp:453-455`) is unchanged; the pending-queue fold (`:404-409`) already covers 10 orders a second.

The map does not zoom under the wheel: the pointer over a control is captured (`widgets.cpp:841`). The editor's house
page clears `orders` (`editor/selection.cpp:49`), so it is unaffected.

### Test (`tests/ui/widgets_test.cpp`, `update(input, nowMs)`)
Held 150 ms: no click; 200: one; +50: none; +100: one; release: none. Short press: exactly one click. Pointer out
pauses, back resumes. Wheel 0.5 + 0.5 over a `wheels` button: one step of 1; over another control: none.

Done when: tests of `ui` green, `game` builds without warnings, and in game a held `+` counts up and the wheel over a
row changes the order.

## B-111 side panel flag

### Clocks (Observable)
- Remake: its own counter, one frame per 100 ms real-time UI update, **independent of game speed, frozen while the
  game is paused**: `KM_Main.pas:601-605` -> `KM_GameApp.pas:1421` -> `KM_Game.pas:3355` ->
  `KM_InterfaceGamePlay.pas:4267` (`if paused then Exit`) `:4273` -> `UpdateSelectedObject` (`:4186-4232`) ->
  `KM_GUIGameHouse.pas:575-576`, `KM_GUIGameUnit.pas:210-211` (sprites 1159..1163). Internal: other refreshes of the
  selection also advance the counter; do not copy.
- Ours: `PanelUi::showGroup` adds real frame seconds (`panel_ui.cpp:905-910`, `kFlagFrameSeconds` 0.1). They come from
  `match_screen.cpp:595` -> `game_input.cpp:102` -> `updateUi` -> `showSelection(*panel, session, seconds)` (`:331`),
  paused or not.

So ignoring speed matches the reference; only waving during a pause differs. (Flags on the map follow the tick count,
`game_session.cpp:365`, and already stop.)

### Change
`game_input.cpp:638`: `panel.showGroup(model, session.paused() ? 0.0F : seconds);`
`panel_ui.hpp:101` comment: "in real time, whatever the game speed, and not while the game is paused" (drop the ADR
reference). No signature change. No test (visual). Done when: with a house selected the flag stands still on pause and
keeps its pace at any speed. The editor's flag clock (`editor/selection.cpp:717-718`) stays.

## B-020 goal icons on the Single Map page

Preview, markers and alliance flags exist (`src/menu/src/single_map_page.cpp:290-399`); only the two goal rows are
missing.

### Widget table (page coordinates = Remake's description panel + (40, 44); `half` = `kHalf`; i = 0..6)
Source: `src/gui/pages_menu/KM_GUIMenuSingleMap.pas:262-295`. All anchored left-bottom in Remake.

| Widget | Type | Sprite / style | Font, colour, align | Position | Size | State |
|---|---|---|---|---|---|---|
| win back | bevel | default | - | (40, 574) | half x 30 | always |
| "Win condition:" | label, text 289 | - | Metal, white, left | (44, 582) | 190 x 30 | always |
| lose back | bevel | default | - | (40, 604) | half x 30 | always |
| "Defeat condition:" | label, text 290 | - | Metal, white, left | (44, 612) | 190 x 30 | always |
| goal icon | image | rxGui by condition, team colour = chosen flag colour, centred (all anchors false) | - | (240+35i, 574 / 604) | 30 x 30 | per goal |
| target number | label | target + 1 | Grey, white, centred on x | (255+35i, 579 / 609) | width 0 | per goal |
| win status | image | rxGui 371, untinted | - | (257+35i, 589) | 20 x 20 | win cells |
| lose status | image | rxGui 44, untinted | - | (258+35i, 619) | 20 x 20 | lose cells |
| hint area | bevel, `edgeAlpha = backAlpha = 0` | goal sentence as `hint` | - | (240+35i, 574 / 604) | 35 x 35 | added last |

The cell (panel with icon, number, status, hint) is hidden without a goal. The existing Allies row (page y 634) sits
directly below; nothing moves.

| Condition | Meaning | Icon | Hint word (text id) |
|---|---|---|---|
| 3 | buildings | 38 | 1524 with the names of store, school, barracks, town hall |
| 4 | troops | 62 | 437 |
| 6 | military assets | 303 | 435 |
| 7 | serfs and schools | 141 | 434 |
| 8 | economy buildings | 312 | 433 |

(Icons `:657-666`. Remake also has tutorial and time goals; our match drops them, `mission_terrain.cpp:683-688`.)

### Which goals (Observable)
- Those of the chosen location; refreshed on map, location and colour change (`:702-731`). No location: empty rows.
- Win row = `ADD_GOAL`, lose row = `ADD_LOST_GOAL`, in file order, at most 7 each. Show only what the match honours
  (`mission_terrain.cpp:677-696`): supported condition, target in range, `ADD_GOAL` with message id (param 2) != 0
  dropped. Params: 0 = condition, 3 = target.
- Defaults, only with `playableAsSp && !special && !coop` (`match_assembly.cpp:314-321`), appended: lose(self), then
  win(K) per other location; condition 4 on a fight map, else 3. Remake's menu lists **every** other location
  (`src/mission/KM_Maps.pas:654-671`); our match adds enemies only (`world_assembly.cpp:53-72`). Recommended: enemies
  only (owner question; visible only on maps with allies).
- Hint: text 1519, slots `%0:s` location + 1, `%1:s` 1520 win / 1521 survive, `%2:s` target + 1, `%3:s` hint word,
  `%4:s` 1522 destroyed / 1523 saved. Plain text (Remake colours parts, `src/mission/KM_MapUtilsExt.pas:33-86`).
  `LocalizedTexts::text(id, arg)` fills `%s` (1524); the five numbered slots need a local replace helper.

### Signatures
`src/content/include/kr/content/map_locations.hpp`
```cpp
struct MapGoal { bool survive = false; std::uint8_t condition = 0; std::uint8_t target = 0; };
// LocationInfo gains:
std::vector<MapGoal> goals = {};  // mission goals of the location, in file order
[[nodiscard]] std::vector<MapGoal> shownGoals(const MapLocations& map, std::size_t location,
                                              bool defaults, bool fightMode);
```
`src/content/include/kr/content/kr_map.hpp:77-84`, `KrMapSummary`: `std::vector<MissionGoal> goals;`
`src/menu`: `Menu` ctor (`menu.hpp:56-62`) and `SingleMapPage` ctor (`single_map_page.hpp:29`) take
`std::span<const std::uint32_t> goalHouseTexts`; private
`struct GoalCell { ui::ControlId panel, icon, number, status, hint; };`
`std::array<std::array<GoalCell, 7>, 2> m_goals;` and `void showGoals(ui::UiTree& tree);`

### Steps
1. `readMapLocations`, the `inRange(current)` branch (`map_locations.cpp:112-127`): collect both goal commands with the
   filters above (`data::isSupportedGoalCondition`, `kr/data/goal_sets.hpp:46`).
2. Own maps: move the `"goals"` block of `readRules` (`kr_map_json.cpp:847-854`) into `readGoals(reader, root, map)`,
   call it from `readRules` and `readSummarySections` (`:1468-1474`); return it in `readKrMapSummary`
   (`kr_map.cpp:566-571`); `readOwnEntry` (`map_catalog.cpp:119-134`) fills `LocationInfo::goals` with the same
   filters (the summary is not validated, the file is untrusted). Update the summary's contract comment.
3. `shownGoals`: the location's goals, then the defaults (enemy = not `allied[location][k]`).
4. Menu: build the cells beside the alliance rows (`single_map_page.cpp:144-158`), copy the needed texts at
   construction; default `Control` anchors pin a sprite top-left, so clear them on the goal icon
   (`widgets.cpp:47-58`). Call `showGoals` after `showColors` in `showLocations` (`:251`) and `chooseLocation`
   (`:405`), and in the colour branch of `update` (`:476-483`). Colour = `m_chosenColor`, else
   `locationColor(...)`. The tree draws hint bars itself (`widgets.cpp:2068`).
5. Pass house texts at `menu.cpp:22-23`; in `shell.cpp:1350-1357` take them from
   `m_assets.sim.goalSets.find(3)->houses` and `m_assets.sim.houseTypes.types[h].scriptId`.
6. Other constructor call sites: `tests/menu/navigation_test.cpp:79`, `tests/menu/map_selection_test.cpp:54`.
   `map_selection_test.cpp:147` addresses the radio as `root + 3`: add the goal controls after it (step 4 does).
7. One line in `docs/design/deviations.md` (Polish) if enemies only is kept.

### Tests
`tests/content/map_locations_test.cpp`: player targeting and order; bad condition, bad target and messaged `ADD_GOAL`
dropped; defaults for 3 locations with one ally, fight and build; none without `defaults`. One case in the existing
`.krmap` tests that the summary returns the goals. No page or pixel tests.

Done when: `content` and `menu` tests green, full quick suite (shared map reader), and the rows show for a scenario
map with a location chosen, tinted with the chosen colour, with the hint on hover.

Not checked: anything on screen; that hint text 1519 carries no colour markup of its own.
