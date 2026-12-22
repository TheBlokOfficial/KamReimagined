# editor-page-layout

**Goal.** The Map Editor menu page looks and behaves like KaM Remake's (r16397): filter panel, new-map panel, map list,
preview and description. Replaces the reduced page of [editor-page](editor-page.md).
**Design.** [editor-navigation.md](../../research/kam-remake/editor-navigation.md) Q1-Q3.
**Size.** read ~1800 / write ~1250, in two slices: A ~700 (complete look), B ~550 (remaining behaviour).

Reference paths are under `D:\Projekty\kam_remake_ref\src`: `K` = `gui/pages_menu/KM_GUIMenuMapEditor.pas`,
`M` = `mission/KM_Maps.pas`, `L` = `controls/KM_ControlsList.pas`, `S` = `controls/KM_ControlsSwitch.pas`,
`T` = `controls/KM_ControlsTrackBar.pas`, `E` = `controls/KM_ControlsEdit.pas`.

## Files to change

| File | Change | Slice |
|---|---|---|
| `src/ui/include/kr/ui/widgets.hpp`, `src/ui/src/widgets.cpp` | radio: none selected, uncheck, disabled item, row rounding | A |
| `src/ui/include/kr/ui/column_list.hpp`, `widgets.cpp` | picture cell that lights under the pointer (star) | B |
| `src/menu/include/kr/menu/map_editor_page.hpp`, `src/menu/src/map_editor_page.cpp` | rewrite to the table below | A, B |
| new `src/menu/include/kr/menu/map_editor_list.hpp`, `src/menu/src/map_editor_list.cpp` | pure filter and sort | B |
| `src/menu/src/menu.cpp` | ctor passes `importData`, `previewRules`, `memory`; `takeMapPreview` handles `Page::MapEditor`; `show` calls `open` | A |
| `src/data/include/kr/data/settings.hpp`, `src/data/src/settings.cpp` | editor memory and favourites | B |
| `src/menu` CMakeLists, `tests/CMakeLists.txt`, new `tests/menu/map_editor_list_test.cpp` | register | B |

## Public signatures

```cpp
// ui
struct RadioState { std::vector<std::string> items; std::vector<bool> enabled; // shorter = enabled
                    int selected = 0; /* -1 none */ bool allowUncheck = false; };
void UiTree::setRadioAllowUncheck(ControlId id, bool allow);
void UiTree::setRadioItemEnabled(ControlId id, int index, bool enabled); // disabling the selected item gives -1
// setRadioSelected accepts -1

// menu
struct MapEditorFilter {
    int kind = 0;                  // 0 single, 1 multiplayer, 2 downloaded
    int mode = -1;                 // -1 any, 0 building, 1 fighting
    int tag = -1;                  // -1 any, 0 special, 1 co-op
    std::optional<int> players;    // exact human locations
    std::array<bool, 6> sizes{true, true, true, true, true, true}; // XS..XXL
};
[[nodiscard]] bool passesEditorFilter(const content::MapEntry& map, const MapEditorFilter& filter);
// Stable: `order` is re-sorted in place, favourites first except when sorting by the favourite column.
void sortEditorMaps(std::vector<int>& order, std::span<const content::MapEntry> maps,
                    const std::vector<bool>& favourite, int column, bool reversed);

// MapEditorPage
MapEditorPage(ui::UiTree&, ui::ControlId page, const data::LocalizedTexts&, const content::MapCatalog& maps,
              const content::MapCatalog& mpMaps, const content::ImportData&, const content::MapPreviewRules&,
              const data::MenuMemory&);
void open(ui::UiTree&);                                         // re-queues the preview
[[nodiscard]] std::optional<content::MapPreviewImage> takePreview();
```

## Coordinates

Remake's menu page is a 1024x768 panel centred in the window (`gui/KM_InterfaceMainMenu.pas:118-119`), the same as
ours. **Page coordinates = the sum of the Remake parent-panel offsets and the control's Left/Top.** The table already
holds page coordinates. Checked against the Remake screenshot (page origin about 156, 98).

Parents: filter panel (60,30,220,500), size sub-panel (60,307,220,48), new-map panel (60,394,225,308), list panel
(305,30,440,708), info panel (768,50,199,688) (`K:171,207,222,261,295`).

Below 768 px window height Remake shrinks the page and moves bottom-anchored controls, and hides size radio rows
(`K:420-448`; anchors in the last column). Our `Menu::place` only shrinks the page box (`menu.cpp:109-118`), and this
work keeps that: anchors are recorded, not implemented. No other page does it.

## Widgets

No page title (ours at y 20 goes). No sprite beyond the frame of `addFramedPage`. Controls are white unless said;
Outline renders yellow by its own atlas. Bevel defaults: edge 0.75, back 0.4 (`controls/KM_ControlsBase.pas:17-18`),
equal to ours. "Menu" style = `addMenuButton` (GUIMain 9 stone, caption Metal centred). Anchors: TL = left, top (the
default); TB = top and bottom stretch; BL = bottom left. Margins are the offsets in the coordinates.

| # | Widget | Type / call | Style, sprite, colour | Font | Align | Anchors | x, y, w, h | Text (TX) |
|---|---|---|---|---|---|---|---|---|
| 1 | Filter header | `addLabel` | | Outline | left | TL | 66, 30, 220, 20 | 1168 |
| 2 | Kind frame | `addBevel` | | | | TL | 60, 50, 220, 68 | |
| 3 | Kind radio | `addRadioGroup`, 3 rows of 20 | check items | Grey | left | TL | 70, 58, 200, 60 | 590, 1118, 822 |
| 4 | Mode frame | `addBevel` | | | | TL | 60, 126, 220, 48 | |
| 5 | Mode radio | `addRadioGroup`, uncheckable | check items | Grey | left | TL | 70, 134, 200, 40 | 569, 570 |
| 6 | Tag frame | `addBevel` | | | | TL | 60, 182, 220, 48 | |
| 7 | Tag radio | `addRadioGroup`, uncheckable | item 2 grey (#888888) when disabled | Grey | left | TL | 70, 190, 200, 40 | 572, 571 |
| 8 | Count frame | `addBevel` | | | | TL | 60, 238, 220, 61 | |
| 9 | By player count | `addCheckbox` | | Grey | left | TL | 70, 246, 200, 20 | 1170 |
| 10 | Count slider | `addTrackBar`, maxValue 11, shown value + 1 | thumb GUI 132, width = text "12" + 24; disabled grey | Metal | centre on thumb | TL | 70, 274, 200, 20 | |
| 11 | Sizes frame | `addBevel` | | | | TL | 60, 307, 220, 48 | |
| 12-14 | XS, M, XL | `addCheckbox` x3 | | Metal | left | TL | x 70, 140, 210; y 315; 60x20 | literal |
| 15-17 | S, L, XXL | `addCheckbox` x3 | | Metal | left | TL | x 70, 140, 210; y 335; 60x20 | literal |
| 18 | Reset filter | `addMenuButton` | menu | Metal | centre | TL | 60, 363, 220, 20 | 1169 |
| 19 | New size header | `addLabel` | | Outline | left | TL | 66, 394, 188, 20 | 294 |
| 20 | New size frame | `addBevel` | | | | TL, TB | 60, 414, 220, 250 | |
| 21 | Width caption | `addLabel` | | Outline | left | TL | 68, 422, 88, 20 | 295 |
| 22 | Height caption | `addLabel` | | Outline | left | TL | 178, 422, 88, 20 | 296 |
| 23 | Width radio | `addRadioGroup`, 8 rows of 22.5 | check items | Metal | left | TL, TB | 70, 446, 88, 180 | 32..256 |
| 24 | Height radio | same | | Metal | left | TL, TB | 180, 446, 88, 180 | 32..256 |
| 25 | Width "-" | `addGameButton` | game stone GUI 402 | Metal | centre | BL | 68, 632, 20, 20 | "-" |
| 26 | Width field | `addBevel` + `addEdit`, digits | | Grey | left, text at +4,+3 | BL | 88, 632, W-40, 20 | |
| 27 | Width "+" | `addGameButton`, caption 1 px lower in Remake | game stone | Metal | centre | BL | 68+W-20, 632, 20, 20 | "+" |
| 28-30 | Height "-", field, "+" | as 25-27 | | | | BL | x 178, y 632 | |
| 31 | Create | `addMenuButton` | menu | Metal | centre | BL | 60, 672, 220, 30 | 297 |
| 32 | Main menu | `addMenuButton` | menu | Metal | centre | BL | 60, 708, 220, 30 | 232 |
| 33 | Maps header | `addLabel` | | Outline | left | TL | 311, 30, 428, 20 | 298 |
| 34 | Map list | `addColumnList`, rows 20, header 24, no grid lines | bevel edge 1, back 0.5; scrollbar 20 wide in menu stone | cells Metal, header Outline | header left | TL, TB | 305, 50, 440, 576 | |
| 34a | col favourite | offset 0 (w 22) | GUIMain 85 empty star, 77 favourite; +0.4 light under pointer | | | | | "" |
| 34b | col type | offset 22 (w 22) | GUI 657 building, 658 fighting | | | | | "" |
| 34c | col title | offset 44 (w 266) | text ABGR `0xFF9CF6FF`; downloaded `0xFFC9BBBB` | Metal | left | | | 287 |
| 34d | col R | offset 310 (w 25) | same colour | Metal | left | | | 1356 |
| 34e | col # | offset 335 (w 25) | same colour | Metal | left | | | "#" |
| 34f | col size | offset 360 (w 60 beside the scrollbar) | same colour | Metal | left | | | 288 |
| 35 | Load | `addMenuButton` | menu | Metal | centre | BL | 305, 636, 440, 30 | 299 |
| 36 | Rename | `addMenuButton`, always disabled | menu | Metal | centre | BL | 305, 672, 440, 30 | 1033 |
| 37 | Delete | `addMenuButton`, always disabled | menu | Metal | centre | BL | 305, 708, 440, 30 | 805 |
| 38 | Preview frame | `addBevel` (hidden with the panel) | | | | TL | 768, 50, 199, 199 | |
| 39 | Preview | `addMinimap` | renderer dynamic image, sepia, no markers | | | TL | 772, 54, 191, 191 | |
| 40 | Type label | `addLabel`, hidden when empty | | Metal | left | TL | 768, 259, 199, 20 per line | 571, 572, 1124 |
| 41 | Description | `addMemo(..., FontId::Game, page, 16)` | menu scrollbar | Game | left, word wrap | TL, TB | 768, 259+L, 199, 479 (L = label height) | |
| 42 | View readme | `addMenuButton`, disabled, shown only for a map with a PDF | menu | Metal | centre | BL | 768, 713, 199, 25 (memo then 449-L high) | 825 |

Sources: `K:173-311`, offsets `K:267-269`, list metrics `L:1276-1298`, numeric box `E:736-754,1004-1015`,
slider `T:70-102,253-261`, list paint `L:2003-2094`, icons `K:766-768`, `M:917-920`, colours `M:1042-1048`,
memo position `K:1099-1112`.

- W = width of "256" in the Grey font + 50, about 71.
- Remake's "Move to my maps" button (831) sits at Rename's place for a downloaded map (`K:282-285,628-630`). With no
  downloaded maps it is never visible; do not add it.
- Popups (delete, rename, move) are out of scope.
- Radio rows: Remake draws item i at `round(i * h / count)` with halves to even (`S:438`): 0, 22, 45, 68, 90, 112,
  135, 158. `drawRadio` uses `i * (h / count)` = 0, 22, 44 ... 154 (`widgets.cpp:1123-1124`). Use the rounding in
  drawing and `radioContains`; rows that divide evenly do not change.
- Header 1356 is "H" in English and "Rozmiar mapy:" in the Polish libx (`data/text/text.pol.libx:1284`), a wrong
  translation that the 25 px column clips to what looks like "R.". Using the id as is reproduces Remake.

## Behaviour

O = observable, I = internal.

### List kind and filters

| Tag | Rule | Source |
|---|---|---|
| O | Kind is the map's folder, not its player count: single = Maps, multiplayer = MapsMP, downloaded = MapsDL. Default single; the last kind is remembered | `K:180,740-742,1158`; `M:868-883` |
| O | Building/fighting: none by default; matches the mission mode. Clicking the selected item unchecks it | `K:183-188,743-744`; `S:276-282` |
| O | Special/co-op: none by default; item 0 matches the .txt special flag, item 1 co-op; uncheckable | `K:191-195,745-746` |
| O | Co-op is disabled while kind is single; disabling a selected co-op unchecks it | `K:612-619`; `S:373-381` |
| O | Player count: checkbox off by default; the slider (1..12, starts at 6) is disabled until it is on. When on, human locations must equal the value exactly. The position survives off/on | `K:198-205,592,747`; `T:78` |
| O | Sizes: all six checked; an unchecked class hides its maps; "???" maps are never hidden | `K:210-216,751-756` |
| O | All filters combine with AND, on every change | `K:737-759` |
| O | Reset: unchecks both radios and the count checkbox, disables the slider, checks all sizes. It does not change the kind or the slider position | `K:598-609` |
| I | Filters other than kind are not saved to settings; they last as long as the page | `K:580-595` |

Size classes by area X*Y: XS <= 48x48, S <= 80x80, M <= 128x128, L <= 176x176, XL <= 224x224, XXL <= 320x320, else
"???" (O, `utils/KM_CommonUtils.pas:591-599`). `content::mapSizeText` already does this. Remake's size cell has the
dimensions as its hover hint (`K:763`).

### Columns, sorting, selection

| Tag | Rule | Source |
|---|---|---|
| O | R = locations a human can take (all of them, not capped at 12); # = locations the mission declares, AI-only included | `M:809-817`; `K:762` |
| O | Default order: name ascending (natural order, "Map 2" before "Map 10"), favourites first; no header arrow | `K:164`; `M:1641-1662` |
| O | Header click: first click on a column sorts ascending as seen (A-Z, building first, small to large, few to many, favourites first), the next reverses. Arrow GUI 60 then 59 | `L:1155-1163`; `K:805-836`; `L:1266-1270` |
| O | Favourites stay on top under every sort except the favourite column itself | `M:1656-1662` |
| I | The method named `Desc` shows ascending: the merge takes the right item when `Compare` is true | `M:1679-1690` |
| I | The sort is stable over the previous order, so equal keys keep the earlier sort | `M:1681-1690` |
| O | Size sorts by area, not by class | `M:1643-1646` |
| O | Each kind remembers its selection (by map file checksum, plus name for multiplayer), saved. A filtered-out map is not selected but comes back when the filter lets it in. The list scrolls to the selection | `K:636-646,772-796,996-1025` |
| O | Typing letters jumps to the first title starting with what was typed; a pause of 1 s starts over | `K:270`; `L:490-521` |
| O | A click on the star toggles favourite, saves at once, and does not select the row or start a double click | `K:451-485`; `L:1765-1783` |
| O | Double click on a row = Load | `K:273,509` |

`R` as our data: count of `locations.locations` with `canBeHuman` (not `humanLocationCount`, which caps at 12).
`#` = `MapEntry::locCount`.

### Preview and description

| Tag | Rule | Source |
|---|---|---|
| O | Nothing selected: the whole info panel is hidden, frame included | `K:1113-1117` |
| O | Preview is drawn from the .map and .dat, no location picked, sepia; 4 px bevel | `K:298,1077-1078,166`; `minimap/KM_MinimapMission.pas:50-64` |
| I | We render it with `renderMapPreview(..., std::nullopt, colors)` and `fitMapPreview(..., 191)`, as the lobby does (full reveal, no markers). Remake's reveal for an empty location list was not traced; compare by eye | `map_preview.hpp:91-105` |
| O | Description: custom script parameters (red name, orange value), then the long description, a blank line, orange `[$00B0FF]` "Author:" + name, `[$7070FF]` "Version:" + version | `M:1012-1033` |
| O | Type label lines: co-op, special, playable as single player, in that order | `K:1090-1097` |
| O | "View readme" only when a localized `<name>.pdf` exists | `K:1083-1086`; `M:907-914` |

Reuse the text building of `SingleMapPage::showSelection` (`single_map_page.cpp:327-339`): TX 1148 and 1427, the same
colour tags. It uses `\n`; `\n` line breaks in `setMemoText` already work there. Custom script parameters are not in
`MapEntry`: omit them (they need a script preprocessor).

### New map

| Tag | Rule | Source |
|---|---|---|
| O | Radios and numbers: 32, 64, 96, 128, 160, 192, 224, 256. A radio click writes the number; a number equal to one of them checks its radio, else none | `K:144-145,543-577` |
| O | Default 128 x 128 (not 64: the constructor's value is overwritten from settings on show); the last size is saved | `settings/KM_GameSettings.pas:546-547`; `K:1159-1160` |
| O | Range 32..256. While typing, any value 0..256 is accepted; it is clamped to 32..256 on losing focus and on Create | `K:244-245,529-540`; `E:949-952` |
| O | "-"/"+": left click 1, right click 10, Shift+left 100, Shift+right 1000; holding repeats | `utils/KM_UtilsExt.pas:73-83`; `E:765-782` |
| O | Wheel over the box or its buttons: 1 per notch, 10 with Shift; Up/Down in the field: 1, 10 with Shift | `E:790-797,849-863` |

### Keys and enabled states

| Tag | Rule | Source |
|---|---|---|
| O | Esc = back to the main menu (popups first) | `K:883-893` |
| O | F5 rescans the maps; F2 rename; Delete key delete | `K:867-880` |
| O | The list has the focus on show (Up, Down, PgUp, PgDn, Home, End) | `K:1174` |
| I | The page's Enter handler only confirms popups (`K:870-875`). Whether the list control itself loads on Enter was not verified; keep our current Enter = Load | |
| O | Load, Delete, Rename enabled only with a selection; Create and Main menu always | `K:626-630` |

## Toolkit and catalog support

| Need | Now | Missing, where |
|---|---|---|
| Labels, bevels, menu and game buttons, checkbox | `addLabel`, `addBevel`, `addMenuButton`, `addGameButton`, `addCheckbox` | none |
| Radio | `addRadioGroup`, `setRadioItems`, `setRadioSelected` | -1, uncheck on second click, disabled item, row rounding (`widgets.cpp` radio code, lines 257-274, 754-, 1120-1142) |
| Slider with minimum 1 | `addTrackBar`, `value`, `thumbText`, `thumbWidth`, `changes` | none: value = players - 1. Our wheel up raises, Remake's lowers (`T:219`); keep ours |
| Numeric box | `addEdit` + `setEditLimits(id, 3, AllowedChars::Digits)` | composed in the page: clamp, buttons (`UiClick.button`, `modifiers`), wheel and Up/Down, clamp when `focusedEdit()` leaves. Hold-to-repeat and wheel on a non-slider have no `UiUpdate` event: leave out |
| List, header click, arrow, sort mark, double click, scroll, keys | `addColumnList`, `ListColumn`, `headerClicks`, `activations`, `setKeyList` | picture hover light for the star; a star click must not select the row: add an action-column flag to `ListColumn` whose press reports `{key, column}` instead (slice B) |
| Type-ahead search | none | `UiTree::keyColumnList` + a search column in `ColumnListState` |
| Cell hints (cut titles) | `hintWhenShort`, `clippedCellHint` | set it true. Size cell's dimensions hint: missing per-cell hint; leave out |
| Natural name order | `menu::naturalLess` (`lobby_setup.hpp:69`) | none |
| Human locations, special, co-op, mode, size, author, version | `MapEntry` (`map_catalog.hpp:32-41`) | custom script params, PDF presence (check the file in the page) |
| Size class | `content::mapSizeText` | none |
| Preview | `renderMapPreview`, `fitMapPreview`, `GameUi::setMenuPreview` via `Menu::takeMapPreview` (`shell.cpp:670`) | editor branch; the renderer holds one dynamic image, so every page with a preview must re-queue it when shown (check `SingleMapPage::open`, `LobbyPage`) |
| Favourites | `kStarSprite` 77 in `players_panel.cpp:43` | persistence in `Settings::menu`, key "kind/folder name" (`mapContentHash` reads whole files, too slow per map) |
| Remembered kind, size, selection | `Settings::menu` round trip (`shell.cpp:261,591`) | new fields `editorKind`, `editorWidth`, `editorHeight` (128), `editorMaps[3]`, `favouriteMaps` |
| Downloaded maps | no MapsDL folder or catalogue | see below |

**Graphics.** Nothing new is needed. GUI 132, 402, 590, 591, 59, 60, 657, 658 and GUIMain 9, 18, 77, 85 come from the
atlases that already hold all of `gui` and `guiMain` (`widgets.hpp:71-76`). GUI 657, 658 and GUIMain 85 are not used by
our code yet: confirm by eye.

## Visible but disabled, or inert

| Item | Reason |
|---|---|
| Rename, Delete | decided: dialogs out of scope; F2 and Delete keys do nothing |
| "Downloaded maps" radio item (and its Move button, never shown) | no downloaded-maps folder |
| "View readme" | no PDF viewer; shown only for a map that has a PDF |
| F5 rescan (no widget) | the catalogues are scanned by the shell when the menu opens |
| Short-window reflow | page is clipped as every other page |

## Steps

Slice A (complete look, ~700 lines):

1. Radio additions in `ui`.
2. Rewrite the page to the table: all 42 widgets, fixed columns, star and type icons, R and #, radios and boxes with
   default 128, Rename and Delete disabled. Kind radio, the two new-map radios, Load, Create and Back work.
3. Preview, type label, description; `Menu` wiring; hidden panel without a selection.
4. Delete the title and the old sub-text rows (`subTextColumn`).

Slice B (behaviour, ~550 lines):

1. `map_editor_list` test first, then filters, reset, co-op disable, slider enable, header sort.
2. Numeric box input, clamping, radio link, button multipliers, keys (no key list while an edit is focused, so
   Home/End go to the field).
3. Favourites, star column, type-ahead; remembered kind, size and selections in settings.

## Tests (no GL)

- `tests/menu/map_editor_list_test.cpp`: filters combine; count is exact; "???" survives size filters; default order is
  natural A-Z with favourites first; sort and reverse; ties keep the previous order.
- Settings round trip of the new fields (extend the existing settings test).
- Nothing for layout, per the project's test rule.

## Done when

Green; every row of the widget table present at its position; by hand next to Remake's page: filters, sort, star, sizes,
preview and description behave as above, Load and Create open the editor, and the page reopens with the same kind,
selection and size.
