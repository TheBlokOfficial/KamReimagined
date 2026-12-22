# UI pack slice map: B-072, B-099, B-080, B-020

Pinned to `d03b9000`. Read-only pass: nothing was built or run. Remake = `D:\Projekty\kam_remake_ref` (r16397), behaviour only.

| Item | State | Size read/write | Module files |
|---|---|---|---|
| B-072 | already fixed | 0 / 1 (backlog row) | `docs/backlog.md` |
| B-099 | open | ~250 / ~35 | `game/application.cpp`, `platform/window.{hpp,cpp}` |
| B-080 | open | ~600 / ~110 | `ui/widgets.*`, `ui/house_panel.*`, `game/panel_ui.*`, `game/game_input.cpp` |
| B-020 | preview done, goal icons missing | ~700 / ~190 | `content/map_locations.*`, `menu/*`, `game/shell.cpp` |

No two items share a file; all three open ones can run in parallel. Each removes its own row from `docs/backlog.md` (one-line edits, or the orchestrator does it).

## B-072 recruit sprite in the barracks: FIXED

- Old cause: the barracks' recruit is a resident, not a worker (`houses.json` `workerPost: false`), and the panel read only `plan.worker`, so the icon stayed 0 (`docs/recon/house-panel-recon/common.md:83-90`).
- Now: `panelWorker` returns `worker` else `resident` (`src/game/src/house_panel.cpp:69-71`), used for the top slot (`:329-333`) and the recruit cell (`:399-405`); the image is never greyed (`src/ui/src/house_panel.cpp:565-566`).
- Test: `tests/game/house_panel_test.cpp:141-156` expects icon `141 + 13` in both places.
- Action: delete the backlog row (`docs/backlog.md:50`); owner looks at a barracks. Not checked: on screen.

## B-099 black frame before the loading screen

### Cause (high confidence, from code)
The window is shown before there is anything to draw. `runApplication` calls `window.show()` (`src/game/src/application.cpp:347`) and then `runLoadingScreen`. The loading page is drawn only when `ui && screen` (`:221-225`), else the frame is a black clear (`:219-220`). `ui` appears only after the loader thread has read the UI packs, campaign images and `Houses_a.rxx` (`:191-204`) and the main thread has packed and uploaded them (`takeUi`, `:240-252`). The player watches black for that whole time (duration not measured; `StartupClock` logs it).

### Change
Keep the window hidden until the first loading frame is ready.

- `src/platform/include/kr/platform/window.hpp`: add `void setCloaked(bool cloaked) noexcept;` contract: a cloaked window is shown to the OS but not composed on screen; no effect outside Windows.
- `window.cpp` (next to `show()`, `:624`): `DwmSetWindowAttribute(hwnd, DWMWA_CLOAK, ...)`. `dwmapi` is already included and linked (`window.cpp:18`, `src/platform/CMakeLists.txt:18-20`): no new dependency. Cloaking covers the gap between `show()` and the first present, which would otherwise flash black for one refresh.
- `application.cpp`:
  1. delete `window.show()` and the mark at `:347-348`;
  2. in `runLoadingScreen`, keep `bool shown`. While `!shown && !ui`: poll events and `std::this_thread::sleep_for(5ms)` instead of drawing (vsync may not throttle a hidden window);
  3. first time `ui && screen`: `setCloaked(true); show(); drawLoadingFrame(); setCloaked(false); clock.mark("window shown")`;
  4. after `loader.join()` (`:294-299`), if still not shown (no UI files), `show()` so the current behaviour on that path stays.
- The silent path already loads before `show()` (`:355-362`); leave it. `applyPlacement`/`setBorderless` already run on a hidden window (`:336-342`).

Tests: none (window behaviour). Check: the build, `--frames` smoke; by hand: windowed, maximised, borderless.
Side effect to tell the owner: nothing appears for a moment after launch. To shorten it, `uiReady` could be set before `Houses_a.rxx` (`:198-204`), but `GameUi::create` takes those sprites (`:244`); not part of this slice.

## B-080 order rows: wheel and press-and-hold

### Remake behaviour
| Fact | Value | Source |
|---|---|---|
| Wheel targets | the `-` button, the `+` button, the ware bar of the row | `src/controls/KM_ControlsWaresRow.pas:133-135` |
| Wheel amount | 1 per notch (notches = delta / 120), x10 with Shift; up = add; Alt/Ctrl ignored | same `:167-188`; `forms/KM_FormMain.pas:2159-2162` |
| Hold targets | `-` and `+` only | `KM_ControlsWaresRow.pas:136-137` |
| Hold timing | repeats once held > 200 ms, checked every UI update of 100 ms | `KM_Controls.pas:429,1192-1212`; `KM_Main.pas:573,604-605` (that control updates run on this timer is inferred) |
| Hold amount | left 1, right or Alt 10, Shift+left 100, Shift+right 1000, Ctrl ignored; keys read at each repeat | `KM_ControlsWaresRow.pas:191-210`; `utils/KM_UtilsExt.pas:67-84` |
| Leaving the button | repeat pauses; resumes when the pointer returns with the button still held | `KM_Controls.pas:598-609` |
| Release | no click after at least one repeat; the click sound still plays once | `KM_Controls.pas:612-626`; `KM_ControlsBase.pas:711-716` |
| Market `-`/`+` | click only, no wheel, no hold | `gui/pages_game/KM_GUIGameHouse.pas:323-328` |

Layout does not change (`kOrderMinusBox {0,1,20,19}`, `kOrderPlusBox {46,1,20,19}`, `src/ui/src/house_panel.cpp:33-34`), so there is no new widget table. Click amounts already match (`game_input.cpp:77-85`).

### Changes
`src/ui/include/kr/ui/widgets.hpp`
- `Control`: `bool repeats = false;` (held press reports repeated clicks) and `bool wheels = false;` (reports wheel notches).
- New `struct UiWheel { ControlId control; int steps; platform::Modifiers modifiers; };` `UiUpdate` gains `std::vector<UiWheel> wheels;` (next to `clicks`, `:291`).
- `UiTree` members: `m_pressSinceMs`, `m_repeatAtMs`, `bool m_repeated`, `float m_wheelCarry`.

`src/ui/src/widgets.cpp`, `UiTree::update(input, nowMs)` (`:686`)
- On press (`:779-783`): store `nowMs`, clear `m_repeated`.
- Held, not released, `repeats`, `m_hovered == m_pressed`, `nowMs - m_pressSinceMs > 200` and `nowMs - m_repeatAtMs >= 100`: push a `UiClick` with `m_pressedButton` and the modifiers held now (`input.isDown(Key::Shift/Ctrl/Alt)`, as `memo.cpp:210`), set `m_repeated`.
- On release (`:822-829`): when `m_repeated`, set the click sound but push no click.
- Wheel: `m_pressed == kNoControl`, hovered control has `wheels`: add `input.scroll().y` to `m_wheelCarry`, emit the whole part (as `column_list.cpp:63-66`); reset the carry when the hovered control changes.

`src/ui/{include/kr/ui,src}/house_panel.*`
- In the order-row build (`:272-281`) set `repeats` and `wheels` on `minus`/`plus`, `wheels` on `row.ware.bevel` (hit-testable because `fillRow` gives it a hint; the number label is not a target, as in Remake).
- New `[[nodiscard]] std::optional<HousePanelAction> wheelActionOf(const UiWheel& wheel) const;` next to `actionOf` (`:666`): the three controls of row `slot` give `{HouseAction::OrderPlus, slot}`.

`src/game/include/kr/game/panel_ui.hpp:51`: `HouseClick` gains `int wheel = 0; // signed notches; 0 for a click`.
`src/game/src/panel_ui.cpp`: after the click loop (`:1199-1217`) push a `HouseClick{action, slot, shift, wheel = steps}` per `update.wheels`.
`src/game/src/game_input.cpp:77`: `orderDelta`: if `click.wheel != 0` return `wheel * (shift ? 10 : 1)` clamped to int16. Call site `:468-471` unchanged. The pending-command fold already handles 10 orders a second (`:420-424`).
The wheel over the panel does not zoom the map already (pointer captured, `widgets.cpp:836`).

### Tests (`tests/ui/widgets_test.cpp`, no pixels; `update` takes `nowMs`)
1. press, 150 ms: no click; 250 ms: one; +50: none; +100: one; release: no click.
2. short press and release: exactly one click.
3. pointer leaves and returns while held: pauses, resumes.
4. wheel 0.5 + 0.5 over a `wheels` control: one step of 1; over another control: none.
Check area: `ui`, plus the `game` build.

## B-020 Single Map page

### Already done
Minimap preview with bevel (`src/menu/src/single_map_page.cpp:116-124`, `:370-410`), start markers when more than one location (`:397-406`), click on a marker (`:519-522`), image upload (`menu.cpp:103`), Allies/Enemies flags (`:295-321`). `docs/recon/menu-preview-recon/research.md` is now history. **Left: the two goal rows.**

### Widget table (page coordinates = Remake's description panel + (40, 44))
Source: `gui/pages_menu/KM_GUIMenuSingleMap.pas:262-295`. `half` = our `kHalf`; i = 0..6; all anchored left-bottom.

| Widget | Type | Sprite / style | Font, colour, align | Position | Size |
|---|---|---|---|---|---|
| win row back | bevel | default | - | (40, 574) | half x 30 |
| "Win condition:" | label T289 | - | Metal, white, left | (44, 582) | 190 x 30 |
| lose row back | bevel | default | - | (40, 604) | half x 30 |
| "Defeat condition:" | label T290 | - | Metal, white, left | (44, 612) | 190 x 30 |
| goal icon | image | rxGui by condition (below), tinted with the chosen flag colour, centred in box | - | (240+35i, 574) / (240+35i, 604) | 30 x 30 |
| target number | label | target location + 1 | Grey, white, centre on x | (255+35i, 579) / (255+35i, 609) | width 0 |
| win status | image | rxGui 371, top-left | - | (257+35i, 589) | 20 x 20 |
| lose status | image | rxGui 44, top-left | - | (258+35i, 619) | 20 x 20 |
| hint area | invisible, over the whole cell | goal description | hint background (50,40,25) in Remake | (240+35i, 574/604) | 35 x 35 |

Creation order per cell: icon, number, status, hint area. Panels hidden until filled. No margins beyond the above. The existing Allies row at `kAlliesY = 590` (page 634) sits right under the lose row.

Icon by condition 0..8 (`:657-666`): 41, 39, 592, 38 (buildings), 62 (troops), 41, 303, 141, 312.

### Behaviour
- Goals of the **chosen** location; refresh on map, location and colour change (`:702-731`). No chosen location: rows empty (bevels and labels stay).
- At most 7 per row, in `.dat` order. Read every `ADD_GOAL` (win) and `ADD_LOST_GOAL` (lose) under `SET_CURR_PLAYER`, whatever status or message: params 0 = condition, 3 = target (`mission/KM_MissionScript_Info.pas:97-109`). Condition 2 (time) has no target: skipped in the win row, **leaving its cell empty** (`:706`); shown in the lose row with number 0.
- Defaults (`mission/KM_Maps.pas:654-671`, `:1370-1373`): map `playableAsSp && !special && !coop`: appended after the `.dat` goals, for each location I: lose(I), then win(K) for **every** K != I, condition 3 (build map) or 4 (fight map).
- Hint (`mission/KM_MapUtilsExt.pas:33-86`): text 1519 `For player %0:s to %1:s player's %2:s %3:s must be %4:s` with chosen location + 1; 1520 win / 1521 survive; target + 1; condition words = text `441 - condition`, except buildings: text 1524 with the comma-joined names of store, school, barracks, town hall; 1522 destroyed / 1523 saved. Remake colours the parts; whether our hint bar draws colour markup was not checked: use plain text unless it does.

### Changes
`src/content/include/kr/content/map_locations.hpp`
- `struct MapGoal { bool survive; std::uint8_t condition; int target; /* -1: a time goal */ };`
- `LocationInfo` gains `std::vector<MapGoal> goals;` filled by `readMapLocations` (`map_locations.cpp:71-77` branch; `inRange(current)`; drop condition outside 0..8, and a non-time target outside 0..locCount-1).
- New pure `[[nodiscard]] std::vector<MapGoal> shownGoals(const MapLocations&, std::size_t location, bool defaults, bool fightMode);` returns `.dat` goals plus the defaults.

`src/menu`
- `menu.hpp:58` ctor and `single_map_page.hpp:29` take `std::array<std::uint32_t, 4> goalHouseTexts` (text ids of the four houses, from house data, not a table in code); pass through at `menu.cpp:22`.
- `SingleMapPage`: `std::array<std::array<GoalCell, 7>, 2> m_goals;` (`GoalCell { ui::ControlId panel, icon, number, status, hint; }`), built in the ctor beside the flag rows (`single_map_page.cpp:144-158`) with `addPanel`, `addImage`, `addLabel`, `addBevel`; `void showGoals(ui::UiTree&);` called wherever `showAlliances` is (location and map change, `:412-418`) and after a colour change. Flag colour = `m_chosenColor` else `locationColor(...)`. The page needs the `LocalizedTexts` strings copied at construction, as it does for `m_locationFormat`.
- The hint area must have a non-empty `hint` (that makes it hit-testable, `widgets.cpp:621-627`) and draw nothing (invisible bevel: verify how to make `addBevel` transparent, else an image with no sprite).
- Check that `addImage` centres a smaller sprite in its box; if it stretches, size the box to the sprite.

Call sites of the `Menu` ctor: `src/game/src/shell.cpp:1282`, `tests/menu/navigation_test.cpp:79`.

### Tests (`tests/content/map_locations_test.cpp`)
Commands to goals (order, player targeting, time target -1, bad condition and target dropped); defaults appended for a 3-location build and fight map; none when `defaults` is false. No page or pixel tests.

### Owner decision (does not block)
Remake's menu lists allies among the default "destroy" targets, while its match (and ours, `content/src/world_assembly.cpp:53-72`) sets them only against enemies. Default per contract: follow the Remake menu (all other locations). Alternative: enemies only, so the icons match what will be played. Recommend enemies only; it is visible only on maps with allies.
