pinned to commit 0494ba0

# M10 code map: Checkbox, Options page (window mode, VSync, scroll speed)

Tags: **O** Observable, **I** Internal. Remake refs in `D:\Projekty\kam_remake_ref` (**R**), layout only, read only.

## 1. Design findings

- A `TrackBar` already exists (`ControlKind::TrackBar`, `addTrackBar`, `UiUpdate::changes`, used by `ratios_panel.cpp:33`), so scroll speed needs no new slider. Only `Checkbox` is new.
- The Checkbox copies the Radio plumbing in five places in `widgets.hpp/.cpp`: `ControlKind` value, a state (or just `Control::down`/`value`), `clickable()` (widgets.cpp:366), `hitTest()` takes-list (widgets.cpp:385), `drawControl` switch (widgets.cpp:1048). A checkbox needs no state map: `Control::value` 0/1 is enough, and a click is already reported in `update.clicks`. A new `UiCheckChange` list is optional (a page can read `clicks` and then `control(id).value`).
- Remake's checkbox is the radio's look: a bevel square `checkSize-4` (checkSize = font "x" height + 1) with a white "x" when checked, caption at `checkSize`. `UiTree::drawRadio` (widgets.cpp:771-793) already draws exactly this per item, so the Checkbox draw is that function for one item. No GUI sprite is used (R KM_ControlsSwitch.pas:184-219).
- Pages: `Menu` owns one `MainPage`/`SinglePlayerPage`/... and a `Page` enum, `m_pages` array of framed page panels (menu.cpp:25-30). Adding Options = new `Page::Options`, a fifth/sixth `addFramedPage`, `OptionsPage` class in `menu/options_page.{hpp,cpp}`, `MainAction::Options` for the button at index 4 (TX 235, y 160, now `enabled=false`, main_page.cpp:18-24), Esc and Back return to Main (as `SinglePlayer`, menu.cpp:79-94). `Page::Count` sizes `m_pages{}`, so the initializer list must grow with it.
- Settings reach the menu by value: `Menu(..., const data::MenuMemory&)`, `Menu::memory()` read back by `Shell::saveSettings` (shell.cpp:114-116). The Options page follows the same: constructor takes `data::DisplaySettings` + `data::InputSettings` (or the whole `Settings`), `Menu::settings()` returns them, and the shell applies and stores them. Apply-at-once needs a new `MenuRequest::Kind` (e.g. `ApplySettings`) or the shell diffing `menu.settings()` against `m_settings` every menu frame (cheaper to read, no new vocabulary). Back writes the file: the shell would call `saveSettings()` on that signal.
- Window: `Window::create` sets 4.6 core hints, `GLFW_RESIZABLE`, `glfwSwapInterval(1)` hardcoded; no setters for swap interval, decorations or monitor; no borderless/fullscreen code exists (window.cpp:345-362). Needed in `Window`: `setVSync(bool)` (one `glfwSwapInterval` call, GL context is current on the main thread) and `setBorderless(bool)` (see D2). `Window::size()` returns the client area.
- Scroll speed: `kScrollSpeed = 5.0F` constant in `camera.hpp:22` feeds three formulas in `camera.cpp` (key zoom 20, pan 21, wheel zoom 195), all free functions. Settings stores a slider position 0..4, default 2. Remake's own mapping is slider 0..20 x 2.5 (R KM_GUICommonOptions.pas:134,396,585,664), default speed 5 = position 2: **our 0..4 range tops out at speed 10 where Remake allows 50** (see D3).
- `shouldPersistSettings(options)` already gates reads and writes (application.hpp:107-111); the page needs no extra rule, the shell simply does not call `saveSettings()` in silent runs (it already returns early, shell.cpp:111).
- Remake layout: three columns 280 wide at x 0/300/600 in an 880-wide panel, each section a label `(6,0,270,20)` fntOutline over a bevel `(0,20,280,h-20)`; checkboxes `(10,y,260,20)` fntMetal; trackbar `(10,y,256)`, caption on top; Back = bsMenu button `(0, bottomLine, 280, 30)`. Details below (section 3).

## 2. Our code (excerpts)

### 2.1 ControlKind, Control, change lists (src/ui/include/kr/ui/widgets.hpp)

```
78    enum class ControlKind : std::uint8_t {
79        Panel, Image, Button, Bevel, Label, PercentBar, ImageStack, Frame, TrackBar,
88        ColumnList, // its state is in UiTree::columnList
89        Radio,      // its state is in UiTree::radioItems; the caption font is Control::font
90        Dropdown    // its state is in UiTree::m_drops; the caption font is Control::font
91    };
...
155        // TrackBar: the value 0..maxValue, set by the mouse (press, drag, wheel) or by the page. A non-empty
156        // `text` is the caption strip (20 px, grey font) above the 20 px bar strip, so the box is 40 high.
157        int value = 0;
158        int maxValue = 5;
...
168    // A track bar whose value the mouse changed this frame; reported only when the value really differs.
169    struct UiChange { ControlId control = kNoControl; int value = 0; };
192    // A radio group whose selection the mouse moved to another item this frame.
193    struct UiRadioChange { ControlId control; int index; };
204    struct UiUpdate {
207        bool captured = false;
208        std::vector<UiClick> clicks;
209        std::vector<UiChange> changes;        // track bars
210        std::vector<UiListSelect> selections;
211        std::vector<UiHeaderClick> headerClicks;
212        std::vector<UiListActivate> activations;
213        std::vector<UiRadioChange> radioChanges;
214        std::vector<UiDropChange> dropChanges;
215    };
...
269-272   ControlId addTrackBar(Box box, int maxValue, ControlId parent = kNoControl); // "give it a caption through Control::text"
283-291   addRadioGroup / setRadioItems / setRadioSelected / radioItems / radioSelected  ("The setters do not report.")
```

Draw and private helpers: `drawRadio(list, c, state, abs)` declared at widgets.hpp:357; state maps `m_radios`, `m_drops`, `m_lists` at 380-382.

### 2.2 Radio add, hit-test, click, draw (src/ui/src/widgets.cpp)

```
221    ControlId UiTree::addRadioGroup(Box box, ControlId parent) {
222        const ControlId id = add(ControlKind::Radio, box, parent);
223        m_controls[id].font = FontId::Metal;
224        m_radios[id];
225        return id;
226    }
366    bool UiTree::clickable(ControlId id) const {
...
370        const Control& c = m_controls[id];
371        return c.enabled && shown(id) &&
372               (c.kind == ControlKind::Button || c.kind == ControlKind::Radio ||
373                (c.kind == ControlKind::Image && c.interactive));
380    ControlId UiTree::hitTest(int x, int y) const {
381        for (auto it = m_order.rbegin(); it != m_order.rend(); ++it) {
384            const bool takes =
385                c.enabled && (c.kind == ControlKind::Button || c.kind == ControlKind::TrackBar ||
386                              c.kind == ControlKind::ColumnList || c.kind == ControlKind::Radio ||
387                              c.kind == ControlKind::Dropdown || c.interactive || !c.hint.empty());
388            if (takes && shown(id) && absoluteBox(id).contains(x, y)) return id;
```

Press/release loop (widgets.cpp:503-533). A Button-like kind that is `clickable` falls into the final `else if` and lands in `result.clicks` on release over the pressed control; Radio has its own branch at 513-525 that computes the row. A Checkbox would add `ControlKind::Checkbox` to `clickable()` and `hitTest()` and, in the release branch, flip `control.value` (or leave flipping to the page):

```
512            if (input.wasReleased(button)) {
513                if (m_hovered == m_pressed && clickable(m_pressed) &&
514                    m_controls[m_pressed].kind == ControlKind::Radio) {
...
526                } else if (m_hovered == m_pressed && clickable(m_pressed)) {
527                    result.clicks.push_back({m_pressed, button, input.modifiersAtRelease(button)});
```

Draw (widgets.cpp:769-793), the Remake look, to be reused for the single box:

```
771    void UiTree::drawRadio(render::UiDrawList& list, const Control& c, const RadioState& state, Box abs) const {
775        const int markHeight = source.font != nullptr ? measureText(*source.font, source.atlasSet, "x").height : 0;
777        const int checkSize = markHeight + 1;
778        const int side = checkSize - 4;
779        for (int i = 0; i < count; ++i) {
781            drawBevel(list, {abs.x, y, side, side}, c.edgeAlpha, 0.3F);
783            if (i == state.selected) {          // centred "x", white, kLabelDisabled when !enabled
787                drawText(list, c.font, "x", abs.x, y + (side - markHeight) / 2, options);
791            drawText(list, c.font, state.items[i], abs.x + checkSize, y, options);   // colour c.textColor or kLabelDisabled
1048   case ControlKind::Radio:  drawRadio(list, c, m_radios.at(id), abs); break;
```

Note vs Remake: Remake's checkbox bevel alpha is `0.35 * enabled` (0 when disabled), the radio code here uses 0.3 fixed. TrackBar draw: widgets.cpp:738-767 (thumb = GUI 132, value text centred on the thumb in Metal). TrackBar mouse: `UiTree::setTrackValue`, `update.changes` (widgets.hpp:169, 318-321).

### 2.3 Pages and routing (src/menu)

```
menu.hpp:52   enum class Page : std::uint8_t { Main, SinglePlayer, SingleMap, Loading, Error, Count };
menu.hpp:56-63 ui::UiTree m_tree; m_background; std::array<ControlId, Page::Count> m_pages{}; Page m_current;
               MainPage m_main; SinglePlayerPage m_single; SingleMapPage m_singleMap; ErrorPage m_error;
menu.cpp:13   addFramedPage(tree): ui::addPage(tree, {0,0,kPageWidth,kPageHeight}) + frame icon guiMain(18) {-18,-18,1071,822}
menu.cpp:25   m_pages{addFramedPage(m_tree) x5}   // one per Page value
menu.cpp:40   void Menu::show(Page page) { m_current = page; m_tree.setKeyList(...); showPage(m_tree, m_pages[i], i == page) }
menu.cpp:67-78 switch (m_current) { case Page::Main: switch (m_main.update(update)) { case MainAction::SinglePlayer: show(Page::SinglePlayer); ... case MainAction::Quit: return {.kind=Quit}; }
menu.cpp:79-94 case Page::SinglePlayer: if (input.wasPressed(Key::Escape)) { show(Page::Main); break; } switch (m_single.update(update)) {... Back: show(Page::Main) }
```

Main page buttons (main_page.cpp:18-28, 51-62, 72-85): `kButtons` TX ids 284 Single, 234 Multiplayer, 285 Map Editor, 625 Replays, **235 Options (index 4, y 160, enabled false)**, 236 Credits, 237 Exit; `kButtonX 337, kButtonTop 340, w 350, h 30`; `MainPage` keeps only `m_single`/`m_exit` ids and `MainAction { None, SinglePlayer, Quit }` (main_page.hpp:28). Adding Options: keep `m_options = button` for i == 4, set it enabled, add `MainAction::Options`, route in `Menu::update`. Update the comment at main_page.cpp:17 ("Options (until M10)").

Page class pattern (single_player_page.cpp:30-58): constructor takes `(tree, page, texts)`, adds controls under `page`, saves ids; `update(const ui::UiUpdate&)` loops `update.clicks`, filters `button == Left`, returns an action enum. Back is `tree.addMenuButton({kPadSide, kButtonY, kButtonWidth, kButtonHeight}, texts.text(232), page)` (single_map_page.cpp:151, kButtonY = 768 - 74, line 22). Single map page reads `update.radioChanges` / `update.dropChanges` at single_map_page.cpp:385-391 and has `update(ui::UiTree&, const UiUpdate&)` when it must write controls.

Text: `texts.text(id)` from `data::LocalizedTexts`. Remake ids: Back 232, Controls 301, Graphics 305, VSync 307, Fullscreen 308, Scroll speed 591 (R KM_TextIDs.inc:251,331,336,338,340,889). There is no TX for "borderless" (D2).

### 2.4 Settings and the shell (src/data, src/game)

```
settings.hpp:15  enum class WindowMode : std::uint8_t { Windowed, BorderlessFullscreen };
settings.hpp:20  inline constexpr int kMaxScrollSpeed = 4;   // slider position; the camera maps it to a speed
settings.hpp:23-36 DisplaySettings { windowWidth = 1024, windowHeight = 768, WindowMode windowMode = Windowed, bool vsync = true }
                   InputSettings   { int scrollSpeed = 2; }   // slider position 0..kMaxScrollSpeed
settings.cpp:66  readInt(root.find("input"), "scrollSpeed", 0, kMaxScrollSpeed, settings.input.scrollSpeed);  // clamped
application.cpp:60-69 settings read once (only if shouldPersistSettings), Window::create(settings.display.windowWidth, ...windowHeight, title)
                      -- windowMode and vsync are read but NOT applied anywhere yet
shell.hpp:48     data::Settings m_settings; // "the one copy; window mode, VSync and the rest are applied from it later"
shell.cpp:110-126 saveSettings(): returns when !shouldPersistSettings; m_settings.menu = m_menu->memory(); remembers m_window.size()
                  (>= kMin sizes, else keeps last); writeSettings(options.settingsPath, m_settings)
shell.cpp:104-108 run(): runLoop() then saveSettings()  => "at exit"; also startMatch() calls saveSettings() first (shell.cpp:220)
shell.cpp:179-200 menuFrame(): m_menu->update(input, framebuffer) -> MenuRequest {None, StartMission, Quit}
shell.cpp:202-206 openMenu(): m_menu.emplace(assets, texts, MapCatalog::scan(...), importData, m_settings.menu)
application.hpp:107-111 shouldPersistSettings(options)  // false for --frames and --scenario
```

The window is created before `Shell` exists (application.cpp:69), so the saved window mode must be applied after creation (in the `Shell` constructor or `runLoop` start), not through `Window::create`. `Transition` kinds: Quit, StartMission, EndMatch, ShowError, LoadSave, None (shell.cpp:138-171): settings apply is not a screen change, so it should not become a `Transition`.

### 2.5 Window (src/platform)

```
window.hpp:41  "A resizable OS window with a current OpenGL 4.6 core context (vsync on; ...)"
window.hpp:60-70 shouldClose, requestClose, framebufferSize, size() (client area, "the size to remember"), setTitle, swapBuffers, setMinimumSize
window.cpp:345-350 hints: CONTEXT 4.6, CORE, FORWARD_COMPAT, DEBUG, RESIZABLE
window.cpp:353   impl->handle = glfwCreateWindow(width, height, title, nullptr, nullptr);   // no monitor => always windowed
window.cpp:362   glfwSwapInterval(1);                                                       // the only VSync call
window.cpp:517   const bool maximised = glfwGetWindowAttrib(handle, GLFW_MAXIMIZED) != GLFW_FALSE;   // in screenBounds()
```

No monitor, decoration, position or fullscreen API is wrapped. `screenBounds()` already derives the monitor under the window (window.hpp:98-103), which a borderless mode could reuse for the target rectangle.

### 2.6 Camera speed (src/game)

```
camera.hpp:20-22 // KaM Remake's ScrollSpeed setting at its default; scales panning, wheel and key zoom. A player setting
                 // once there are options.
                 inline constexpr float kScrollSpeed = 5.0F;
camera.cpp:20    constexpr float kKeyZoomPerSecond = 0.2F + kScrollSpeed / 20.0F;                  // used at :90
camera.cpp:21    constexpr float kScrollTilesPerSecondAtZoom1 = (0.5F + kScrollSpeed / 5.0F) * 10.0F;
camera.cpp:193-201 float wheelZoomFactor(float notches) noexcept { step = sqrt((kScrollSpeed + 1)/11)/12; ... }
                   float scrollTilesPerSecond(float zoom) noexcept { return kScrollTilesPerSecondAtZoom1 / pow(zoom, 0.8F); }
camera.cpp:215   void updateCamera(Camera&, const platform::Input&, float seconds, const CameraMap&, Viewport, const CameraPlacement&)
game_input.hpp:46-57 GameInput::Options { localHand, terrainEditor, wares, buildMenu } ; m_camera (game_input.hpp:213); game_input.cpp:970 calls updateCamera
```

Callers: `camera.hpp` 4, `camera.cpp` 7, `game_input.*` 21, `tests/game/camera_test.cpp` 24 mentions of the camera functions, so signature changes should keep a defaulted speed argument or the tests change in the same slice. Plug: either `float scrollSpeed = kScrollSpeed` as a field of `Camera` (presentation state, as `zoom`) read by the three formulas, or a parameter added to `wheelZoomFactor`, `scrollTilesPerSecond`, `updateCamera`. `GameInput::Options` (built in `Shell::startMatch`, shell.cpp:296) is the natural carrier of the value from `m_settings.input.scrollSpeed` into the match; the formulas take the speed as a `float`, derived as slider position x 2.5 (D3).

## 3. Remake layout (layout reference only; R = reference copy)

| Tag | Finding | Src |
|---|---|---|
| O | Options page is `TKMGUICommonOptions` kind `guiOptMenu`: panel width 880 centred in the page, top `(parent.Height - 620) div 2 - 20`; the side decoration GUIMain #6 at (705-left, 220-top), 207x295 x1.3 | R src/gui/pages_common/KM_GUICommonOptions.pas:150-156,170-178 |
| O | Three columns at left 0, 300, 600; sections stacked with `BLOCK_SPAN = 18` between; Column 1: Resolution, Graphics, Videos; column 2: Sound, Controls, Gameplay, Replay, Mods; column 3: Languages | KM_GUICommonOptions.pas:133-135,182-205,245-249 |
| O | Section = panel 280 wide; label `(6,0,270,20)` fntOutline; `TKMBevel (0,20,280,h-20)` | KM_GUICommonOptions.pas:264-268,289-292,390-394 |
| O | Resolution section (175 high): `CheckBox_FullScreen (10,30,260,20)` fntMetal, two drop lists at y 50 and 85, Apply button `(10,125,260,30)`; fullscreen applies through that Apply button | KM_GUICommonOptions.pas:264-281,796-817 |
| O | Graphics section (165 high): LerpRender y 30, LerpAnims y 50, **VSync `(10,70,260,20)`**, ShadowQuality y 90, Brightness trackbar after; VSync applies at once (`SetupVSync(gMainSettings.VSync)` inside `Change`) | KM_GUICommonOptions.pas:289-317,697-703 |
| O | Controls section (120 high): **scroll speed trackbar `(10,27,256)`**, caption TX 591 (grey metal font above the bar), then Keybindings button `(10,77,260,30)` | KM_GUICommonOptions.pas:390-403 |
| O | Back: `TKMButton (0, bottomLine, 280, 30, TX 232, bsMenu)` with `bottomLine = 30 + localeCount*20 + 10`, under column 1; Esc also goes back to the main menu | KM_GUICommonOptions.pas:151-156,226-229; KM_GUIMenuOptions.pas:76-87 |
| O | Checkbox look: bevel square `checkSize-4` (checkSize = font "x" height + 1) with alpha 0.35 when enabled, 0 when disabled or semi-checked; outline optional (`DrawOutline`, line width 1, `clChkboxOutline`); a checked box draws a centred white "x" (grey when disabled) at y-1; caption at `checkSize`, width `Width - checkSize`. No atlas sprite; the source comment says "might need additional graphics" | R src/controls/KM_ControlsSwitch.pas:104-113,181-219 |
| O | Checkbox toggles on left mouse up when pressed over it (`MouseUp`, `csDown`), then fires OnClick | KM_ControlsSwitch.pas:169-178 |
| O | Trackbar: height strip 20 (`fTrackHeight`), thumb sprite rxGui 132, bevels around the thumb (outer alpha 0.3), value text centred on the thumb, caption drawn at the top-left; our `drawTrackBar` copies it | R src/controls/KM_ControlsTrackBar.pas:70-89,231-262 |
| O | Scroll speed trackbar range `OPT_SLIDER_MIN..MAX = 0..20`, setting = position x `SCROLL_SPEED_MULTIPLIER` (2.5); default `AsFloat(5)` = position 2 | R src/gui/KM_InterfaceTypes.pas:39-40; KM_GUICommonOptions.pas:134,585,664; src/settings/KM_GameSettings.pas:439 |
| O/I | Speed to camera: pan `(0.5 + S/5) * frameTime/100 / zoom^0.8`, key zoom `(0.2 + S/20) * frameTime/1000`, wheel `1 + steps * sqrt((S+1)/11)/12` ("+1 for ScrollSpeed = 0"). Our camera already uses these with S = 5 | R src/gui/KM_Viewport.pas:446-448; KM_InterfaceGame.pas:580-583; camera.cpp:20-22,195 |
| I | The in-game options window (`guiOptGame`, width 600, Back = TX_WORD_CLOSE) is the same class, which the design wants shared with the pause menu | KM_GUICommonOptions.pas:157-162; main-menu.md:53 |

Remake's page needs the Keys sub-panel and many sections we do not have; ours is the three-column grid with only the sections that exist (main-menu.md:47-53).

## 4. Open decisions (recommendation in each)

**D1. Slider for scroll speed.** The control exists (`addTrackBar`, `maxValue`, caption through `Control::text`, 40 px high). Recommend: use it with `maxValue = kMaxScrollSpeed`, caption TX 591, no dropdown or radio.

**D2. Window mode control and borderless implementation.** Two options: one checkbox "Fullscreen" (TX 308, Remake's label; the mode is borderless), or a dropdown/radio "Windowed / Borderless". Recommend one checkbox labelled TX 308 (matches the layout reference and #52 shows two states only); the label is a visible text choice for the owner (deviations.md #52 names it "pełny ekran bez ramki"). Implementation: `Window::setBorderless(bool)` through `glfwSetWindowMonitor(handle, monitor, 0, 0, vmode.width, vmode.height, vmode.refreshRate)` on the monitor under the window is true fullscreen for GL (exclusive-ish, may flicker); a borderless *window* is `glfwSetWindowAttrib(GLFW_DECORATED, FALSE)` + move/resize to the monitor rect from `screenBounds`. Recommend the borderless window (no mode switch, no black screen, the reason #52 was accepted), restoring the stored size and position on leaving; remember the windowed rect before entering. This needs a spike on the target machine (Windows may take a borderless full-monitor window as exclusive fullscreen, which is harmless).

**D3. Scroll speed mapping and range.** Settings holds position 0..4, default 2 ("to confirm in M10"). Remake: position 0..20, speed = position x 2.5, default position 2 (speed 5), so Remake's top is speed 50 and the default sits near the left end. Options: (a) keep 0..4 and speed = position x 2.5 (range 0..10, default 5): default identical to Remake, top 2x the default; (b) 0..20 as Remake, speed = position x 2.5 (bigger range, `kMaxScrollSpeed` 20, default 2, but a lot of the range unusable); (c) 0..10, speed = position (default 5, bar of 11 stops). Recommend (c) or (a); (a) needs no change to `settings.hpp`. Choose (a) unless the owner wants finer steps; the camera takes `float speed = position * 2.5F`. Position 0 stays valid (Remake's formulas give a non-zero pan at S = 0).

**D4. Apply live or on restart.** Spec says "each control applies at once" (main-menu.md:47). VSync: `glfwSwapInterval` is immediate. Window mode: immediate with the borderless window. Scroll speed: read from settings at match start (the match is not running while the page is open). Recommend live for all three; the shell diffs `menu.settings()` vs `m_settings` once per menu frame and calls `Window::setVSync` / `setBorderless`.

**D5. Where changes are stored and who writes.** Page holds values in its controls, the menu exposes `settings()`, the shell copies into `m_settings` and writes on Back (menu returns an action) and at exit (existing). Recommend the shell diff approach (no new `MenuRequest` kind) plus one `MenuRequest::Kind::SettingsClosed` (or the same via `Transition`-free flag) so the write on Back does not depend on frame diffing. Silent runs never write (existing gate).

**D6. Checkbox state home.** `Control::value` 0/1 plus `UiRadioChange`-like `UiCheckChange`, or only `clicks` and `value`. Recommend `Control::value` + `UiUpdate::checkChanges` for symmetry with radio/dropdown (both report changes), flipping in the release branch at widgets.cpp:512-528; setters do not report.

**D7. Page content for M10.** Three columns are in the spec but only Display and Controls sections exist now. Recommend one left column ("Graphics": Fullscreen, VSync; "Controls": scroll speed) so the page does not look empty is a taste call; the layout (x 0/300/600 grid, 280 sections, Back below column 1) is kept so M15 (language) and later sound rows slot in. Owner may want a different arrangement.

**D8. Window size on leave.** `saveSettings` stores `m_window.size()` at every call; entering borderless would then store the monitor size as the "windowed" size. Recommend storing the size only while windowed (remember the windowed rect separately).
