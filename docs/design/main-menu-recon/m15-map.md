pinned to commit ab47991

# M15 code map: language switch on the fly (reload texts and fonts, rebuild the menu), language row on the Options page

Tags: **O** Observable, **I** Internal. Remake refs in `D:\Projekty\kam_remake_ref` (**R**), read only. Game install **INST** = `D:\Gry\KaM Remake Beta r16397`.

## 1. Design findings

- **Correction to the brief.** `data::Settings` has no language field today (only `display`, `input`, `menu`: src/data/include/kr/data/settings.hpp:47-52). M15 adds it, with its yyjson key. `ApplicationOptions::language = "pol"` is the only carrier (game/application.hpp:55). `runApplication` loads `UiFiles` (line 58) before it reads settings (60-68): the order must flip, and `--lang` must beat the stored value (needs "was given" state, since the default "pol" cannot tell).
- **What a switch really reloads (I).** `UiFiles` = `gui`, `guiMain` sprites (consumed by `GameUi::create` into the GPU atlas; not language-dependent), `fonts`, `texts`, `language`, `languageChain`, `atlasSet` (game_ui.hpp:37-46). Language-dependent: `texts`, `languageChain`, `language`, and `fonts`/`atlasSet` only when the locale's `needsFullFonts` changes (chn, jpn, kor = 1; the other 24 = 0, INST locales.txt). Font files are the same six `*.fntx` for every locale (game_ui.cpp:93-94); the codepage column is parsed (libx_file.cpp:180) and used nowhere else in our code. So a switch between two Latin/Cyrillic locales needs only new texts plus chain, no font reload (inference from the code; the `.libx` charset question is outside this map).
- **Font pointers (I).** `UiFont.font` points at `*m_fonts` (heap, stable address; game_ui.hpp:90-91). Switching to or from full fonts changes each font's atlas count: `firstPage` offsets in `treeAssets` (game_ui.cpp:116-122) and the renderer's pages (`setFontPages`, game_ui.cpp:132-138; it clears and recreates, ui_renderer.cpp:442-445) must both be redone. After that both trees (menu, `PanelUi`) must be rebuilt, since they copied `UiAssets` by value.
- **Who holds what.** Menu pages copy caption strings into the tree at construction (options_page.cpp:30-43, menu.cpp:28-37); none keeps a `LocalizedTexts` reference (ctor params only, `const&`). `PanelUi` owns a `LocalizedTexts` copy (panel_ui.hpp:137) and `GameUi::texts()` reads it (game_ui.hpp:77). Other consumers read `m_ui->texts()` at use: `startMatch` (shell.cpp:271), `GameInput` via `panel.texts()` (game_input.cpp:534-650). `MapCatalog::scan(mapsDir, languageChain)` resolves per-map texts at scan (shell.cpp:224-225), so the catalogue must be rescanned too. `endMatch` calls `resetPanel()`, which rebuilds the panel from `m_panel.texts()` (game_ui.cpp:178-180): `resetPanel` must therefore see the new texts.
- **Rebuilding the menu in place is simple (I).** `Shell::openMenu()` is the only constructor call; state to carry is public: `m_menu->memory()`, `display()`, `input()` (menu.hpp:34-38), exactly what `saveSettings` already reads (shell.cpp:126-131). Missing: a way to start on Options (`Menu` ctor always `show(Page::Main)`, menu.cpp:39) and the Options-page values being restored into the new `OptionsPage` (ctor takes display, input, so that works). Add `Menu::showOptions()` (or a start-page parameter). Single-map page state beyond `MenuMemory` (selection scroll, colour `m_lastColor`) is lost, but the switch happens on Options, from where Back goes to Main: nothing visible is lost.
- **Match case (O/I).** The language row exists only in the main menu (main-menu.md:51; Options is menu-only today). Remake asserts no game is running on a switch (R KM_GameApp.pas:325). Nothing to do for a paused match; the in-game options window later omits the row.
- **Remake control (O).** Column 3 of the options panel, a 280-wide panel titled TX 310, one radio row per locale (20 px pitch, font metal, title = `locales.txt` Title in English, e.g. "Polish") plus a 16x11 flag icon per row (GUIMain sprite `FlagSpriteID`, clicking the flag selects the row). A second 30-px section below holds the checkbox "Load Asian fonts" (TX 830). Applies live on the radio change; the whole interface is recreated and the player returns to the Options page, after a loading page with TX 316 for one frame.
- **Size.** 27 locales: panel height 30 + 27*20 = 570 (+40 with the fonts section); our `kPanelY` = 54 on a 768 page (options_page.cpp:12), so 54+610 = 664 fits, with column 3 at x = 600 inside the 880 panel (options_page.cpp:8-9).
- **Languages available (O).** 27 rows in INST `data/locales.txt`; 27 `.libx` there plus `vie`, which has no row so Remake never shows it (research gui-texts.md:35). Our `readLocales` already parses all seven fields incl. `flagSpriteId`, `title` (libx_file.hpp:54-62); nothing in `assets_src/` or the CMake import touches locales (the UI files are read from the install directly, game_ui.cpp:40-62, "ADR-0003's temporary shortcut" 53).

## 2. Open decisions (recommendations in section 6)

D1 List source and filter; D2 flags; D3 fonts checkbox; D4 loading frame; D5 where the setting is stored and `--lang` precedence; D6 whether `Menu` reports the choice or holds a callback.

## 3. How texts load today (our code)

| Step | Where | Src |
|---|---|---|
| Called once at start, before settings are read | `loadUiAssets(resolveKamDir(options), options.language)` | game/src/application.cpp:58 |
| Unknown code warns and falls to `eng` | locales.txt read here and the `LocaleList` thrown away after `languageChain` | game_ui.cpp:62-88 |
| Atlas choice by locale | `needsFullFonts ? All : FirstOnly` | game_ui.cpp:90-91 |
| Fonts | six files `outline grey metal game mini antiqua` | game_ui.cpp:15-16,92-101 |
| Moved into UI | `GameUi::create(std::move(*uiAssets), assets->houses)`; `gui` sprites only for the atlas, march pivots and cursors | application.cpp:77-80; game_ui.cpp:139-161 |
| Menu is built from the UI's tree assets and texts | `m_menu.emplace(m_ui->assets(), m_ui->texts(), MapCatalog::scan(..., m_ui->languageChain()), importData, m_settings.menu, m_settings.display, m_settings.input)` | shell.cpp:223-227 |

```cpp
// game_ui.hpp:37-46
struct UiFiles {
    std::vector<data::RxxSprite> gui;     // GUI.rxx
    std::vector<data::RxxSprite> guiMain; // GUIMain.rxx
    UiFonts fonts;
    data::LocalizedTexts texts;
    std::string language;                   // the code in use, which is "eng" after an unknown --lang
    std::vector<std::string> languageChain; // language, its fallback, English: for per-map texts
    data::FntxAtlasSet atlasSet = data::FntxAtlasSet::FirstOnly;
};
```

```cpp
// game_ui.cpp:106-131 (condensed)
ui::UiAssets treeAssets(const render::UiAtlasMap& atlas, const UiFiles& assets,
                        std::span<const data::RxxSprite> houses, const UiFonts& fonts) {
    result.atlas = atlas;
    result.spriteSizes = ui::spriteSizesOf(assets.gui, render::uiFlagSprites(houses), assets.guiMain);
    std::uint32_t firstPage = 0;
    for (i...) { result.fonts[i] = {&fonts[i], assets.atlasSet, firstPage, tinted ? Mask : Multiply};
                 firstPage += fonts[i].atlases.size(); }
}
GameUi::GameUi(renderer, UiFiles assets, houses)
    : m_renderer(...), m_fonts(std::make_unique<UiFonts>(std::move(assets.fonts))),
      m_panel(treeAssets(m_renderer.atlas(), assets, houses, *m_fonts), std::move(assets.texts)),
      m_languageChain(std::move(assets.languageChain)) { ... m_renderer.setFontPages(pages); ... }
```

Note: `treeAssets` needs `gui` and `houses` only for `spriteSizes`; both are gone after startup (application.cpp:99-101 clears houses; `GameUi` keeps neither). A switch must reuse `m_panel.tree().assets().spriteSizes` and `atlas` and swap only `fonts`/`atlasSet` entries.

```cpp
// game_ui.hpp:64-81 (the surfaces a switch touches)
void drawMenu(const menu::Menu& menu, render::Viewport framebuffer);
[[nodiscard]] const ui::UiAssets& assets() const noexcept { return m_panel.tree().assets(); }
void resetPanel();
[[nodiscard]] const data::LocalizedTexts& texts() const noexcept { return m_panel.texts(); }
[[nodiscard]] const std::vector<std::string>& languageChain() const noexcept { return m_languageChain; }
// private: std::unique_ptr<UiFonts> m_fonts; PanelUi m_panel; std::vector<std::string> m_languageChain;
```

```cpp
// data/libx_file.hpp:54-62 and localized_texts.hpp:17,62
struct LocaleInfo { std::string code; std::string title; int codepage = 0; bool needsFullFonts = false;
                    int flagSpriteId = 0; std::string fallbackCode; std::string translatorCredit; };
std::vector<std::string> languageChain(const LocaleList& locales, std::string_view languageCode);
LocalizedTextsResult loadLocalizedTexts(const std::filesystem::path& dataDir, std::string_view languageCode);
```

## 4. Shell and menu ownership

```cpp
// game/src/shell.hpp:49-65 (members)
ApplicationOptions m_options;  data::Settings m_settings;  platform::Window m_window;  ...
StartupAssets m_assets;  std::optional<GameUi> m_ui;  ...
std::optional<menu::Menu> m_menu;  std::optional<MatchScreen> m_match;
bool m_pendingStart = false;  // the loading page is up; the next menu frame builds the match
```

```cpp
// shell.cpp:196-212 menuFrame: requests from the menu
const menu::MenuRequest request = m_menu->update(m_window.input(), size);
applyDisplay(m_menu->display()); // the Options page changes it live
switch (request.kind) {
case StartMission: ... case Quit: ...
case SettingsClosed: saveSettings(); break;
```

```cpp
// shell.cpp:122-131 what leaves the menu into settings
if (m_menu) { m_settings.menu = m_menu->memory();
              m_settings.display.windowMode = m_menu->display().windowMode;
              m_settings.display.vsync = m_menu->display().vsync;
              m_settings.input = m_menu->input(); }
```

```cpp
// shell.cpp:159-165 the one-frame loading page pattern to reuse for the switch
if (m_menu && !m_pendingStart) { m_menu->showLoading(); m_pendingStart = true; }
...
case Transition::Kind::None: if (m_pendingStart) { m_pendingStart = false; startMatch(...) }
```

```cpp
// menu.hpp:24-55 (Menu): ctor always starts on Main; Page enum private
Menu(ui::UiAssets assets, const data::LocalizedTexts& texts, const content::MapCatalog& maps,
     const content::ImportData& importData, const data::MenuMemory& memory,
     const data::DisplaySettings& display, const data::InputSettings& input);
void showLoading() { show(Page::Loading); }
// menu.cpp:120-125 Options page
case Page::Options:
    if (Escape || m_options.update(update) == OptionsAction::Back) { show(Page::Main);
        return {.kind = MenuRequest::Kind::SettingsClosed, .match = {}}; }
```

`MenuRequest` has kinds None, StartMission, Quit, SettingsClosed (menu.cpp:79,107,123); a `LanguageChosen` kind with the code is the natural addition. `endMatch` (shell.cpp:229-238) calls `m_ui->resetPanel()` and, if the match came from the command line, `openMenu()`.

## 5. Our Options page and widgets

```cpp
// menu/src/options_page.cpp:8-23 (the grid; "more sections slot into columns 2 and 3")
constexpr int kPanelWidth = 880; constexpr int kPanelX = (kPageWidth - kPanelWidth) / 2;
constexpr int kPanelY = (kPageHeight - 620) / 2 - 20;  constexpr int kSectionWidth = 280;
constexpr int kBlockSpan = 18; constexpr int kSectionHeight = 80;
void addSection(ui::UiTree& tree, ui::ControlId page, int y, const std::string& title) {
    tree.addLabel({kPanelX + 6, kPanelY + y, 270, 20}, title, ui::FontId::Outline, page);
    tree.addBevel({kPanelX, kPanelY + y + 20, kSectionWidth, kSectionHeight - 20}, page); }
// options_page.cpp:27-44 ctor: texts 305 (Graphics), 308, 307, 301 (Controls), 591, back 232; no language
// options_page.cpp:46-66 update(): checkChanges, changes (track bar), clicks (Back)
```

Widgets available: `addRadioGroup(box, parent)`, `setRadioItems(id, items)`, `setRadioSelected(id, i)`, `UiRadioChange{control, index}` in `UiUpdate::radioChanges` (ui/widgets.hpp:200-203,220,243-247,297-299); `addCheckbox`; page icons via `tree.guiMain(n)` (menu.cpp:16; `addIcon`). A Remake-style row needs `radioChanges` handling in `OptionsPage::update` (none yet) and a click on the flag icons (Remake's `FlagClick`, R KM_GUICommonOptions.pas:843-844) if wanted.

## 6. Remake: texts and the language control (verbatim, R)

| Tag | Finding | Src |
|---|---|---|
| O | Column 3 at left 600 holds only the language panel | R src/gui/pages_common/KM_GUICommonOptions.pas:200-204 |
| O | Panel 280 wide, height `30 + Count*20`; label TX 310 at (6,0,242,20) outline; bevel (0,20,280,10+Count*20); radio group at (28,27) 220 wide, font metal, rows from `gResLocales[I].Title`; flag `TKMImage` at (6, 28+I*20, 16x11), sprite `FlagSpriteID` of rxGuiMain, click selects the row | KM_GUICommonOptions.pas:548-563 |
| O | Second bevel (0, 30+Count*20+10, 280x30) with checkbox TX 830 "Load Asian fonts" at (10, 30+Count*20+17, 260x20); disabled and checked when the locale needs full fonts | KM_GUICommonOptions.pas:567-570,604-605 |
| O | Only in the menu options (`if not IsMenu then Exit`) | KM_GUICommonOptions.pas:544-545 |
| O | A radio change fires `OnToggleLocale(code, gpOptions)` at once and exits (interface recreated) | KM_GUICommonOptions.pas:717-721 |
| O/I | Switch: shows loading page with TX 316, frees the menu interface, reloads locale resources and fonts (only if full fonts newly needed), recreates the main menu and returns to the Options page; no game may run | R src/KM_GameApp.pas:323-360 |
| I | Fonts: `fllFull` reloads only when not already full and (checkbox or locale `NeedsFullFonts`); never downgrades without a restart | R src/res/KM_Resource.pas:236-241 |
| I | Language kept in settings as `Locale` (`DEFAULT_LOCALE`), attribute in the game-common node; unknown code falls back to English | R src/settings/KM_GameSettings.pas:428,633,756-759 |
| I | Remake codepage use: texts are read as ANSI with the locale's `FontCodepage` (R KM_ResTexts.pas:129-131); fonts record a codepage from the file name (KM_ResFonts.pas:223-228). Ours reads `.libx` and `.fntx` directly with no codepage step | R res files named |
| O | Text ids: TX 310 "Language:", 316 "Loading new locale", 830 "Load Asian fonts" | R KM_TextIDs.inc:339,342,356 |

```
// INST data/locales.txt header and rows used by the list (27 rows, order = list order)
//Code, Title, Codepage, FullFonts, FlagSpriteID, Fallback Locale, TranslatorCredit
bel, Belarusian, 1251, 0, 71 ...   ptb, Brazilian Portuguese, 1252, 0, 48 ...
chn, Chinese, 1252, 1, 69 ...      cze, Czech, 1250, 0, 49, svk ...   eng, English, 1252, 0, 45 ...
jpn, Japanese, 1252, 1, 72 ...     kor, Korean, 1252, 1, 78 ...       pol, Polish, 1250, 0, 47 ...
svk, Slovak, 1250, 0, 52, cze ...  ukr, Ukrainian, 1251, 0, 68 ...
```

Titles are English names, not native (O); the list is alphabetical by code, not by title (e.g. "Brazilian Portuguese" sits between Belarusian and Bulgarian).

## 7. Recommendations

- **D1 List.** Use the `LocaleList` read at startup (keep it in `UiFiles`/`GameUi`, expose `locales()`), in file order like Remake, filtered to codes whose `text/text.<code>.libx` exists in the install (no dead rows). Titles as in the file.
- **D2 Flags.** Include them, drawn from `guiMain(FlagSpriteID)` (same sprites, no new graphics; checks CLAUDE.md "never new graphics"); click on a flag selects its row as Remake does. Cheap (~15 lines).
- **D3 Fonts checkbox.** Omit. Full fonts follow `needsFullFonts` of the locale only; the Remake checkbox exists to save memory/startup time on Windows. Deviation to note in deviations.md if the owner counts a missing row as visible.
- **D4 Loading frame.** Reuse `showLoading()` plus the `m_pendingStart`-style pending flag (one frame), with TX 316 on the loading label (today the label is TX 314 only); skip if the reload is shown to take well under a frame, measure first.
- **D5 Storage.** `data::Settings::language` string (default empty = use `--lang`/default "pol"); `--lang` explicitly given wins for the run and is not written back; a switch on the Options page writes it at Back or exit (same path as the other options, shell.cpp:207-209 and 122-143). Validate against `locales.txt` on read (unknown falls to eng with the existing warning).
- **D6 Reporting.** `OptionsAction::Language` plus `MenuRequest::Kind::LanguageChosen {code}`; the shell does the reload (the menu module stays free of `game`). Rebuild order: (1) `GameUi::setLanguage(UiFiles-lite)` swapping texts, chain, and fonts/atlasSet if changed, then `setFontPages` and a new `PanelUi` with the old `spriteSizes`; (2) `openMenu()` with `m_menu->memory()/display()/input()` carried over, then `showOptions()`; (3) rescan the map catalogue with the new chain; (4) update `m_settings.language`.
- **Split loader.** Split `loadUiAssets` into the sprite part (once) and `loadUiLanguage(kamDir, locales, code)` (texts, chain, fonts) so a switch does not re-read GUI.rxx or GUIMain.rxx.
- **Tests (critical only).** Settings round trip of `language`; `languageChain` for `svk`/`cze` pair (existing data tests cover chain); a scenario cannot express the UI, so none.
