# L-fix recon: visual defects 1, 2, 4, 8

Reference: `D:\Projekty\kam_remake_ref` (r16397, c24539f), paths below are relative to its `src\`. Ours: paths from the
repo root. Tags: **Observable** = the player sees it, **Internal** = how Remake does it.

Read/write estimate for the implementer (beyond the excerpts below): **read ~60 / write ~45 lines**
(all four fixes are in `src/ui` plus one line in `src/menu`; no data file, no test needed: pixel tests of visual
choices are excluded by CLAUDE.md). The ~40k build cost comes on top.

Files the implementer touches: `src/ui/src/popup.cpp`, `src/ui/src/widgets.cpp`,
`src/ui/include/kr/ui/widgets.hpp` (one declaration), optionally `src/ui/src/drop_columns.cpp` is not touched.

---

## 1. Create server / Find by IP / Password panel background

**Observable.** The framed backdrop (rxGuiMain 15) is drawn at its natural pixel size with its top-left at
(-20, -75) relative to the 320x300 form panel at (362, 250). It is not stretched.

**Remake (`gui\pages_menu\KM_GUIMenuMultiplayer.pas:142-146`, same at `:164-168`, `:188-192`):**
```
Panel_MPCreateServer := TKMPanel.Create(aParent, 362, 250, 320, 300);
Panel_MPCreateServer.AnchorsCenter;
  TKMBevel.Create(Panel_MPCreateServer, -2000,  -2000, 5000, 5000);
  TKMImage.Create(Panel_MPCreateServer, -20, -75, 340, 310, 15, rxGuiMain);
  TKMBevel.Create(Panel_MPCreateServer,   0,  0, 320, 300);
```
The image gets no anchors argument, so `controls\KM_ControlsBase.pas:471-472` defaults `aImageAnchors =
[anLeft, anTop]`. `render\KM_RenderUI.pas:508-530` (`WritePicture`): only when both `anLeft` and `anRight` are set
is `drawWidth := aWidth`; with `[anLeft, anTop]` the sprite is drawn at its own `PxWidth x PxHeight` at
(aLeft, aTop). So 340x310 is only the control box; the sprite keeps its native size. (Internal; the earlier recon
`docs/recon/mp-menu-recon/server-list-and-windows.md:10,156` says the same.)

**Ours (`src/ui/src/popup.cpp:44-52`):**
```cpp
    ControlId addFormPopup(UiTree& tree, ControlId page, Box form) {
        const ControlId root = tree.addPanel(form, page);
        tree.control(root).visible = false;
        tree.addBevel({-kDimExtent, -kDimExtent, 2 * kDimExtent, 2 * kDimExtent}, root);
        const ControlId frame = tree.addImage({-20, -75, 340, 310}, tree.guiMain(15), root);
        tree.control(frame).anchors = {true, true, true, true};
        tree.addBevel({0, 0, form.width, form.height}, root);
        return root;
    }
```
Form box `kFormBox{362, 250, 320, 300}` at `src/menu/src/server_windows.cpp:13` equals Remake's. Position and bevels
are correct. Anchors semantics (`src/ui/include/kr/ui/widgets.hpp:133-137`, `drawImage` at
`src/ui/src/widgets.cpp:813-834`): both opposite anchors stretch the sprite to the box, so ours stretches sprite 15
to 340x310.

**Cause.** `popup.cpp:49` copied the stretch from `addPopup` (`popup.cpp:31`, which is the generic question
popup, a different Remake form); the three server forms must not stretch.

**Fix.** Delete `popup.cpp:49` (`tree.control(frame).anchors = {true, true, true, true};`). `Anchors` defaults to
`left = top = true`, which is Remake's `[anLeft, anTop]`. Box stays `{-20, -75, 340, 310}`, sprite
`tree.guiMain(15)`. Do not touch `addPopup` (`popup.cpp:30-31`) and `room_settings.cpp:54` (other Remake forms).
Native size of sprite 15 was not read (binary); the rule above is exact whatever it is.
Affects only the three forms of `ServerWindows` (Create, Find, Password); `addFormPopup` has no other caller
(`server_windows.cpp:71,85,101`).

---

## 2. "Wolne" (Open) caption white in a disabled free slot

**Observable.** The slot box is a `TKMDropColumns`; when it is disabled its cell text is dimmed.

**Remake (`controls\KM_ControlsList.pas:2036-2037`, inside `TKMColumnBox.DoPaintLine`, plain-caption branch):**
```
        if not Enabled then
          color := ReduceBrightness(color, 136);
```
`utils\KM_CommonUtils.pas:1103-1111`: each RGB channel `= Round(channel / 255 * 136)`, alpha kept; white
becomes `$FF888888` (grey 136). `TKMDropColumns.SetEnabled` (`controls\KM_ControlsDrop.pas:720-724`) sets
`fList.Enabled := Enabled`, and the closed box paints the selected row through `fList.DoPaintLine`
(`KM_ControlsDrop.pas:789`), so the closed caption is dimmed. The caption-less default text uses `icGray2`
when disabled (`:781-787`; ours already handles it, `widgets.cpp:1174`).

**Ours.** `players_panel.cpp:425` disables the box (`slotBox.enabled = slotDropEnabled(...)`). The closed box
is drawn by `src/ui/src/widgets.cpp:1164-1177`:
```cpp
    void UiTree::drawDropColumns(render::UiDrawList& list, const Control& c, const DropColumnsState& state,
                                 bool open, Box abs) const {
        drawBevel(list, abs, c.edgeAlpha, c.backAlpha);
        drawDropArrow(list, c.enabled, gui(open && !state.autoClose ? 591 : 590), abs);
        const int width = abs.width - abs.height;
        if (const int row = state.list.selectedRow(); row >= 0) {
            drawListCells(list, state.list, state.listFont, state.list.rows()[static_cast<std::size_t>(row)],
                          abs.x, abs.y, width, &state.showWhenClosed);
```
and `drawListCells` (`widgets.cpp:1385-1398`) colours a cell by `listRow.cellEnabled(j)` (per-cell flag) only,
never by the control's `enabled`:
```cpp
            TextOptions options;
            options.align = state.columns[j].align;
            options.defaultColor = cellOn ? listRow.cellColor(j) : kLabelDisabled;
            if (cellOn && static_cast<int>(j) == hoverColumn && state.columns[j].hoverColor != 0) {
```
**Cause.** The control's `enabled` never reaches `drawListCells`.

**Fix.** Add a trailing parameter `bool enabled = true` to `drawListCells`
(declaration `src/ui/include/kr/ui/widgets.hpp:659-661`, definition `widgets.cpp:1356-1358`). Pass `c.enabled`
from `drawDropColumns` (`widgets.cpp:1170`, last argument; `hoverColumn` must then be passed as `-1` explicitly).
In the text colour: `std::uint32_t color = cellOn ? listRow.cellColor(j) : kLabelDisabled;` then, when
`!enabled` and `cellOn`, scale each channel `round(channel * 136 / 255)` keeping alpha (white yields
`0xFF888888`, equal to the existing `kLabelDisabled`, `widgets.cpp:18`), and skip the hover colour when
`!enabled`. Same for the sub-text? No: Remake leaves `SubTxt` ($FFB0B0B0) undimmed (`KM_ControlsList.pas:2020-2024`).
The `ColumnList` call (`widgets.cpp:1338`) keeps the default `true`: Remake dims a disabled `TKMColumnBox` too,
but no screen disables one, so leave it. Screens affected: every disabled closed `DropColumns` with a selected
row: lobby slot boxes (`players_panel.cpp:190-206`), lobby colour box (`:228`), lobby map box
(`lobby_setup_panel.cpp:86`, disabled for guests, `:123`).

---

## 4. Map drop-down header too light, hover effect

**Observable (Remake).** The map list (`DropCol_Maps`, a `TKMDropColumns`,
`gui\pages_menu\KM_GUIMenuLobby.pas:576-586`, `DropCount := 19`, `DropWidth := 460` at `:2017`) opens with a
header row whose bevel is as black as the list body.

**Remake, internal.** `TKMDropColumns` creates its list with `fList.BackAlpha := 0.85`
(`controls\KM_ControlsDrop.pas:608`). `TKMColumnBox.SetBackAlpha` copies the value to the header
(`controls\KM_ControlsList.pas:1475-1480`: `fHeader.BackAlpha := aValue`), and `SetEdgeAlpha`
(`:1483-1487`) does the same; the constructor sets `SetEdgeAlpha(1)`, `SetBackAlpha(0.5)` (`:1296-1297`). The header
paints each column with the alphas it was given (`:1254`):
```
    TKMRenderUI.WriteBevel(columnLeft, AbsTop, columnWidth, Height, EdgeAlpha, BackAlpha);
    if Assigned(OnColumnClick) and (csOver in State) and (fColumnHighlight = I) then
      TKMRenderUI.WriteShape(columnLeft, AbsTop, columnWidth, Height, $20FFFFFF);
```
So a header is always `edge = list edge (1.0)`, `back = list back (0.85 in a drop box, 0.5 in a plain ColumnList)`.
The `TKMListHeader` constructor values 0.5/0.75 (`:1075-1076`) are overwritten by the list.
Note the Remake header does have a hover highlight (`$20FFFFFF` white 12.5 %), but only for a header whose
`OnColumnClick` is set (the lobby map list sets it, `KM_GUIMenuLobby.pas:582`). The owner's statement that Remake
has none contradicts that line; see Questions.

**Ours (`src/ui/src/widgets.cpp:1268-1274`):**
```cpp
        if (state.showHeader) {
            for (std::size_t i = 0; i < state.columns.size(); ++i) {
                const ListColumn& column = state.columns[i];
                const int left = abs.x + column.offset;
                const int width = state.columnWidth(i, listW);
                // TKMListHeader's own alphas (edge 0.75, back 0.5), not the list's.
                drawBevel(list, {left, abs.y, width, headerH}, 0.75F, 0.5F);
```
Body (`widgets.cpp:1307`): `drawBevel(list, {abs.x, bodyTop, listW, abs.height - headerH}, 1.0F, backAlpha);`,
with `backAlpha` 0.85 for the open DropColumns list (`widgets.cpp:1188`) and 0.5 for a ColumnList (`:1763`).
**Cause.** The header ignores the list's alphas and uses fixed 0.75/0.5, so the open drop list header
(0.5) is lighter than its body (0.85). The comment is wrong for the reason above.

**Hover.** I found no hover effect in ours on any drop header: `drawDropArrow` calls `drawButton(..., false,
false)` (`widgets.cpp:1157`), `drawColumnList` header code (`:1268-1304`) has no hover branch, and `drop_columns.cpp`
has none (Grep for hover/highlight in `src/ui` shows only the cell `hoverColor`, the track bars, charts and
buttons). What the owner sees as a hover may be the cell `hoverColor` of the lobby slot box (`players_panel.cpp:198-199`)
or the arrow button of a Dropdown; I could not reproduce it from code, so there is nothing to delete. Do not add
Remake's header highlight (the owner wants none).

**Fix (header).** `widgets.cpp:1273-1274`: replace with
`drawBevel(list, {left, abs.y, width, headerH}, 1.0F, backAlpha);` and drop the comment (or: "the header takes
the list's back alpha, as Remake's SetBackAlpha does"). Edge alpha 1.0 (Remake) instead of 0.75.

**Shared widget, who is affected.** `drawColumnList` is used by the open `DropColumns` list and every `ColumnList`
with a header: header back alpha 0.5 -> 0.85 only for open `DropColumns` lists with `showHeader` (the lobby map
list is the only one: `lobby_setup_panel.cpp:86-97`; slot and colour boxes have `showHeader = false`,
`players_panel.cpp:196,232`). `ColumnList` headers keep back 0.5 but edge 0.75 -> 1.0 on: server list
(`server_list_page.cpp:308`), campaigns (`campaigns_page.cpp:39`), load (`load_page.cpp:58`), single-map list
(`single_map_page.cpp:109`); ingame load/save have no header (`ingame_load.cpp:27`, `ingame_save.cpp:42`).
If the implementer prefers zero change on the ColumnList screens, use edge `0.75F` and only `backAlpha`, but Remake
gives 1.0.

**Related finding (Dropdown closed box, optional).** `TKMDropList`'s closed box is `WriteBevel` default
(edge 1, back 0.5) (`KM_ControlsDrop.pas:348`, `render\KM_RenderTypes.pas:22-23`); ours `addDropdown`
(`widgets.cpp:274-279`) leaves the `Control` defaults edge 0.75 / back 0.4 (`widgets.hpp:164-165`), while
`addDropColumns` sets 1.0 / 0.5 (`drop_columns.cpp:12-13`). If the owner means the closed header of a
`Dropdown`, add `c.edgeAlpha = 1.0F; c.backAlpha = 0.5F;` in `addDropdown`. Affects every Dropdown: options page
(`section_layout.cpp:100`), lobby location/team (`players_panel.cpp:209,219`), single-map location/colour
(`single_map_page.cpp:127,135`). Recommended: do it (it is Remake's value, cheap, and answers "header not as black").

---

## 8. Map player count and size drawn outside the panel

**Observable (Remake).** The closed map box shows only the selected map's title, inside the 250 px box
(left of the arrow). The "#" and size columns are not visible when closed.

**Remake.** `gui\pages_menu\KM_GUIMenuLobby.pas:2015-2021`:
```
  DropCol_Maps.DropWidth := 460;
  DropCol_Maps.SetColumns(fntOutline,
                          ['', gResTexts[TX_MENU_MAP_TITLE], '#', gResTexts[TX_MENU_MAP_SIZE]],
                          [0, 20, 320, 350],
                          [False, True, True, True]);
```
The box is 250x20 (`:576`). Closed paint: `controls\KM_ControlsDrop.pas:789`
`fList.DoPaintLine(ItemIndex, AbsLeft, AbsTop, Width - fButton.Width, fColumnsToShowWhenListHidden, False);`,
so `PaintWidth = 250 - 20 = 230`. In `controls\KM_ControlsList.pas:1961-2044` (`DoPaintLine`):
- `:1986-1990` a column flagged hidden adds its `ColumnWidth` (20 for column 0) to `hiddenColumnsTotalWidth` and
  is skipped; later columns are drawn at `X + COL_PAD_X + Offset[I] - hiddenColumnsTotalWidth` (`:2038-2039`,
  `COL_PAD_X = 4`, `:230`). Title is at `X + 4 + 20 - 20 = X + 4`.
- `:1992-1999` `availWidth` = distance to the next offset less `COL_PAD_X` (last column: `PaintWidth - 4 - Offset -
  COL_PAD_X`), then `availWidth := Min(availWidth, PaintWidth - Offset[I])`, and
  `if availWidth <= 0 then Continue; //If the item overflows our allowed PaintWidth do not paint it`.
  Title: `min(300 - 4, 230 - 20) = 210` wide. "#" (offset 320): `230 - 320 < 0`, not painted. Size (offset 350): not
  painted.

**Ours.** `lobby_setup_panel.cpp:92` copies the flags (`drop.showWhenClosed = {false, true, true, true};`, offsets
`kColumnOffsets = {0, 20, 320, 350}` at `:23`, box width `kRadioWidth` 250 at `:86`). The cells are drawn by
`widgets.cpp:1356-1398`:
```cpp
        for (std::size_t j = 0; j < state.columns.size(); ++j) {
            if (only != nullptr && j < only->size() && !(*only)[j]) {
                continue;
            }
            // The last column keeps a further 4 px at its right edge, as Remake's paint width does.
            const int cellW = state.columnWidth(j, width) - 4 - (j + 1 == state.columns.size() ? 4 : 0);
            const int cellX = x + state.columns[j].offset;
```
and finally `drawText(list, font, cells[j], cellX + 4, textY + 2, options, cellW);` (`:1398`).
**Cause (two gaps).** (a) Ours has no "overflows the paint width: do not paint" rule, so "#" at x+320 and the size at
x+350 are drawn, past the 250 px box (the "6" and "L" the owner sees). (b) Ours does not shift the shown columns left by
the hidden ones, so the title starts 20 px right of Remake's (x+24 instead of x+4). The `ColumnList` screens pass
`only == nullptr` and are unaffected.

**Fix (`widgets.cpp:1356-1398`, the loop only; `only != nullptr` path):**
```cpp
        int hidden = 0; // width of the hidden columns before this one: the shown ones close up (Remake)
        for (std::size_t j = 0; j < state.columns.size(); ++j) {
            if (only != nullptr && j < only->size() && !(*only)[j]) {
                hidden += state.columnWidth(j, width);
                continue;
            }
            int cellW = state.columnWidth(j, width) - 4 - (j + 1 == state.columns.size() ? 4 : 0);
            if (only != nullptr) {
                cellW = std::min(cellW, width - state.columns[j].offset);
                if (cellW <= 0) {
                    continue; // overflows the paint width
                }
            }
            const int cellX = x + state.columns[j].offset - hidden;
```
Constraints: `hidden` and the clamp are only for `only != nullptr` (so `hidden` stays 0 for `ColumnList`).
`state.columnWidth(j, width)` for hidden column 0 is `20` (`column_list.cpp:40-43`). Remake takes the hidden width
from the header (`ColumnWidth` of the drop's full width), identical for non-last columns. Result for the map
box: title at `abs.x + 4`, width 210 (`drawText` clips to `cellW`); "#" and size skipped. The slot box
(`showWhenClosed = {true, false}`, `players_panel.cpp:200`): column 1 is hidden after the shown one, so `hidden`
stays 0 for it, no change; `cellW` for column 0 = `min(slotTextWidth + 5 - 4, width - 0)`, i.e. unchanged
unless it exceeds the paint width, in which case Remake also clips.
With defect 2's new `enabled` parameter in the same function, the two edits are one patch.

---

## Questions for the owner

1. Item 4 hover: no hover effect on a drop header is present in the code. Which screen/state shows it (closed box
   or the open list header)? Remake itself highlights a list header under the pointer (`$20FFFFFF`) when the list has
   `OnColumnClick`, which includes the lobby map list. Recommendation: apply only the colour fix, add no hover.
2. Item 4 scope: also set the closed `Dropdown` bevel to Remake's 1.0 / 0.5 (see "Related finding")? Recommendation: yes.

## Read/write measure

| Fix | Read beyond excerpts | Write |
|---|---|---|
| 1 popup.cpp | 0 | -1 |
| 2 drawListCells + drawDropColumns + hpp declaration | ~20 (widgets.cpp:1347-1355 helpers) | ~12 |
| 4 header bevel (+ optional addDropdown) | ~10 (widgets.cpp:1306-1345) | ~3 |
| 8 drawListCells loop | ~30 (`ColumnListState::columnWidth`, `column_list.cpp:40-43`; tests/ui for dropdown regression) | ~25 |
| Total | ~60 | ~45 |
