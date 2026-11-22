pinned to commit 7ba39fd

# M4 code map: error page and routing of match-load errors

## 1. Our code

**Transition** (`src/game/src/transition.hpp:16-40`): `Kind { None, StartMission, LoadSave, EndMatch, Quit, ShowError }`, field `std::string text; // ShowError`, factory `Transition::showError(std::string text)`. Nothing produces it today.

**Shell loop** (`src/game/src/shell.cpp:102-146`, the load-relevant parts):

```
104  if (m_ui && !m_options.startMatch) { openMenu(); } else if (!startMatch()) { return 1; }
115  case StartMission:
116      if (m_menu && !m_pendingStart) { m_menu->showLoading(); m_pendingStart = true; }
120      else if (!startMatch()) { return 1; }
127  case ShowError: std::fprintf(stderr, "error: %s\n", transition.text.c_str()); return 1;
130  case None:
131      if (m_pendingStart) { m_pendingStart = false; if (!startMatch()) { return 1; } }
```

So the menu path fails at `shell.cpp:133-135` (second frame after the loading page). The command-line path (`--map`, no menu) fails at `:106` and `:120` and must keep exiting with 1.

**startMatch** (`shell.cpp:186-216`): `bool`, error is a local `std::string error`:

```
192  if (!m_options.scenarioPath.empty()) { scenario = loadStartingScenario(m_options, m_assets, error); ... }
199  } else {
200      content::MatchRequest request = m_menuRequest ? *m_menuRequest : commandLineRequest(m_options);
201      m_menuRequest.reset();
205      content::AssembleResult assembled = content::assembleMatch(request, m_assets.sim, m_assets.importData);
207      if (assembled.ok()) { setup = std::move(assembled.setup); } else { error = std::move(assembled.error); }
213  if (!scenario && !setup) { std::fprintf(stderr, "error: %s\n", error.c_str()); return false; }
```

`m_menu` is still alive during `startMatch` (reset only when the match is emplaced; see m3-map.md:36 for the `m_menu.reset()` note, but the current `startMatch` ends at `shell.cpp:257-259` with `m_match.emplace(...)` and no `m_menu.reset()`; the menu now persists, `endMatch` calls `m_menu->onMatchEnded()` at `:183`). `shell.hpp:51-54`: `std::optional<menu::Menu> m_menu; bool m_pendingStart; std::optional<content::MatchRequest> m_menuRequest;`.

**Error type** (`src/content/include/kr/content/match_assembly.hpp:31-36`): `struct AssembleResult { std::optional<MatchSetup> setup; std::string error; /* empty on success */ bool ok() }`. Failure is a returned string, no exceptions (`grep catch|throw` in `shell.cpp`: none).

**Menu API** (`src/menu/include/kr/menu/menu.hpp:18-45`):

```
21  Menu(ui::UiAssets assets, const data::LocalizedTexts& texts);
24  [[nodiscard]] MenuRequest update(const platform::Input& input, platform::FramebufferSize framebuffer);
29  void showLoading() { show(Page::Loading); }
32  void onMatchEnded() { show(Page::SinglePlayer); }
35  enum class Page : std::uint8_t { Main, SinglePlayer, Loading, Count };
41  std::array<ui::ControlId, static_cast<std::size_t>(Page::Count)> m_pages{};
43  MainPage m_main;  SinglePlayerPage m_single;
```

`texts` is not stored by `Menu` (only used in the constructor). `MenuRequest{Kind{None,StartMission,Quit}, match}` in `main_page.hpp:14-19`; `kPageWidth=1024, kPageHeight=768` `:21-22`.

**Page build and switch** (`src/menu/src/menu.cpp`):

```
22-25  Menu::Menu(...) : m_tree(...), m_background(...),
         m_pages{addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree)},   // one per Page, same order
         m_main(m_tree, m_pages[0], texts), m_single(m_tree, m_pages[1], texts) {
29-31  // Loading page has no class: only a label
       m_tree.addLabel({512 - 300, kPageHeight / 2 - 20 - 10, 600, 20}, texts.text(314), ui::FontId::Outline,
                       m_pages[static_cast<std::size_t>(Page::Loading)], ui::TextAlign::Center);
35-42  void Menu::show(Page page) { m_current = page; for each page: ui::showPage(m_tree, m_pages[i], i == page);
                                   m_tree.control(m_main.version()).visible = page == Page::Main; }
63-94  switch (m_current) { case Main: ...; case SinglePlayer: if Escape -> show(Main); switch (m_single.update(update)) {... case Back: show(Page::Main);} case Loading: case Count: break; }
```

Note `addFramedPage` draws the frame (GUIMain 18) on every page (`menu.cpp:13-18`); the Loading page gets it too.

**A page with a back button** (`src/menu/src/single_player_page.cpp:30-58`, `single_player_page.hpp:14-23`): class ctor `(UiTree&, ControlId page, const LocalizedTexts&)`, calls `addPageDecor(tree, page)` (`main_page.hpp:26`), `tree.addMenuButton({x,y,w,h}, texts.text(232), page)` stores the id, `update(const ui::UiUpdate&)` loops `update.clicks`, left button, `click.control == m_back` returns an action enum.

**UI widgets** (`src/ui/include/kr/ui/widgets.hpp`): `FontId { Outline, Grey, Metal, Game, Mini, Antiqua, Count }` `:40`; `addLabel(Box, std::string text, FontId, ControlId parent = kNoControl, TextAlign = Left)` `:203-204`; `Control::wrap` `:131` (word wrap at box width); `text_layout.hpp:16`: `'|'` and `'\n'` end a line, so the Remake `||` convention works as is. The label text can be changed later through `tree.control(id)` (as `house_panel.cpp:181` does with an empty label; `Control::text` assumed, not read).

## 2. Remake behaviour (Observable)

`src/gui/pages_menu/KM_GUIMenuError.pas:31-53`:

```
38  Panel_Error := TKMPanel.Create(aParent, 0, 0, aParent.Width, aParent.Height);   // whole window, stretches
40  TKMLabel.Create(Panel_Error, W div 2, H div 2 - 20, gResTexts[TX_MENU_ERROR], fntAntiqua, taCenter)   // title
41  Label_Error := TKMLabel.Create(Panel_Error, 8, H div 2 + 10, W - 16, 200, '...', fntGrey, taCenter); WordWrap := True
44  Button_ErrorBack := TKMButton.Create(Panel_Error, 100, 630, 224, 30, gResTexts[TX_MENU_BACK], bsMenu)   // AnchorsCenter
36/50-53  OnEscKeyDown := BackClick;  BackClick -> fOnPageChange(gpMainMenu)
56-60  Show(aText): Label_Error.Caption := aText; Panel_Error.Show
```

Shown by `KM_InterfaceMainMenu.pas:332-335` (`gpError: fMenuError.Show(aArgument)`). Texts (`data/text/text.eng.libx`): TX 315 (line 314) "An Error Has Occurred!" (title, TX_MENU_ERROR), TX 232 (line 231) "Back to Menu" (button), TX 630 (line 619) "An error has occurred while parsing the file %s" (`TX_MENU_PARSE_ERROR`, `KM_TextIDs.inc:935`). Load failures: `KM_GameApp.pas:791` `loadError := Format(TX_MENU_PARSE_ERROR, [missionFullFilePath]) + '||' + E.ClassName + ': ' + E.Message; StopGame(grError, loadError)` (also `:748` for saves, `:885` with path '-'). Back goes to the Main page (not Single Player). The page is not framed by the Remake panel stretch: it fills the window, so on a 1024x768 window the title is at (512, 364) and the button at x=100 of the (centred) page (anchors centre; with the 224 width it sits left of the centre in the reference too). Menu background and frame remain as on the other pages (in Remake the main-menu panel is shared; assumed, not verified here). Also Esc = Back.

Already in `docs/research/kam-remake/menu-shell.md:82` and `:18`.

## 3. Load errors on our side

| Source | Failure type | Text today |
|---|---|---|
| `assembleMatch`, bad map file | `AssembleResult.error` string, `match_assembly.cpp:61-62` | `cannot load map '<path>': <loader message>` |
| `loadMapFile` (`original_map.cpp:21,147,208,225`) | `OriginalMapResult.error` | `map tile looks: <kind>: <msg>`, the file reader's message or `data::toString(error)` |
| generated world | none (cannot fail) | none |
| `--scenario` (`loadStartingScenario`, `shell.cpp:193`) | `error` out-parameter | command-line only, never from the menu |
| mission problems | no failure: `notes` warnings printed to stderr (`match_assembly.cpp:64-78`) | not an error page case |

The menu today can only start the generated default (`menu.cpp:83`, `.match = {}`), so in practice the menu path cannot fail until the map-picking page (later milestone) sets `mapPath`. The text is developer-shaped (English, has paths, internal enum names), not a TX string; Remake's equivalent is `Format(TX 630, [path]) + '||' + detail`. No exceptions are thrown by these paths (not verified for allocation failure or inside `buildWorld`).

## Design findings

1. Shape: `Menu::showError(std::string text)` plus `Page::Error` (4th page), a small `error_page.hpp/.cpp` (`ErrorPage` class like `SinglePlayerPage`: title label TX 315 `Antiqua` centred at (512, 364); message label `Grey`, `wrap`, box {8, 394, 1008, 200} centred; Back button TX 232 224x30 at (100,630)... see decision 1; `update` returns `ErrorAction::Back`). `Menu::update` case `Page::Error`: Escape or Back -> `show(Page::Main)`. About 80 lines in menu, `menu.cpp` ctor adds a 4th `addFramedPage`, `Menu::m_pages` size follows `Page::Count`.
2. Shell: `startMatch` keeps returning `bool` but the menu path must not `return 1`. Simplest: at `shell.cpp:131-136` when `m_menu` exists, call `m_menu->showError(<text>)` instead of `return 1`; `startMatch` needs to hand the text out (new `std::string&` out-parameter or a `m_lastError` member; ~15 lines). Alternatively `startMatch` returns `std::optional<std::string>`/`Transition`. The `ShowError` case at `:127-129` then applies `menu.showError(text)` if `m_menu`, else stderr + `return 1` (the command-line case). Also `m_menuRequest` is already reset at `:201`; clear `m_pendingStart` before showing.
3. The stderr print at `shell.cpp:214` should stay (log) as well as the page text.
4. Text shape: wrap `assembleMatch`'s error as `Format(TX 630, path)` + `||` + detail needs the path separately; `AssembleResult.error` only has a combined string. Decision 2.
5. Tests: only a headless check is practical (`Menu::showError` then `update` Escape returns to Main); real map failure cannot be triggered from the menu yet, so the manual check needs a temporary request with a bad `mapPath`. Open: test via `tests/menu` if such a target exists (not checked).
6. Estimated size ~120 lines as the roadmap says.

**Open decisions**
1. Button position: Remake's (100, 630) is in window coordinates of a wide window with AnchorsCenter; our page is a fixed 1024x768 centred panel, so a 1:1 copy puts the button at the left. Take it as page coordinates (100, 630) like Remake at 1024 wide, or centre it (x = 400)? Remake's own look at 1024 is (100,630); I recommend that (faithful).
2. Error text: keep the developer text `cannot load map '<path>': <detail>` under TX 315, or add the TX 630 sentence with the path (needs the path in `AssembleResult` or the shell's `m_menuRequest`, which has `mapPath`, so the shell can format it without a content change). Recommendation: shell formats `TX 630 %s` + `||` + `error` (needs the `%s` substitution helper; none checked).
3. Back goes to Main (Remake), not to Single Player (where the player came from). Recommendation: Main, as Remake.
