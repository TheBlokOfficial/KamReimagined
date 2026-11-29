pinned to commit 9bfba9b

# M14 code map: modal popup in `ui`, Delete with confirmation on the Load page, `platform` recycle bin

Tags: **O** Observable, **I** Internal. Remake refs in `D:\Projekty\kam_remake_ref` (**R**), read only. The Load page
(M13c, `src/menu/src/load_page*`) does not exist yet; this maps what M14 needs around it.

## 1. Design findings

| # | Finding | Src |
|---|---|---|
| 1 | Spec: Delete asks for confirmation in a popup; Enter confirms, Esc cancels; Delete enabled whenever a row is selected (also invalid saves); ADR lists "modal popup" and "keyboard routing (focused control, then the page)" as `ui` additions; Delete goes to the recycle bin through a `platform` function | main-menu.md:42-43,165,219; ADR-0024:72,88-90; menu-load-save.md:14,17,41-44 |
| 2 | `UiTree` has no layers or modal. Draw order = creation order (`m_order`), hit-test walks it backwards. The only "above everything" mechanism is the open dropdown list: drawn after the loop, hit and keyboard-handled in `updateDropdown` before everything else | widgets.hpp:268-269,310; widgets.cpp:1097-1103 |
| 3 | Pages are hidden panels created once in `Menu` (creation order = draw order), shown by `visible`. A popup child of the Load page would be drawn under pages created later (Error, Loading) only if they overlap, which they never do (one page visible), so draw order inside a page is enough; but the dim bevel must cover the page frame (-18 px) and the window, and input below must be blocked, which tree order alone does not do | menu.cpp:13-18,27-28,45-51 |
| 4 | Input below a popup is not blocked today: `update` runs track bars, column lists, `m_keyList` keys and clicks on whatever `hitTest` returns. Esc is handled per page in `Menu::update` before the page (menu.cpp:88,104,124,140); the list's Enter is raised as `UiListActivate` only if the key list is shown | widgets.cpp:443-549; column_list.cpp:165-167 |
| 5 | Remake modal = a full-screen bevel (-5000,-5000,10000,10000) inside the form, which takes the mouse, plus the form image. Esc/Enter are handled by the page, not the form (`HandleCloseKey` false) | R KM_ControlsForm.pas:116-117,78; KM_GUIMenuLoad.pas:444-459 |
| 6 | Platform: `platform` has no Win32 link library line; `install_dir.cpp` includes `<windows.h>` under `_WIN32` with a Linux `/proc/self/exe` branch; `window.cpp` uses `GetClientRect`/`ClipCursor` under `_WIN32`. Both are `#ifdef` inside one `.cpp`, no per-OS files | install_dir.cpp:5-7,12-31; window.cpp:5-14,309-336; platform/CMakeLists.txt:1-14 |
| 7 | Remake deletes with `SHFileOperation(FO_DELETE, FOF_NO_UI or FOF_ALLOWUNDO)`, non-Windows `DeleteFile` (no bin). It sends the whole save folder; ours is a single file (ADR "moves the file") | R KM_FileIO.pas:213-228,231-234; R KM_Saves.pas:454 |

## 2. Recommendation: a modal slot in `UiTree`, not a per-page special case

Cost is about 60 lines in `widgets.*` plus a thin `ui/popup.hpp` builder; the dropdown already proves "drawn and hit
last".

- `UiTree::setModal(ControlId root)` / `modal()`; `kNoControl` clears. `root` is any panel (the popup).
- `hitTest`: while a modal is set, skip every control that is not a descendant of `root` (walk `parent`), so the dim
  area under the popup returns `kNoControl`; `UiUpdate::captured` must then be true whenever the pointer is inside the
  window (the dim covers everything; the world is not shown in the menu but M-later in-game dialogs need it).
- `draw`: skip the modal's subtree in the main loop and draw it after it, before the dropdown list and hint bar (same
  place as `drawDropList`). The dim is the popup's first child, a `Bevel` as in Remake finding 5, sized past the window
  (a `Bevel` with `backAlpha` as TKMBevel, no new graphics).
- Keyboard: while a modal is set, `update` skips `keyColumnList(m_keyList)` and sets nothing else; the owner decides
  Enter/Esc. To keep Esc routing uniform, add `UiUpdate::modalKey` (None, Confirm for Enter, Cancel for Esc), filled
  only while a modal is set, and have `Menu::update` check it before its page-level Esc (menu.cpp:104 pattern), so the
  Load page can write `if (tree.modal()) { handle modalKey } else if Esc -> Back`. Remake's order is the same: Esc closes
  the popup first, else Back (menu-load-save.md:42; R KM_GUIMenuLoad.pas:453-459).
- Open dropdown inside a modal is not needed now; `updateDropdown` runs first and stays as is.
- `ui/popup.hpp`: `struct Popup { ControlId root, items, title, dim; }` built by `addPopup(tree, parentPage, width,
  height, title)`; `showPopup/hidePopup` toggle `visible` and `setModal`. Page code adds its own label and buttons into
  `items`. Tests (ui, headless): hit-test blocked outside, Esc/Enter reporting, draw order via draw list.

## 3. Remake look of the Delete popup (O)

All coordinates in the 1024x768 page (`Panel_Load` is the page, 0,0,page size).

| Item | Value | Src |
|---|---|---|
| Form | `TKMForm.Create(Panel_Load, width, 200, TX_MENU_LOAD_DELETE (321), fbGray, False, False)`; content width = max(450, width of TX 322 in fntMetal + 2*20); `PAD = 20` | R KM_GUIMenuLoad.pas:77-78,126-128 |
| Form box | `fbGray`: background GUIMain #15 stretched to the whole form; margins left/right 20, top 40, bottom 20, so form = (content + 40) x 260. Left = page width/2 - form width/2, Top = page height/2 - 90 = 294 (overrides the form's own centring) | R KM_ControlsForm.pas:10-15,94-100,119-121,153,161,169; KM_GUIMenuLoad.pas:129-130 |
| Items panel | at (20,40) inside the form; no contents bevel (`aBevelForContents` False); modal dim bevel kept (default True) | R KM_ControlsForm.pas:116-117,132-138; KM_GUIMenuLoad.pas:128 |
| Title | TX 321 "Delete", `fntOutline`, centred, in the items panel at y = -25, height 20 | R KM_ControlsForm.pas:19,140 |
| Question | TX 322 "Are you sure you want to delete this save?", `fntMetal`, centred at items-panel x = width/2, y = 85 | R KM_GUIMenuLoad.pas:132; menu-load-save.md:17 |
| Yes | TX 323 "Delete", `bsMenu` button, x = 20, y = 155, w = (itemsW - 60) div 2, h = 30 | R KM_GUIMenuLoad.pas:135-137 |
| No | TX 324 "Cancel", x = (itemsW + 20) div 2, y = 155, same size | R KM_GUIMenuLoad.pas:141 |
| Show/hide | Delete button shows it and makes the list unfocusable; Yes/No hide it; selecting another row hides it; leaving the page hides it | R KM_GUIMenuLoad.pas:286-290,428-441,214-216,478 |
| Keys | Enter = Yes if the popup is shown; Esc = No if shown, else Back | R KM_GUIMenuLoad.pas:444-459 |
| After delete | selection moves to the same index clamped to the last remaining row, none if empty; list refreshed | R KM_GUIMenuLoad.pas:295-305; menu-load-save.md:43 |

Remake's generic popup control is `TKMForm` (KM_ControlsForm.pas, `fbGray/fbYellow/fbScroll`); `TKMPopUpMenu`
(KM_ControlsPopUp.pas:20) is a context menu, not this. Only `fbGray` is needed (GUIMain #15, already in our atlas as
`guiMain`; `ui/widgets.hpp:264`). Whether `Image` stretch of #15 is right needs a sprite-size check in the slice
(`UiAssets::spriteSize`).

Our existing pieces to compose it (no new widget kinds): `addImage` with `anchors` left/right/top/bottom true for the
stretch (widgets.hpp:120-124), `addLabel` (`FontId::Outline`, `Metal`; `TextAlign::Center`), `addMenuButton`
(widgets.hpp:273-274; used as `tree.addMenuButton({x,y,w,30}, texts.text(232), page)`, error_page.cpp:15), `addBevel`
(widgets.hpp:144-146). Text width: `ui::measureText` as in `trackThumbWidth` (widgets.cpp:404-408).

## 4. Our code, verbatim

The dropdown mechanism (the model for the modal):

```cpp
// widgets.hpp:310
// ... A press elsewhere or Esc closes it. An open list is drawn and hit last, above the whole tree. ...
// widgets.cpp:284-287
// TKMDropList: a left press on the box opens the list; ... a press elsewhere or Esc closes it
// (Remake's full-screen shape swallows that press, so does the pressed state here). The open list takes
// the pointer over any control.
// widgets.cpp:313-320
const bool inList = input.pointerInside() && list.contains(x, y);
if (inList) { m_hovered = id; }
if (input.wasPressed(platform::Key::Escape)) { m_openDrop = kNoControl; return; }
// widgets.cpp:1097-1103
void UiTree::draw(render::UiDrawList& list, int windowHeight) const {
    for (const ControlId id : m_order) { if (shown(id)) { drawControl(list, id); } }
    drawDropList(list); // above the whole tree, whatever the creation order
```

Hit test and click reporting (a modal filter goes in the loop; `result.clicks` already carries the control id):

```cpp
// widgets.cpp:387-401  (loop walks m_order backwards; `takes && shown(id) && absoluteBox(id).contains(x, y)`)
// widgets.cpp:511-546  press on `clickable(m_hovered)`, release over the same control -> result.clicks.push_back(
//     {m_pressed, button, input.modifiersAtRelease(button)});
// widgets.cpp:547      result.captured = m_hovered != kNoControl || pressBefore;
// widgets.cpp:507-509  if (m_keyList != kNoControl && shown(m_keyList)) { keyColumnList(m_keyList, input, result); }
```

Menu page plumbing (the Load page repeats the Single Map case):

```cpp
// menu.cpp:13-18
ui::ControlId addFramedPage(ui::UiTree& tree) {
    const ui::ControlId page = ui::addPage(tree, {0, 0, kPageWidth, kPageHeight});
    const ui::ControlId frame = ui::addIcon(tree, {-18, -18, 1071, 822}, page);
    tree.control(frame).sprite = tree.guiMain(18);
    return page;
}
// menu.cpp:47    m_tree.setKeyList(page == Page::SingleMap ? m_singleMap.list() : ui::kNoControl);
// menu.cpp:103-108  case Page::SingleMap: if (input.wasPressed(platform::Key::Escape)) { show(Page::SinglePlayer); break; }
//                   switch (m_singleMap.update(m_tree, update)) { ...
// panel_kit.hpp:15-31  addPage / placePage / showPage (a page is a hidden panel)
```

Note: GUIMain #18 is already the page frame (1071x822); the Remake `fbGray` form is GUIMain #15, a different sprite.

## 5. `platform`: `moveToRecycleBin`

Existing structure: `platform` = `core` only, sources `input.cpp install_dir.cpp window.cpp`; glad PUBLIC, GLFW PRIVATE;
no OS libraries listed (platform/CMakeLists.txt:1-14). Windows code is `#ifdef _WIN32` blocks inside the `.cpp`, with a
Linux branch in `installDir` (install_dir.cpp:27-31). Header style: one function, doc comment, `[[nodiscard]]`
(install_dir.hpp:7-9). No test for `installDir` exists in `tests/` (grep).

Proposed shape (about 40 lines):

```cpp
// include/kr/platform/recycle.hpp
// Moves a file or directory to the OS recycle bin. False when the system could not (no bin, error, or a
// platform without one); the caller then keeps the file and reports.
[[nodiscard]] bool moveToRecycleBin(const std::filesystem::path& path);
```

- Windows: `SHFileOperationW` with `FO_DELETE`, `pFrom` = the absolute path + two `\0`, `fFlags = FOF_ALLOWUNDO |
  FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT`; check the return value and `fAnyOperationsAborted`. It needs an
  absolute path (a relative one is deleted permanently, no undo) and `<shellapi.h>` (include `<windows.h>` first; the
  window.cpp defines `NOMINMAX`/`WIN32_LEAN_AND_MEAN` which `shellapi.h` still works with). Prefer it over
  `IFileOperation`, which needs `CoInitializeEx` and ole32 per thread. Link `shell32` explicitly:
  `if(WIN32) target_link_libraries(kr_platform PRIVATE shell32)` (MinGW usually links it by default; explicit is safe,
  no new dependency; I could not verify the MinGW default link line from the repo, CMake files do not show it).
- Non-Windows: Remake falls back to a plain delete (R KM_FileIO.pas:225-227). Recommended here: return `false`
  (unsupported), so the Load page reports "could not delete" and the save is never destroyed without a bin; Linux is not
  a target in CLAUDE.md (MinGW).
- Test: a Catch2 case in `tests/platform/` that creates a temp file, calls it, and checks it is gone from the path;
  Windows only (`#ifdef _WIN32`), the bin content is not asserted.

## 6. Open decisions

| # | Decision | Recommendation |
|---|---|---|
| D1 | Modal as a `UiTree` slot (`setModal`) vs per-page hide-and-check | slot, as in section 2 |
| D2 | Enter/Esc routing: `UiUpdate::modalKey` vs the page reading `Input` itself | `modalKey`, so all popups share it and the key list is silent under a modal |
| D3 | Dim strength | Remake's default `TKMBevel` alpha (`backAlpha` 0.4, `edgeAlpha` 0.75); no new graphics |
| D4 | Non-Windows `moveToRecycleBin` | return `false`, no permanent delete |
| D5 | Delete failure (bin refuses) | keep the save, keep the row, log; no new UI text (Remake shows none, it ignores the result) |
| D6 | Popup size | Remake's: content max(450, text+40) x 200, form +40 x +60, centred horizontally, top = page height/2 - 90 |
| D7 | Our save is a file, Remake's a folder | delete only the `.sav`; if the minimap or header is a sidecar file, M13 decides and M14 deletes both |
| D8 | `Esc`/`Enter` while the popup is open and the pointer clicks elsewhere | click on dim does nothing (Remake's bevel swallows it) |

Not verified: sprite size of GUIMain #15 (needs the asset; the stretch is Remake's), the MinGW default link of
`shell32`, and whether a `LocalizedTexts` text 321-324 lookup exists for all languages (texts come from the existing
research note, menu-load-save.md:14-17).
