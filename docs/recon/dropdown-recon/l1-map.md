# Slice L1: drop-down choice on press, UI scale mid-input, cursor scale (map)

Status: mapping only. No code changed. Sizes are `read/write` in lines; the budget is ~150k per agent with ~88k fixed and ~40k for build, test and fix.

## Question 1: where the bug comes from

**Cause (verified).** `UiTree::updateDropdown` (`src/ui/src/widgets.cpp:332-428`) chooses a row on the press and again on every frame while the button is held over the list (`widgets.cpp:407-424`). The list closes only on release (`widgets.cpp:425-427`). The scale option is applied on the press: `OptionsPage::update` stores the choice (`src/menu/src/options_page.cpp:203-208`), `Shell::applyLive` passes it to `GameUi::setChosenScale` (`src/game/src/shell.cpp:186-188`, called from `shell.cpp:481-482`), and the next frame's `frameScale` takes it (`src/game/src/game_ui.cpp:265-272`, `shell.cpp:478`). The layout grows, the pointer now lies over another row, and the held button picks that row (`widgets.cpp:407-424`). Each pick changes the scale again: the flip-flop.

**Options page timing (verified).** The choice is deferred: it is applied at the start of the next `menuFrame`, after `m_menu->update` of the current frame has finished (`shell.cpp:477-482`). Inside the match the same path runs in `currentFrame` (`shell.cpp:238-241`). So the scale never changes inside an `update` call. Mid-input it is safe at the frame boundary, because the pointer is re-mapped each frame (`widgets.cpp:549-553`, `pointerScale`). The bug is not the timing: the drop list keeps selecting while the button is held.

## Question 2: Remake's drop list (r16397)

Tags: **Observable** = visible to the player; **Internal** = how Remake does it. Changelog check after r16397 was not done (budget); treat the list below as r16397 as read.

- **Observable.** Choice on press: `TKMListBox.MouseDown` calls `MouseMove`, which sets the row under the pointer and fires `OnChange` (`D:\Projekty\kam_remake_ref\src\controls\KM_ControlsList.pas:951-955`, `:981-1004`). The drop list forwards that to the owner (`src\controls\KM_ControlsDrop.pas:405-410`, `:264-268`).
- **Observable.** Drag over rows: `MouseMove` with `ssLeft` moves the choice and fires `OnChange` again (`KM_ControlsList.pas:988-1005`). So a Remake drag can make several choices in one click.
- **Observable.** Close: the list closes on the Click, which comes on release over the control that got the press (`src\controls\KM_Controls.pas:612-625`, `KM_ControlsDrop.pas:257-261` `ListClick` hides). Remake's choice is not on release.
- **Observable.** A press outside closes the list (`KM_ControlsDrop.pas:182` the full-screen shape's `OnClick := ListHide`); Esc closes (`KM_ControlsDrop.pas:246-254`).
- **Observable.** Opening: a press on the box opens the list (`KM_ControlsDrop.pas:202-206`, `:224-242`).
- **Internal.** The owner's callback runs in `ListChange`, i.e. from the list's mouse handling, not from a later frame (`KM_ControlsDrop.pas:264-268`).

## Spec rows (for the implementer)

| # | Row | Source |
|---|---|---|
| S1 | A press on a row of the open list chooses it once, reports one `UiDropChange`, and closes the list in the same frame. | Remake moment = press (`KM_ControlsList.pas:951-955`); owner: "the list closes at the moment of choice" |
| S2 | While closed, no pointer state chooses a row: a held button, a drag or a layout change after the choice selects nothing. | Owner goal; `widgets.cpp:407-424` is the bug |
| S3 | A press outside the list closes it without a change; Esc closes it without a change; the box press opens it (unchanged). | `widgets.cpp:361-364`, `:370-374`; Remake `KM_ControlsDrop.pas:182`, `:246-254` |
| S4 | The separator rule (a press on an unselectable row goes to the row below when coming from above, else the row above) is kept, decided from the row the pointer was last over while open (hover, not drag). | `widgets.cpp:410-418`; `tests/ui/dropdown_test.cpp:83-112` |
| S5 | Hover highlight: the row under the pointer while open is highlighted, no selection on hover. | Remake `KM_ControlsList.pas:981-986` (hover row), `:988` (selection only with button) |
| S6 | The cursor scale stays `effective scale / 100`, whole part: 100-199 → 1x, 200 → 2x. | Owner decision; already in code (below) |
| S7 | Scale applies at the next frame (as now); no change to the options page apply path. | `shell.cpp:186-188`, `:477-482` |

**Owner decision needed (see Questions).** S1 removes Remake's drag-over-rows (`KM_ControlsList.pas:988-1005`). That is a deliberate deviation from Remake's Observable behaviour, so it goes to `docs/design/deviations.md` (Polish, owner) if accepted.

## Excerpts to change

### E1 `src/ui/src/widgets.cpp:328-331` (comment) and `:332-428` (body)

Verbatim, the part to replace (`:407-427`):

```cpp
        if (inList && m_pressed == id && (press || input.isDown(MouseButton::Left))) {
            const int row = state.topRow + (y - list.y) / kDropRowHeight;
            int index = row;
            // A separator is not a choice: the pointer going down passes to the row below, going up to the
            // row above. Decided when the pointer enters the row, or it would flip every frame.
            if (!state.items[static_cast<std::size_t>(row)].selectable) {
                if (row == state.pointerRow) {
                    index = state.selected;
                } else {
                    index = ensureRange(row > state.selected ? row + 1 : row - 1, 0, count - 1);
                }
            }
            state.pointerRow = row;
            if (index != state.selected && state.items[static_cast<std::size_t>(index)].selectable) {
                state.selected = index;
                result.dropChanges.push_back({id, index});
            }
        }
        if (inList && m_pressed == id && input.wasReleased(MouseButton::Left)) {
            m_openDrop = kNoControl;
        }
```

Change: choose only on `press` (not `input.isDown`), and close in the same branch: `m_openDrop = kNoControl` after the choice (also when the row is a separator and no neighbour exists, or the index is the current one). Replace the `pointerRow` logic with the hover row kept while open (S4). Remove the release-close (`:425-427`) or keep it as a no-op for a press that did not choose. Keep the press-outside close (`:373`).

### E2 `src/ui/include/kr/ui/widgets.hpp`

Verbatim, `:260-270` (DropState; `pointerRow` comment to change, S4):

```cpp
    // The state of a dropdown (TKMDropList): the rows, the selected one (-1 with no rows); `topRow` is the
    // first row shown when there are more than kDropRows.
    struct DropState {
        std::vector<DropItem> items;
        int selected = -1;
        std::string emptyCaption; // drawn in the box while nothing is selected
        int topRow = 0;
        int pointerRow = -1;      // the row the pointer was last over while open, so a bounce is decided once
        bool onScrollBar = false; // the held press began on the list's scroll bar
        int thumbGrab = -1;       // where on the thumb a drag holds it, -1 when not dragging it
```

Also `:358-362` (public doc of `addDropdown`), to state the choice moment: a press chooses and closes; the list is not open after the choice.

### E3 `tests/ui/dropdown_test.cpp` (whole file, 123 lines, read in this session)

Tests to change, because they encode the drag and the open-after-pick behaviour:
- `:40-61` expects the list still open after the picking press (`:56-57`) and the release to close (`:59-60`). New: the picking press closes it.
- `:83-112` (separator) drags over rows while held (`:102-105`). New: the separator rule from a hover (S4), with no drag.
- `:1-2` header comment says "a drag over a row selects it": change to the new rule.

## Lines to read beyond the excerpts, per file

| File | Read (lines) | Write (lines) | Why |
|---|---|---|---|
| `src/ui/src/widgets.cpp` | 547-557 (seen), `640-660` (release clears `m_pressed`, `:652-654`), `1000-1035` (draw list hover and highlight, S5) | `328-428` (~100) | E1 |
| `src/ui/include/kr/ui/widgets.hpp` | `210-270` (seen), `358-376` | `260-270` and `358-362` (~15) | E2 |
| `tests/ui/dropdown_test.cpp` | all (seen) | `1-2`, `40-112` (~90) | E3, critical test |
| `docs/design/deviations.md` (Polish, owner) | last ~40 lines (numbering only) | none by agent; owner decides | Remake drag removed (S1) |
| `src/menu/src/options_page.cpp` | seen `203-208` | none | scale apply path unchanged (S7) |
| `src/game/src/game_ui.cpp` | seen `265-272`, `324-341` | none | cursor already whole-scale (below) |

**Totals.** Read ~130 lines (new reads: `640-660`, `1000-1035`, `358-376`, ~40 of deviations). Write ~205 lines (widgets.cpp ~100, widgets.hpp ~15, test ~90). Fits one agent: 88k fixed + 40k build + ~205 write and ~130 read is well inside 150k. No split needed.

## Critical test (pure input, no GL)

Add to `tests/ui/dropdown_test.cpp` (the file already drives `UiTree` with `platform::Input`, no GL):
1. Open the list; press a row two rows down (choice); assert one `UiDropChange` and `!dropdownOpen`.
2. Keep the button held for several frames while the layout changes (move the dropdown box, e.g. through the tree's box for `id`, or change `setPointerScale` between frames); assert no further `dropChanges` and `dropdownSelected` unchanged.
3. Release: no change, still closed.

Pin with a test: the separator bounce (S4) from hover, without drag.

## Cursor (second item): already done

`src/game/src/game_ui.cpp:329-331` (verbatim):

```cpp
            // The whole part of the scale: at 150 the cursor stays 1x, a 2x cursor would be too big.
            const int cursorScale = m_scale / 100;
```

`m_scale` is the effective scale (`game_ui.cpp:266-270`). Integer division gives 100-199 → 1x, 200 → 2x, which is the owner's rule. Cursors are rebuilt when the scale changes (`game_ui.cpp:267-269`, `:343-344`). No change needed. Owner to check by hand: cursor at 150 and 200 in game and in the menu.

## Questions (for the owner, with recommendation)

1. **Choice moment and drag (Remake deviation).** Options: (a) press chooses and closes; no drag-select (matches Remake's press moment, `KM_ControlsList.pas:951-955`, and the goal); (b) choose on release over the row (Remake's Click moment, `KM_Controls.pas:612-625`); (c) keep Remake's drag. **Recommend (a).** Runner-up (b): it also meets "one choice, closes at choice", but moves the choice off Remake's press. (c) cannot meet "one click, one choice".
2. **Deviation entry.** If (a): a new entry in `docs/design/deviations.md` (Polish, owner writes it).

## Not verified

- Remake Changelog after r16397 for drop lists (not read).
- Behaviour of the separator bounce with hover instead of drag (design, to be decided in the implementation).
- The in-game cursor look at 150 and 200 (owner check).
