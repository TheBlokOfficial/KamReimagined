# Map: a tab stays lit after its page is gone

Size (read/write): 800/120. One implementer.

## Goal

The side panel shows one thing at a time, and a tab is drawn pressed only while its own page is that thing. The lit
state is derived from what is shown, in one place per panel.

## Diagnosis (from code, not run)

**Editor panel: the reported bug.** `src/game/src/editor/side_column.cpp:209` sets `down = i == m_pages.tab()`, the
remembered tab. A selection is a page without a tab laid over that tab's page
(`src/game/src/editor/page_switch.hpp:34-42`), and `PageSwitch::showsTab()` (`:44-46`) already says whether the tab's
own page is shown. Its comment says that button "is then drawn pressed", but the drawing never asks it; only the
close-on-second-click test does (`side_column.cpp:123-124`).

**Match panel: the plain case works, the structure is fragile.** `PanelUi::activeTab()`
(`src/game/src/panel_ui.cpp:675-686`) looks only at the page flags, never at whether a house or group page is up.

- A map click cannot select while the build page is open (`game_input.cpp:962-965`).
- With the menu open, `showGroup`/`showHouse` clear `m_menuPage` (`panel_ui.cpp:891-893`, `:907-909`) but do not redraw
  the chrome; a later `showStats` call happens to do it (`game_input.cpp:109-113`).
- With statistics or distribution open, a per-frame patch closes them one frame late (`game_input.cpp:327-333`).
- A selection from the message log or Space (`match_screen.cpp:316-324`) with the build page open selects, but the
  build page stays and hides the object (`showBuild` runs after `showSelection`). Remake shows the object.
- Inference: while input is frozen (`updateFrozen`, `game_input.cpp:128-149`) a menu tab click opens the menu without
  removing a group or house page already shown, because nothing re-applies the selection.

## Tab rows and page switches

| Row or switch | Where | Affected |
|---|---|---|
| Editor tabs Terrain, Town, Players, Menu | `side_column.cpp:119-130`, `:208-210` | yes, the bug |
| Editor selection page, problems list (never opens yet) | `page_switch.hpp` | covered by `showsTab()` |
| Match tabs Build, Distribution, Statistics, Menu | `panel_ui.cpp:675-699`, `:1082-1099` | structural fix |
| Match menu sub-pages (load, save, quit, goals) | `panel_ui.cpp:694-698` | follow the menu tab |
| Sub-tabs (Town, Players, distribution wares), player squares, Layers button | inside their pages or not tabs | no |

## After the object is deselected

| Panel | Ours today | Remake (Observable) | Proposal |
|---|---|---|---|
| Editor | the tab's page and tool return (`page_switch.hpp:34-42`; `docs/design/editor.md:419-423`) | selecting hides all pages (`KM_InterfaceMapEditor.pas:1487-1505`); its tabs are never drawn pressed (no `Down` set on `Button_Main`, `:305-309`) | keep: page returns and its tab lights again |
| Match | selection closes the page for good; panel empty | selecting calls `SwitchPage(nil)`: four tabs, no page (`KM_InterfaceGamePlay.pas:3971-3994`, `:693-699`); deselect only hides the object page (`:4199-4203`), no earlier page returns | keep: nothing returns |

Remake also deselects on a tab click (`KM_InterfaceGamePlay.pas:601-604`), as ours does. Statistics stays open when
its own house icons select a house: keep that.

## Signatures and changes

`page_switch.hpp`:

```cpp
// The tab drawn pressed: the open tab while its own page is shown, else kNoEditorTab.
[[nodiscard]] int litTab() const noexcept { return showsTab() ? m_tab : kNoEditorTab; }
```

`side_column.cpp`: line 209 `down = i == m_pages.litTab()`; lines 123-124 use `i == m_pages.litTab()`.

`panel_ui.{hpp,cpp}`: add `bool m_houseShown`; `activeTab()` returns -1 first when `m_group || m_houseShown`;
`showGroup` and `showHouse` end with `applyChrome()`; `openMenuPage` removes the group and house pages (apply null,
reset `m_group`, `m_houseShown`), so the menu cannot lie over an object page. `showBuild`, `showStats` and
`showRatios` with a model already remove them and must clear `m_houseShown` too.

`game_input.{hpp,cpp}`: the source of "which page" is here, so selecting closes pages where it happens:

```cpp
// A selection takes the panel: build, statistics and distribution close.
void closePages() noexcept; // leaveBuild(); m_statsOpen = false; m_ratiosOpen = false;
```

- Call it from `select`, `selectUnit`, `selectHouse` (`game_input.hpp:96-116`).
- `cycleHouse` (`game_input.cpp:303-306`) must keep the statistics page: set `m_house`, clear `m_selection`, `m_unit`,
  `m_joining`, `m_confirmDemolish` without closing pages.
- Delete the patch at `game_input.cpp:325-333`; `m_statsHouse` then has no reader and goes (`game_input.hpp:258`,
  `.cpp:305`, `:392`).
- One behaviour change: clicking on the map the house last picked from statistics now opens its page, as in Remake.

## Steps

1. `litTab()` and the two uses in `side_column.cpp`.
2. `PanelUi`: derivation and redraw.
3. `GameInput`: `closePages()`, `cycleHouse`, remove the patch.

## Critical tests

- `tests/game/editor_input_test.cpp` (beside line 166): `litTab()` is none while the selection page is open, the tab
  again after it closes.
- `tests/game/panel_ui_test.cpp` (`makePanel`, `click`): open the menu tab, `showHouse`/`showGroup` with a model: no
  tab is `down` and the menu page is hidden; with a group shown, clicking the menu tab hides it and lights only Menu.

Checks: `tools/check.ps1 -Filter "^game\."`.

## Done when

Editor: with any tab open, selecting a house, unit or group leaves no tab pressed; Esc or empty ground brings the page
and its pressed tab back. Match: a tab is pressed only while its page is visible, including a selection from the
message log with the build page open.

## Files

`src/game/src/editor/{page_switch.hpp,side_column.cpp}`, `src/game/include/kr/game/panel_ui.hpp`,
`src/game/src/panel_ui.cpp`, `src/game/src/game_input.{hpp,cpp}`, `tests/game/{editor_input_test,panel_ui_test}.cpp`.
