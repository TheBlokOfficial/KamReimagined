pinned to commit 3cc1f62

# M10 polish map: Options page (helmet, Gameplay, Asian fonts, Back, label)

Tags: **O** Observable, **I** Internal. **R** = `D:\Projekty\kam_remake_ref` (read only, layout only). Remake grid, `Checkbox`, our excerpts of widgets, pages, settings and window are in [m10-map.md](m10-map.md) and not repeated. All coordinates below are relative to the options panel (origin = abs x 72, y 54) unless marked abs.

## 1. Remake geometry of the sections we keep

| Tag | Item | Remake (x, y, w, h) | Src |
|---|---|---|---|
| O | Panel | x `(1024-880)/2 = 72`, y `(768-620) div 2 - 20 = 54`, w 880, h `parent.Height - 54` | R src/gui/pages_common/KM_GUICommonOptions.pas:152-154,170 |
| O | Helmet | GUIMain sprite 6, abs (705, 220), size `Round(207*1.3) x Round(295*1.3)` = 269 x 383 or 384 (Delphi rounds .5 to even: 384), ImageStretch, Anchors left. It is the FIRST child of the panel, so it is drawn under every section; the bevels are translucent and the helmet shows through the language list | KM_GUICommonOptions.pas:173-178 |
| O | Column 1 stack | Resolution `(0,0,280,175)`; Graphics y 193 (175+18), h 165 (bottom of the Brightness bar + 15); Videos after | KM_GUICommonOptions.pas:186-188,264,289,318 |
| O | Graphics rows | LerpRender (10,30), LerpAnims (10,50), **VSync (10,70,260,20)**, Shadow (10,90), Brightness bar (10,110,256). Fullscreen is in Resolution at (10,30,260,20) | KM_GUICommonOptions.pas:270,294,298,306,314 |
| O | Column 2 stack | Sound (0,175); **Controls y 198** (175+18+5), h 120; Replays/Mods follow | KM_GUICommonOptions.pas:194-198,368,390-391 |
| O | Controls rows | **scroll bar (10,27,256)**, caption TX 591; Keybindings button (10,77,260,30) skipped by us | KM_GUICommonOptions.pas:396-403 |
| O | Gameplay | x 300, y after Controls: `318+18+5 = 341`, then `+40-20*(sum of text lines - 2)` = **361** when the three strings are one line each; h = `top + 23`. Rows at 27, 47, 67, 87 (x 10, w 256, h 20): **Autosave TX 123 (y 27)**, then skipped: Autosave at game end (`TX_MENU_OPTIONS_AUTOSAVE_AT_GAME_END`), Make save points, Save ware distribution. Game-only rows (beacons, colour mode) are not in the menu. With only Autosave, h = 27+23 = 50 | KM_GUICommonOptions.pas:407-482; R KM_TextIDs.inc:138 |
| O | Language panel | x 600, y 0, 280 x `30 + rows*20`; label (6,0,**242**,20); bevel (0,20,280,`10+rows*20`); radio (28,27,220,rows*20); flags (6, 28+i*20, 16, 11) | KM_GUICommonOptions.pas:548-562 |
| O | Asian fonts | A second bevel `(0, 30+rows*20+10, 280, 30)` (gap 10 below the list bevel) and a checkbox `(10, 30+rows*20+17, 260, 20)`, caption **TX 830** "Load Asian fonts", fntMetal | KM_GUICommonOptions.pas:565-570; R KM_TextIDs.inc:339 |
| O | Back / Main menu | `(0, bottomLine, 280, 30)`, bsMenu, TX 232, **`bottomLine = 30 + localeCount*20 + 10`**: its top equals the top of the Asian fonts bevel, so it sits level with it, in column 1. Esc = Back | KM_GUICommonOptions.pas:153,227-229; KM_GUIMenuOptions.pas:83-87 |

Locale count here: `gResLocales.Count`. The install has 29 `text.*.libx` (D:\Gry\KaM Remake Beta r16397\data\text) and ours lists only locales with a libx (game_ui.cpp:100-104), so rows is 28 or 29: Back at y 620 abs 674..704, fonts bevel the same rows (abs 674..704), the language list bevel ends at y 610. (Count not verified against `locales.txt` row by row.)

**Design findings (positions).**

- Panel origin and height already match: our `kPanelX = 72`, `kPanelY = (768-620)/2-20 = 54` (options_page.cpp:10-12) equal Remake's formula with parent 1024 x 768 (`MENU_DESIGN_X/Y`, R src/common/KM_Defaults.pas:25-26; panel at R src/gui/KM_InterfaceMainMenu.pas:118,136). Language is at x 600, y 0 in both. The real differences are: all our sections sit in column 1 (`addSection(... x = 0)`, options_page.cpp:34,40), Controls is at y 98 not 198 in column 2, Back at y 196 not `bottomLine`, no helmet, no fonts bevel.
- Remake leaves a top gap in each column for sections we do not have (Resolution 193 px in column 1, Sound 193 px in column 2). Keeping Remake's y would leave an empty top-left and top-middle, with Language at the top right.
- Proposed layout (ours, rows only): column 1 **Graphics y 0**, rows Fullscreen (10,30) and VSync (10,50) as now, h 80; column 2 **Controls y 0** (x 300, h 80, bar (10,27,256,40)), **Gameplay y = 80 + 18 = 98** (h 50, Autosave (10,27,256,20)); column 3 as now plus the fonts bevel/checkbox; Back `(0, 30+rows*20+10, 280, 30)`. Tops of all three columns align at 0, like Remake's Language.
- Helmet: add `tree.addImage` for GUIMain 6 at abs (705-72, 220-54) = (633,166) in the panel frame, or abs (705,220) in our page frame (our `addSection` already adds `kPanelX/kPanelY` to coordinates, so use abs 705,220), size `stretched(tree, 6, 705, 220)` (main_page.cpp:31-34 gives 269 x 383, 1 px from Remake's 384), created BEFORE the first section so it is under the bevels. `stretched` and `addPageDecor` (main_page.cpp:38-49) are in main_page.cpp; `addPageDecor` already draws sprite 6 with the logo and "Reimagined", which the Options page must not get (Remake's page has the helmet only). Expose a `addHelmetDecor(tree, page)` or make `stretched` visible via `main_page.hpp`.

## 2. Panel origin and height, ours vs Remake

- Remake: `Panel_Options = TKMPanel(parent, (parent.Width - 880) div 2, (parent.Height - 620) div 2 - 20, 880, ...)` inside `Panel_Menu` of 1024 x 768 centred on the screen (KM_InterfaceMainMenu.pas:118; KM_GUICommonOptions.pas:170).
- Ours: pages are `{0,0,1024,768}` placed centred by `placePage` (menu.cpp:14,65-68); `kPanelY = 54` matches. No change needed to origin constants. Height has no visible effect (a transparent panel).
- Bottom check: 54 + 620 + 30 = 704 abs, inside 768 and inside our frame (-18..1053 x 804 per menu.cpp:15 of m10-map).

## 3. Our own strings

- **No mechanism exists.** `LocalizedTexts::text(id)` reads only the `text.<code>.libx` of the Remake install along `languageChain` (localized_texts.hpp:14-39, libx_file.hpp). "Reimagined" is a hard-coded English literal at main_page.cpp:46-48 ("Not localised", deviation #51, deviations.md:336-342); the product/version name is `core/version.cpp:10`. `assets_src/` holds only JSON game data (no texts; map list `maps.json` is copied by cmake/KrMaps.cmake). Unverified: how `assets_src` JSON is located at runtime (no `assets_src` in CMakeLists.txt; the `content` module loads it).
- Options for "Full screen (borderless)":
  1. Concatenate `text(308) + " (borderless)"`: English only in every language; reject.
  2. A per-language overlay file `assets_src/texts/ui_texts.json`, `{ "<key>": { "eng": "Full screen (borderless)", "pol": "Pełny ekran (bez ramki)" } }`, read with the other data files and merged into `LocalizedTexts` as an extra library at the END of the chain (so a language without an entry falls back to `eng`); ids are keys above Remake's range (verify max id of the libx files before choosing, e.g. 10000+). A caller uses `texts.text(kTextFullscreenBorderless)`. Fits CLAUDE.md "no strings in code tables" and gives "Reimagined" a home too (all pages). Cost: a loader and ~60 lines; language fallback is existing logic.
  3. A constexpr table in the menu module: simple, but strings in code and one more place per language.
- **Recommend 2**, starting with two languages (eng, pol); other languages fall back to English. The font needs the glyphs of the language (Polish letters are in the atlas Remake itself uses for `pol`; parenthesis is in every font; both unverified in the binary fonts). Move the "Reimagined" literal to the same file at the same time or note it as backlog.

## 4. Asian fonts

**Remake behaviour (O).**

- Checkbox disabled and shown checked when the current locale has `NeedsFullFonts` (locales.txt field 4, R src/res/KM_ResLocales.pas:107); otherwise checked = `GFX.LoadFullFonts` (KM_GUICommonOptions.pas:604-605). Default setting False (R src/settings/KM_GameSettings.pas:407, saved at :612).
- Click: stores `LoadFullFonts`; **if checked and the fonts are not already full, applies live**: `OnToggleLocale(current code, gpOptions)` reloads texts and fonts and recreates the whole menu back on the options page (KM_GUICommonOptions.pas:705-714; KM_GameApp.pas:323-359 with a loading page, TX `TX_MENU_NEW_LOCALE`). Fonts are only ever upgraded: `LoadLocaleFonts` loads full when `LoadLevel <> fllFull` and (setting or locale needs) (R src/res/KM_Resource.pas:236-241). **Unchecking has no live effect**: fonts stay full until the next start, when `LoadMainResources(locale, LoadFullFonts)` decides (R src/KM_GameApp.pas:214; KM_Resource.pas:228-231).

**Ours (I).**

- `loadUiLanguage(kamDir, language)` picks `atlasSet = locale->needsFullFonts ? All : FirstOnly` (game_ui.cpp:106-107) and reads every font with it (:108-117), stored in `UiLanguage::atlasSet` (game_ui.hpp:45). Callers: `loadUiAssets` at startup (application.cpp:71; game_ui.cpp:62) and `Shell::switchLanguage` (shell.cpp:247-262). `GameUi::setLanguage` already handles a changed atlas set (game_ui.cpp:201-208), so an upgrade needs no new graphics code.
- **Minimal change**: a `bool fullFonts` parameter on `loadUiLanguage` and `loadUiAssets` (condition `locale->needsFullFonts || fullFonts`), passed from a new persisted `data::Settings` bool (default false; add to settings.hpp and its read/write in settings.cpp, not read here), same JSON path as `display`. `LocaleInfo::needsFullFonts` is already available to the page through `LanguageList::locales` (libx_file.hpp:58; options_page.cpp:59).
- **Live apply**: reuse the language path. A new `OptionsAction::FullFonts` -> `MenuRequest::Kind::LanguageChosen` with the current code, or a flag `fullFonts` on the request; `Shell::switchLanguage(code)` then passes `m_settings.<fullFonts>` and ends in `showOptions()` as it does now (shell.cpp:247-262). Copy the new value into `m_settings` there like `display`/`input` (shell.cpp:253-256) or the page loses it on rebuild. Unchecking: store only, no reload (same as Remake). Disabled + checked state: `Control::enabled = false` and `value = 1`; `clickable()` already requires `enabled` (m10-map.md 2.2).

## 5. Open decisions (recommendation first)

1. **Layout of the kept sections.** Recommend moving up to y 0 in columns 1 and 2 (tops aligned with Language), Gameplay under Controls at y 98, Back at `30+rows*20+10`. Alternative: Remake's y (Graphics 193, Controls 198), empty tops. Taste call for the owner.
2. **Section for Fullscreen.** Remake has Fullscreen in Resolution, not Graphics; ours keeps both rows under TX 305 "Graphics" (as now). Keep.
3. **Own strings**: overlay JSON (section 3, option 2). The label text pair above is proposed wording; the owner decides it (a visible text, deviation #52 "pełny ekran bez ramki").
4. **Fonts live apply**: recommend as Remake (upgrade live, downgrade at restart). A deviation only if the owner wants unchecking to apply at once; not recommended (reload cost, no benefit).
5. **Helmet size 383 vs 384**: ignore (1 px).
6. **Autosave row**: bind to `Settings::gameplay.autosave` (settings.hpp:39-40); the apply is "read when the match starts", like scroll speed; check where `autosave` is read in shell (not verified here).
7. **TX 830 and TX 123 in all libx files**: not verified (libx binary-ish, not read); the chain falls back to English when a language lacks them.
