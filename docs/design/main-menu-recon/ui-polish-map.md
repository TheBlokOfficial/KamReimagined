pinned to commit dfa42b9

# UI polish map: colour drop list, map-list sub-text, Load page

Tags: **O** observable, **I** internal. R = `D:\Projekty\kam_remake_ref\src` (Remake, behaviour only). Ours: `src/...`.

## 1. Colour dropdown flags stretched

The flag dropdown on the Single map page is Remake's `TKMDropColumns` (colour), not `TKMDropList` (`R\gui\pages_menu\KM_GUIMenuSingleMap.pas:232-237`: 80x20, `fntGrey`, one column offset 0, header off).

| Fact | Remake | Cite | Tag |
|---|---|---|---|
| List widget | `TKMColumnBox` of `aWidth`=80, `BackAlpha` 0.85, `DropCount` 10 | `controls\KM_ControlsDrop.pas:607-613,171` | O |
| List height | `Min(10, rows)*ItemHeight(20)` (+header if shown; header off here) | `KM_ControlsDrop.pas:745` | O |
| Scrollbar | 20 px wide (`fItemHeight`), shown only when rows exceed visible rows (`MaxValue <> MinValue`); colour list has 2 + up to 26 rows, so it is shown | `controls\KM_ControlsList.pas:1292,1585`; `KM_Defaults.pas:871` | O |
| Row paint width | `paintWidth = Width - 20` when bar visible, else `Width`; bevel, grid, selection use `paintWidth` | `KM_ControlsList.pas:2055-2058,2065,2089` | O |
| Cell image | `WritePicture(X+4, Y+1, availWidth, 20, [], ...)` with **empty anchors** = native sprite size, centred in `availWidth x 20`; `availWidth = PaintWidth - 4 - offset - 4` for the last column = 52 px | `KM_ControlsList.pas:1992-1995,2003-2009`; `render\KM_RenderUI.pas:494-530` | O |
| Closed box | same `DoPaintLine` with `PaintWidth = Width - 20` (button), so flag is the same native sprite centred in 52 px | `KM_ControlsDrop.pas:789` | O |
| Selection | `$88888888` fill + white outline, `paintWidth` wide | `KM_Defaults.pas:1052-1053`; `KM_ControlsList.pas:2089-2090` | O |

**Verdict on the owner's diagnosis.** Half right: Remake does reserve the 20 px bar (item column 60 wide, not 80), but the stretch is a second, independent cause: Remake never stretches the flag (empty anchors, native size), ours stretches it to the full item rectangle. Even with the bar reserved, ours would still stretch to 56 x 16. Native sprite size of rxGuiMain 30 is not verified (binary, not readable here); if the sprite is narrower than 52 px it is centred with empty margins.

Ours:
- `src/ui/src/widgets.cpp:271-276` `dropListBox`: width = box width (80), no bar, height = `min(items, kDropRows) * 20`. `kDropRows = 10`, `kDropRowHeight = 20` at `src/ui/include/kr/ui/widgets.hpp:318-319`.
- No scroll bar is drawn or hit-tested for the drop list at all (wheel only, `widgets.cpp:322-325`); the thumb/arrows in `drawListScrollBar` (`widgets.cpp:1022-1039`) are the shared column-list bar and are not used here.
- Flag drawn by `drawSwatch`:

```cpp
// src/ui/src/widgets.cpp:837-844
    // A colour row's swatch: rxGuiMain 30 stretched over `box` and tinted like a team flag.
    void UiTree::drawSwatch(render::UiDrawList& list, const data::Rgb8& color, Box box) const {
        Control image;
        image.sprite = guiMain(30);
        image.anchors = {true, true, true, true};   // all four anchors = stretch to box
        image.teamColor = color;
        drawImage(list, image, box, false);
    }
```

Callers: closed box `widgets.cpp:859-862` (box = `abs.x+2, abs.y+2, abs.width-abs.height-4, abs.height-4`, so 56x16) and open list `widgets.cpp:894-896`:

```cpp
// src/ui/src/widgets.cpp:893-896
            const DropItem& item = state.items[static_cast<std::size_t>(row)];
            if (item.swatch) {
                drawSwatch(list, *item.swatch, {box.x + 2, y + 2, box.width - 4, kDropRowHeight - 4});
            }
```

Open list box is 76x16, closed 56x16, so the two stretch differently and both differ from native.

### Design findings (1)
- Minimal fix A (the stretch): in `drawSwatch` (`widgets.cpp:837`) drop the stretch: use `spriteSize(guiMain(30))` for the draw size and centre it in the box (Remake: x = box.x + 4 + (52 - w)/2, y = row top + 1 + (20 - h)/2). One function, covers closed box and open list.
- Minimal fix B (the bar): in `dropListBox`/`drawDropList`/`updateDropdown` (`widgets.cpp:272,873,288-340`) reserve `kScrollBarWidth` (`column_list.hpp:36`) on the right when `items > kDropRows`, draw it, and use `width - 20` for row fill, selection and swatch box; closed box keeps `abs.width - abs.height`. Without B the list is 20 px wider than Remake's item column and the selection bar extends under where the bar would be.
- Shared widget: the drop list itself, not `ColumnList`. B could reuse `drawListScrollBar` only by refactoring it off `ColumnListState`; a plain bar (arrows + thumb) is needed for the drop (not required for the flag fix; A alone removes the stretch).

## 2. Map-list second line colour

| Fact | Remake | Cite | Tag |
|---|---|---|---|
| Title | `fColumns[2].Font := fntMetal`, cell colour `$FFFFFFFF` (white) | `KM_GUIMenuSingleMap.pas:193`; `KM_ControlsList.pas:378-391` | O |
| Sub-text font | `fColumns[2].HintFont := fntGrey` | `KM_GUIMenuSingleMap.pas:194` | O |
| Sub-text colour | tint `$FFB0B0B0` (a light grey multiplied onto the grey font) | `KM_ControlsList.pas:2020-2024` | O |
| Placement | title at `Y+4`, sub-text at `Y+1+ItemHeight div 2`, both `availWidth` wide, column align | `KM_ControlsList.pas:2015-2024` | O |
| Content | `TxtInfo.SmallDescSanitized` (the map's small description) | `KM_GUIMenuSingleMap.pas:372` | O |

Ours:

```cpp
// src/ui/src/widgets.cpp:1003-1011
                const bool sub = static_cast<int>(j) == state.subTextColumn && !listRow.subText.empty();
                // With a sub-text the two lines share the row: the title on the upper half, the hint below.
                const int textY = sub ? rowY + 4 : centredY(FontId::Metal, cells[j], rowY, state.rowHeight);
                drawText(list, FontId::Metal, cells[j], cellX + 4, textY + 2, options, width);
                if (sub) {
                    options.defaultColor = 0xFF888888U;
                    drawText(list, FontId::Metal, listRow.subText, cellX + 4, rowY + state.rowHeight / 2 + 2,
                             options, width);
                }
```

Cause: two differences, both darken the line. Ours uses `FontId::Metal` (Remake `fntGrey`) and tint `0xFF888888` (Remake `0xFFB0B0B0`). `FontId::Grey` exists (`widgets.hpp:43`) and fonts multiply by colour (`UiGlyphMode::Multiply`, `widgets.hpp:50`).

### Design findings (2)
- Change `widgets.cpp:1008-1009`: font `FontId::Grey`, colour `0xFFB0B0B0U`. Two tokens, in the shared column list (only the map list sets `subTextColumn = 2`, `single_map_page.cpp:148`), so no page change. Vertical offsets already match Remake plus the shared +2 font pad.
- Unverified: exact tint of the `fntGrey` glyph texture itself (binary); the result is Remake's formula, not a measured pixel.

## 3. Load page

Remake's list (`R\gui\pages_menu\KM_GUIMenuLoad.pas:96-108`): `TKMColumnBox` at (22, 86) 956x450, glyph font `fntMetal`, header font `fntOutline`, `ItemHeight` default 20, header height default 24 (`DEF_HEADER_HEIGHT`, `KM_ControlsList.pas:1278,1282`), no lines, no `Header.Height`/`ItemHeight` override on this page.

| Col | Header | Offset | Align | Sort (Asc method / Desc method) | Cite |
|---|---|---|---|---|---|
| 0 | `''` (no glyph, no caption) | 0 | left | mode | `KM_GUIMenuLoad.pas:99-101,391-394` |
| 1 | TX_MENU_LOAD_FILE (TX 318) | 22 | left | file name A-Z / Z-A | `:395-398` |
| 2 | TX_MENU_LOAD_DATE (TX 770) | 440 | left | date | `:400-403` |
| 3 | TX_MENU_LOAD_MAP_NAME (TX 1382) | 580 | left | map title | `:405-408` |
| 4 | TX_MENU_LOAD_TIME (TX 1383) | 805 | left | time | `:409-412` |
| 5 | TX_MENU_LOAD_GAME_VERSION (TX 1384) | 885 | left | version | `:413-416` |

TX ids are as ours use them (`load_page.cpp:67-71`); not re-verified against the text file here.

- **Icon column (O):** column 0 (22 px) shows a mission-mode sprite per row: `rxGui 657 + (mode = fighting)`, i.e. 657 build, 658 fight (`KM_GUIMenuLoad.pas:352`); header cell blank.
- **Sort (O):** header click toggles: new column starts `sdDown`, same column flips down/up (`KM_ControlsList.pas:1155-1164`); `sdDown` maps to the `...Desc` method. Indicator rxGui 60 for down, 59 for up, 10x11 at `columnLeft + columnWidth - 14`, `AbsTop + 6` (`:1266-1270`), only when `OnColumnClick` is set. The click handler sorts and refills (`KM_GUIMenuLoad.pas:384-424`).
- **Date direction is inverted (O):** `smByDateAsc` is `A.ts > B.ts` (newest first), `smByDateDesc` oldest first (`res\KM_Saves.pas:519-520`); so a first click on Date (`sdDown` to Desc) gives oldest first.
- **Default (O):** page starts with `SortIndex = -1`, `sdNone`; `Load_Sort(nil, -1)` falls to the `else`, `smByFileNameAsc` (A-Z by file name), no arrow drawn until the first click (`KM_GUIMenuLoad.pas:486,417-421`; `KM_ControlsList.pas:1077-1078`). The constructor default `smByFileNameDesc` (`res\KM_Saves.pas:95`) is overridden at show time. Our page opens newest-first with the arrow on Date (`load_page.cpp:72-73,97-101`), a visible difference; log in deviations.md or align (owner's call).
- **Bar and columns (O):** `ColumnIdForScroll = 2`: when the bar appears, offsets of columns 2..5 shift left by 20 so nothing sits under it (`KM_ControlsList.pas:1531-1546`). Header width = list width minus bar (`:2060`).
- **Selection (O):** `$88888888` fill + white outline of 1 + (lines? 1:0) = 1 px when focused (this page has no lines); unfocused `$66666666` + light grey (`KM_Defaults.pas:1052-1055`; `KM_ControlsList.pas:2075-2091`). Ours draws a 2 px outline always (`widgets.cpp:970-977`); this is the same on the map page, where lines are on, so it is right there only.

Ours:

```cpp
// src/menu/src/load_page.cpp:26-28,65-73
        // Remake's header offsets 0, 22, 440, 580, 805, 885 without the mode icon column, which has no
        // content here.
        constexpr int kDateColumn = 1;
...
        m_list = tree.addColumnList({kListX, kListTop, kListWidth, kListHeight}, page);
        ui::ColumnListState& list = tree.columnList(m_list);
        list.columns = {{22, texts.text(318), render::kNoUiSprite, ui::TextAlign::Left},
                        {440, texts.text(770), render::kNoUiSprite, ui::TextAlign::Left},
                        {580, texts.text(1382), render::kNoUiSprite, ui::TextAlign::Left},
                        {805, texts.text(1383), render::kNoUiSprite, ui::TextAlign::Left},
                        {885, texts.text(1384), render::kNoUiSprite, ui::TextAlign::Left}};
        list.sortColumn = kDateColumn; // newest first, the only order
        list.sortDescending = true;
```

Why each symptom:
- **Rows and headers too tall (I):** `ColumnListState` defaults `rowHeight = 40`, `headerHeight = 40` (`column_list.hpp:42-43`, chosen for the map list, `single_map_page.cpp` never overrides). The Load page does not set them; Remake's Load page uses 20 and 24.
- **Rows wider than headers (I):** the first column starts at offset 22 so the header strip has no bevel over x 0..22, while the body bevel, grid and selection start at x 0 (`widgets.cpp:924,959,972`). The 22 px icon column was dropped instead of kept.
- **Sort does nothing (I):** `LoadPage::update` (`load_page.cpp:161-209`) never reads `update.headerClicks` (the map page does, `single_map_page.cpp:406-410`); `open` sorts once, newest first (`load_page.cpp:97-101`). The widget reports the click already (`column_list.cpp:132-135`).

### Design findings (3)
- `load_page.cpp:67-71`: add the first column `{0, "", kNoUiSprite, Left}` and shift nothing else (offsets already Remake's), restoring header cover for x 0..22; put the mission-mode sprite (`tree.gui(657/658)`, from `SaveHeader::mode`, `src/content/include/kr/content/save_file.hpp:39`) in `list.addRow(..., icons)` at `load_page.cpp:144`, cell 0 `""`; the icon uses `icons[0]` which `drawColumnList` already places at cell left + 4 (`widgets.cpp:984-995`). Update `kDateColumn` to 2 and the shifted cell indices.
- `load_page.cpp` after `columns`: `list.rowHeight = 20; list.headerHeight = 24;` (the header bevel/text centring already follows `headerHeight`, `widgets.cpp:909,926,940`).
- Sorting: handle `update.headerClicks` in `LoadPage::update`; keep `m_sortColumn`/`m_sortDescending`, first click on a column = descending arrow (Remake's sdDown), same column toggles; comparators per column table above (date: arrow-down = oldest first in Remake, mirror it); re-run the stable sort in `open` through a shared `sortEntries()` and `refill`. No new widget API: `ColumnListState::sortColumn/sortDescending` (`column_list.hpp:50-51`) already draw the arrow.
- Shared fix: partly. Defect 2's sub-text change and the default 20/24 heights could move to `ColumnListState` defaults only if the map page then sets 40/40 explicitly (it relies on defaults today); smaller and safer is to set 20/24 on the Load page only. Scroll-bar shift (`ColumnIdForScroll`) is not needed while the last columns keep clipping under the scissor, but with the bar visible our last column (Version, 885 + ~71 px) stays within `listW` (`widgets.cpp:918`), same as Remake only approximately; leave until the owner sees it.
- Unverified: pixel text colour of the Load row tints (`clSaveLoadOk/Try/Error`, not asked); whether Remake draws the mode glyph at native size (it does: `WritePicture(..., [], ...)` empty anchors, `KM_ControlsList.pas:2003`).
