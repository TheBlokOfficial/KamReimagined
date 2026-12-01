# IG5 and IG6 code map

Pinned to commit 539f357 (main; working tree has an uncommitted edit of deviations.md only). Never updated.

## Spec rows

**IG5 (ingame-menu.md "Save page", lines 27-35).**
- Page: title "Save Game" (TX 112); list of saves 0,4 180x220; edit field 0,235 with focus, preset to the last save name of this match or the map name; "Save already exists" (TX 341) at 0,260 and an Overwrite checkbox (TX 342) at 0,280; Save (TX 343 in Remake; TX 112 used by `kSaveText`) at 0,300.
- Existence check on every edit. Save disabled while: name exists and checkbox off; name empty; leading or trailing space; name breaks rules (forbidden `< > | " \ / : * ?`, control chars, char 176, trailing `.`, Windows reserved names CON/PRN/AUX/NUL/COM1-9/LPT1-9: menu-load-save.md:112-114); stems `autosave` and `autosaveNN` reserved (rotation renames/deletes them).
- Picking a list row copies its name, so it asks for Overwrite. Overwrite is inline (label + checkbox), never a popup. Save closes to the 4 tabs, no message. A match with no save template (`--map`, `--scenario`, no fingerprint) has Save disabled. An in-match save becomes `settings.menu.lastSave` (the main Load page selects it); the in-match load does too (brief; ADR line 35 names only save).
- Remake: max name length 50 (menu-load-save.md:104); ours `kMaxNameLength = 40`.
- Enter saves: not in ingame-menu.md; Remake's edit confirms with Enter (not verified by me).
- Tests (ingame-menu.md:109-112): `SaveAs` writes the expected file name and `session.lastSaveName` round-trips; name validation (empty, spaces, forbidden, reserved); `SaveCatalog` status and order; save-then-load hash is the M12/M13 test (no scenario).

**IG6 (ingame-menu.md "Settings" line 43-47, "Settings owner" 84-89).**
- Modal form over the match titled "Game Settings" (TX 1531, verified in `text.eng.libx:1478`), closed by Esc or its Back button. Rows: window mode, VSync, scroll speed, autosave; language row absent. No volume/music rows are listed in the spec, but today's `OptionsPage` builds them (see findings).
- Each control applies at once; settings written when the form closes.
- The shell's `m_settings` owns the values; `Menu` reads it on show, pages read and write through it; `saveSettings` no longer copies from `m_menu`. Scroll speed via `GameInput::setScrollSpeed`; autosave setting read each tick instead of choosing the callback in `enterMatch`. The form is `OptionsPage` in a modal panel with an empty `LanguageList`.
- Esc order (line 57): join mode, build tab, Settings form, then Back.
- Deviation #52 (deviations.md:400-406): modern options, rows = window mode (window, borderless), VSync, remembered window size; no resolution/refresh lists. Remake's options page is a layout model only, so the form's rows are the four in the spec.

## Locale ids (verified in `D:\Gry\KaM Remake Beta r16397\data\text\text.eng.libx`)

| id | text | use |
|---|---|---|
| 110 | Options (menu page title, panel_ui.hpp:179) | |
| 112 | Save Game | Save page title and button caption (`kSaveText = 112` in ingame_save.cpp:19; Remake's button is 343) |
| 341 | Save already exists | overwrite label |
| 342 | Overwrite | checkbox (per menu-load-save.md:106) |
| 343 | Save | button (per menu-load-save.md:107) |
| 1531 | Game Settings | form title |
| 116 | Settings button (`kMenuSettingsText`) | |

## Code excerpts

### SavePage header and source
`src/menu/include/kr/menu/ingame_save.hpp:21-44` (class body):
```cpp
class SavePage {
public:
    SavePage() = default;
    SavePage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);
    void open(ui::UiTree& tree, const std::filesystem::path& savesDir,
              std::optional<std::uint64_t> fingerprint, std::string presetName);
    void updateText(ui::UiTree& tree, const platform::Input& input);
    [[nodiscard]] std::optional<std::string> update(ui::UiTree& tree, const ui::UiUpdate& update);
private:
    void showName(ui::UiTree& tree);
    ui::EditBox m_edit;
    std::vector<SaveEntry> m_entries; // by the row key
    ui::ControlId m_list = ui::kNoControl;
    ui::ControlId m_field = ui::kNoControl;
    ui::ControlId m_save = ui::kNoControl;
};
```
`src/menu/src/ingame_save.cpp:9-39` (constants and ctor; no title, label or checkbox exists):
```cpp
constexpr int kPageWidth = 180;  constexpr int kListTop = 4;  constexpr int kListHeight = 220;
constexpr int kRowHeight = 20;   constexpr int kFieldY = 235; constexpr int kFieldHeight = 20;
constexpr int kFieldPadding = 4; constexpr int kSaveY = 300;  constexpr int kButtonHeight = 30;
constexpr std::uint32_t kSaveText = 112;
constexpr std::size_t kMaxNameLength = 40;
constexpr const char* kForbidden = "\\/:*?\"<>|";
...
SavePage::SavePage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts)
    : m_edit(kMaxNameLength, kForbidden) {
    m_list = tree.addColumnList({0, kListTop, kPageWidth, kListHeight}, page);
    ...
    static_cast<void>(tree.addBevel({0, kFieldY, kPageWidth, kFieldHeight}, page));
    m_field = tree.addLabel({kFieldPadding, kFieldY + 2, kPageWidth - 2 * kFieldPadding, kFieldHeight - 2}, {},
                            ui::FontId::Grey, page);
    m_save = tree.addGameButton({0, kSaveY, kPageWidth, kButtonHeight}, texts.text(kSaveText), page);
}
```
`ingame_save.cpp:58-86` (text, update, showName):
```cpp
void SavePage::updateText(ui::UiTree& tree, const platform::Input& input) {
    if (m_edit.update(input)) { showName(tree); }
    else if (input.wasTyped(Key::Left) || ...Right || wasPressed(Home) || wasPressed(End)) { showName(tree); }
}
std::optional<std::string> SavePage::update(ui::UiTree& tree, const ui::UiUpdate& update) {
    for (selection : update.selections)
        if (selection.control == m_list && selection.key != ui::kNoListKey) {
            m_edit.setText(m_entries[static_cast<std::size_t>(selection.key)].name); showName(tree); }
    for (click : update.clicks)
        if (click.button == Left && click.control == m_save && tree.control(m_save).enabled) return m_edit.text();
    return std::nullopt;
}
void SavePage::showName(ui::UiTree& tree) {
    tree.control(m_field).text = m_edit.display();
    tree.control(m_save).enabled = !m_edit.text().empty();   // the only rule today
}
```
No Enter key handling anywhere in `SavePage` or `EditBox::update`.

### EditBox
`src/ui/include/kr/ui/edit_box.hpp:13-45`: `EditBox(size_t maxLength, std::string forbidden)`, `setText`, `text()`, `insert(char)`, `update(const platform::Input&)` (returns true when text changed), `display()`. `src/ui/src/edit_box.cpp:48-72` handles typedText, Backspace, Delete, Left, Right (typed = with repeat), Home, End; Enter is not read. Single bytes only: `src/platform/src/input.cpp:90-93` keeps `codepoint >= 0x20 && < 0x7F`, so non-ASCII is dropped at the source (ASCII-only leftover). A Key::Enter enum presence was not checked (grep `Key::Enter` in `platform/input.hpp`).

### SaveCatalog
`src/menu/include/kr/menu/save_catalog.hpp:13-32`: `struct SaveEntry {path, name (stem), status, optional header}`; `SaveCatalog::scan(dir, fingerprint)` returns every `.krsave` by file name; `gameTime`, `markInvalid`. The overwrite check should look up the name in `m_entries` (the page already holds the scan from `open`); a new-save-by-other-process is not covered, so a final `std::filesystem::exists(path)` at Save time is the safer check. Scan implementation at `src/menu/src/save_catalog.cpp:9`.

### SaveAs and writeNamedSave
`src/game/src/autosave.cpp:9-11, 31-36`:
```cpp
constexpr const char* kAutosaveStem = "autosave";   // autosaveName(n): "autosave" + 2-digit number, :13-16
bool writeNamedSave(const std::filesystem::path& savesDir, const std::string& name, const content::SaveFile& save) {
    std::error_code error;
    std::filesystem::create_directories(savesDir, error);
    return content::writeSave(savesDir / (name + kSaveExtension), save);   // overwrites silently
}
```
`src/game/include/kr/game/autosave.hpp:14` `kAutosaveInterval = 600`; `:34` declares `writeNamedSave`. A reserved-stem predicate belongs beside `autosaveName` here (game) or in `menu` (menu cannot depend on game; check overview.md).

`src/game/src/shell.cpp:455-463`:
```cpp
bool Shell::saveAs(const std::string& name, const GameSession& session, const Camera& camera) {
    content::SaveFile save = currentSave(session, camera);
    save.session.lastSaveName = name;
    if (!writeNamedSave(m_options.savesDir, name, save)) {
        std::fprintf(stderr, "warning: cannot write the save %s\n", name.c_str());
        return false;
    }
    return true;      // lastSave in m_settings is NOT updated here
}
```
Wiring: `shell.cpp:651-663` passes `MatchScreen::SaveAs(...)` only `m_saveTemplate ? ... : MatchScreen::SaveAs{}`. `src/game/src/match_screen.cpp:89` `m_ui->panel().setSaveAvailable(static_cast<bool>(m_saveAs));` and `:207-212`:
```cpp
if (m_ui != nullptr && m_saveAs) {
    if (const std::optional<std::string> name = m_ui->panel().takeSaveRequest();
        name && m_saveAs(*name, m_session, m_input.camera())) {
        m_ui->panel().closeMenuPage(); // no message (ingame-menu.md); a failure stays on the page
    }
}
```
Save-disabled-without-template: `setSaveAvailable` exists; check `grep m_saveAvailable src/game/src/panel_ui.cpp` to see whether the button actually reads it (it was not in the lines I read: `m_menuSave = addButton(..., true)` at panel_ui.cpp:67 is always enabled).

### Where lastSave is written and read
- `src/data/include/kr/data/settings.hpp:66-72` `MenuMemory {mapRadio, mapPerRadio, std::string lastSave}`; JSON key `lastSave` read at `src/data/src/settings.cpp:94-95`, written `:137`.
- Only source of truth today: `LoadPage::m_lastSave`, set at `src/menu/src/load_page.cpp:223` (selection) and cleared at `:138` (deleted); `Menu::memory()` (`src/menu/include/kr/menu/menu.hpp:41-45`) copies it into `MenuMemory`; `Shell::saveSettings` (`shell.cpp:165`) and `switchLanguage` (`:442`) do `m_settings.menu = m_menu->memory()`. So writing `m_settings.menu.lastSave` from `saveAs` would be overwritten by the next `saveSettings`. IG5 and IG6 must agree: once `m_settings` is the owner, `LoadPage` reads/writes the shell's value and `saveSettings` stops copying.
- In-match Load: `LoadSidebar::update` returns the path (`src/menu/src/ingame_load.cpp:66-87`), `Transition::loadSave(path)`; shell `case LoadSave` (`shell.cpp:366-374`) has the path only. Set `m_settings.menu.lastSave = path.stem().string()` there and in `loadMatch` (`:596`, shared by the main Load page, whose own `m_lastSave` also updates: harmless once unified).

### Settings struct and load/save
`src/data/include/kr/data/settings.hpp:41-85` (`InputSettings{int scrollSpeed = 2}`, `GameplaySettings{bool autosave = true}`, `AudioSettings{sfxVolume, musicVolume, musicEnabled, shuffle}`, `DisplaySettings{windowWidth..., windowMode, vsync, loadFullFonts}`, `Settings{display, input, gameplay, audio, menu, language}`); `readSettings`/`writeSettings` `:91-94`.
`src/game/src/shell.cpp:160-190` `saveSettings()`: first `if (m_menu) { m_settings.menu = m_menu->memory(); ...display.windowMode/vsync/loadFullFonts, input, gameplay, audio, language from m_menu }`, then placement, then `writeSettings`. The identical copy block is repeated in `switchLanguage` (`:434-450`). These are the second copy (below).
Shell members (`shell.hpp:105`): `m_settings` "the one copy" for display application, but only until `m_menu` exists.

### Options page builder and how values are applied
`src/menu/include/kr/menu/options_page.hpp:30-65`: ctor `(tree, page, texts, display, input, gameplay, audio, languages)`; private copies `m_display, m_input, m_gameplay, m_audio` plus `update(tree, UiUpdate) -> OptionsAction{None, Back, Language, FullFonts}`; getters `display()`, `input()`, `gameplay()`, `audio()`, `language()`.
`src/menu/src/options_page.cpp:31-137` builds sections at fixed grid positions (880 wide, three 280 columns; `kPanelY = (kPageHeight - 620)/2 - 40`). Rows of interest:
```cpp
Section resolution(tree, page, kColumn1X, kPanelY, texts.text(240));
m_fullscreen = resolution.checkbox(texts.text(data::kTextFullscreenBorderless), true, display.windowMode == BorderlessFullscreen);
...
m_sfxVolume = sound.slider(texts.text(118), data::kMaxVolume, audio.sfxVolume);
m_musicVolume = sound.slider(texts.text(121), data::kMaxVolume, audio.musicVolume);
m_musicDisabled = sound.checkbox(texts.text(304), true, !audio.musicEnabled);
m_shuffle = sound.checkbox(texts.text(593), true, audio.shuffle);
m_vsync = graphics.checkbox(texts.text(307), true, display.vsync);
Section controls(tree, page, kColumn2X, rowTop, texts.text(301));
m_scrollSpeed = controls.slider(texts.text(591), data::kMaxScrollSpeed, input.scrollSpeed);
controls.disabledButton(texts.text(838));
m_autosave = gameplaySection.checkbox(texts.text(123), true, gameplay.autosave);
m_back = tree.addMenuButton({kColumn1X, backBottom - kBackHeight, kSectionWidth, kBackHeight}, texts.text(232), page);
```
`options_page.cpp:139-191` `update` writes each change into the page's copy (`m_input.scrollSpeed = change.value`, `m_gameplay.autosave = change.checked`, `m_audio.*`, `m_display.*`), returns `Back` on `m_back`. All layout is main-menu positioned (full 1024x768 page with helmet decor, `addHelmetDecor`), so the in-match modal needs either the same builder in a smaller panel or a reduced row set; `LanguageList` empty already skips column 3 (`:95`).
Applying: `Shell::menuFrame` (`shell.cpp:390-392`) `applyDisplay(m_menu->display()); applyAudio(m_menu->audio());` and `SettingsClosed` -> `saveSettings()` (`:399-400`); `applyAudio`/`applyDisplay` compare to `m_appliedAudio` / `m_appliedVsync`, `m_appliedMode` (`:132-148`). These run only in `menuFrame`, so nothing applies display or audio during a match today (a modal form needs them in the match frame too). Scroll speed and autosave: below.

### InGameMenuPage buttons
There is no `InGameMenuPage` class: the page is built inline in `PanelUi` (`src/game/src/panel_ui.cpp:50-98`). Settings is a disabled placeholder:
```cpp
// Settings waits for IG6; disabled until then.
m_menuLoad = addButton(m_menuRoot, kMenuLoadY, kMenuLoadText, true);
...
m_menuSave = addButton(m_menuRoot, kMenuSaveY, kMenuSaveText, true);
...
addButton(m_menuRoot, kMenuSettingsY, kMenuSettingsText, false);   // id not stored
m_menuGoals = addButton(m_menuRoot, kMenuGoalsY, kGoalsText, true);
m_menuQuit = addButton(m_menuRoot, kMenuQuitY, kMenuQuitText, true);
```
Click handling `panel_ui.cpp:643-668` (`m_menuLoad` opens Load page, `m_menuSave` calls `m_savePage.open(m_tree, m_savesDir, m_fingerprint, m_mapName)` then `openMenuPage(Save)`, quit/goals similar). Page enum `MenuPage {None, Menu, Quit, Goals, Load, Save}` (`panel_ui.hpp:427`), `textFocus()` is `m_menuPage == MenuPage::Save` (`:330`). `backMenuPage` (`panel_ui.cpp:507-514`) returns to Menu from Quit/Goals/Load/Save. Only the save-page chrome gaps: no page title (title text 110 is mentioned in `panel_ui.hpp:179` but only for the Menu page; the Save page has none: leftover).
Save page opened at `panel_ui.cpp:647-649`; presetName is `m_mapName` only (no last-save-name of this match: leftover; `session.lastSaveName` of a loaded save should be the preset).

### Adding a modal control to the match UiTree
Pattern: every modal is a full-window panel created in `PanelUi` and shown with `m_tree.setModal(root)` / `m_tree.clearModal()` (`src/ui/include/kr/ui/widgets.hpp:392-394`). Example `panel_ui.cpp:119-141`:
```cpp
m_pause = ui::addPauseOverlay(m_tree, ...);                // src/ui/src/pause_overlay.cpp:19, show :45
m_holdRoot = m_tree.addPanel({});  m_tree.control(m_holdRoot).visible = false;
...
m_resultsRoot = m_tree.addPanel({}); m_tree.control(m_resultsRoot).visible = false;
```
and `panel_ui.cpp:309-326` (`setModal(m_resultsRoot)`, `m_holdRoot` "after showPause, which takes the modal while it blocks"), `:214-215`/`:315-316` (`if (m_tree.modal() == root) m_tree.clearModal();`). A Settings modal added this way must keep the priority order pause < hold < results < settings (or the reverse; the popups own the input).

### GameInput::setScrollSpeed (does not exist yet)
`src/game/src/game_input.hpp:46-60` `GameInput::Options::scrollSpeed` (float, "read once per match", default `kScrollSpeed = 5.0F`); `game_input.cpp:1028-1029` passes `m_options.scrollSpeed` to `updateCamera`. `GameInput` holds `m_options` (ctor `:85`), so the setter is `void setScrollSpeed(float) { m_options.scrollSpeed = v; }`; the conversion `position * kScrollSpeedPerPosition` (`src/game/include/kr/game/camera.hpp:23`, 2.5) is at `shell.cpp:634-638`:
```cpp
const int scrollPosition = m_menu ? m_menu->input().scrollSpeed : m_settings.input.scrollSpeed;
GameInput::Options inputOptions{... .scrollSpeed = static_cast<float>(scrollPosition) * kScrollSpeedPerPosition, ...
```
`MatchScreen` owns `m_input` (`match_screen.cpp:85`) so it needs a pass-through (e.g. `MatchScreen::setScrollSpeed` or a per-frame read of a settings pointer).

### Autosave setting read
Today a callback is chosen once at `shell.cpp:656-659`:
```cpp
m_saveTemplate && (m_menu ? m_menu->gameplay() : m_settings.gameplay).autosave
    ? MatchScreen::Autosave([this](const GameSession& running, const Camera& camera) { autosave(running, camera); })
    : MatchScreen::Autosave{},
```
`match_screen.cpp:92-94` autosaves at tick 0 if set; `:123-125` at the results; `:289-296` per tick `if (tick % kAutosaveInterval == 0) m_autosave(...)`. For IG6 the callback must always be given when a template exists and `Shell::autosave` (`shell.cpp:465-470`) (or the interval lambda) tests `m_settings.gameplay.autosave` at call time.

### Second copy of a setting in the match
Yes. `OptionsPage` keeps `m_display/m_input/m_gameplay/m_audio` (options_page.hpp:62-65) fed at `Shell::openMenu` from `m_settings` (shell.cpp:423-428), and `Shell::saveSettings` and `switchLanguage` copy them back. `m_menu` survives the match (`closeMatch` only opens one if absent; `enterMatch` reads `m_menu->input()` and `m_menu->gameplay()` instead of `m_settings`). With a modal form editing a second `OptionsPage` instance in the match tree, values would diverge from the menu's until the shell reconciles; hence the owner-in-shell design. `ingame-menu.md:84-86` states the fix.

## Findings for implementers
- `m_menu` copies of `Settings`, plus `LoadPage::m_lastSave`, are what IG6 must unify; `lastSave` is the case where IG5 and IG6 collide (see lastSave above), so IG6 should land with or before the lastSave write of IG5, or IG5 writes `m_menu`-visible state.
- Save disabled without a template: `setSaveAvailable` is called (match_screen.cpp:89) but the button `m_menuSave` is created enabled (panel_ui.cpp:67); verify whether `setSaveAvailable` disables it (grep it) before adding code.
- Enter saves needs `Key::Enter` in `platform::Key` and a check in `SavePage::updateText`/`update`; EditBox deliberately knows no Enter.
- Names: ASCII-only is an `Input::onChar` filter (input.cpp:91); non-ASCII needs UTF-8 in `typedText` plus an `EditBox` aware of multi-byte caret steps (a larger change than IG5; keep ASCII unless the owner decides).
- Validation helper `isValidSaveName(std::string_view)` plus reserved stems (`autosave`, `autosave\d\d`, case-insensitive on Windows) should be a pure function with a unit test; `autosaveName` is in `game`, `menu` cannot see it (confirm in overview.md).
- Overwrite UI adds a label (TX 341) and a checkbox (TX 342) to `SavePage` at 0,260 and 0,280; `UiCheckChange` events are in `update.checkChanges` (as in OptionsPage). Save-page title and Back are chrome of `PanelUi`.
- Spec says the form has window mode, VSync, scroll speed, autosave; today's `OptionsPage` also has volume, music, shuffle (audio applies via `applyAudio`, menu-only). Reusing the page whole means audio rows appear; decide before IG6 (recommendation: keep them, as `applyAudio` is cheap and a player expects volume in a match, but it differs from the spec's list: owner call).
- Display and audio apply only in `menuFrame`; the match frame needs the same differential apply.
- `OptionsPage` layout is the full 1024x768 page (helmet decor, three columns), not a small modal; a match window may be smaller than 1024 wide? (window min is 1024x768, `settings.hpp:17-18`), so the page fits.

## Where a UI scale row goes (later slice)
- Main Options page: `options_page.cpp` after the Graphics section (`:58-64`, which already has disabled placeholder rows) or in Controls (`:66-69`); the value lives in a new `data::DisplaySettings` field (settings.hpp:24-39), read/written by `readSettings` (`settings.cpp` near `:94`) and `writeSettings` (`:137`), handled in `OptionsPage::update` radio/checkbox branch (`:140-174`).
- In-match form: the same `OptionsPage` instance builder, so one change adds the row to both; if IG6 uses a reduced row set, list scale there explicitly. A x1/x2/x3 choice fits `tree.addRadioGroup` (as the language radio `:100-101`) in a `Section`.
