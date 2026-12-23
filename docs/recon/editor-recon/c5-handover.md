# C5 resize a map: handover

Branch `feat/editor-resize-map`, slot2. Code and tests are committed; `^mapdoc\.` (61) and `^game\.` (323) pass,
format applied, 5 build runs so far (3 mapdoc/game failures on compile or the button count, fixed).

## Not done

1. Render the page and look at it. The launch keys were added but never run:
   `tools/kr.ps1 run --editor new --map-size 128 --editor-show tab=resize,sides=16:-8:0:24 --frames 120
   --screenshot D:\Projekty\KamReimagined\.claude\heliotrop\returns\resize.png`.
   Check: the page fits the panel (title, four rows, size, message, Apply, Back), the frame on the minimap, the
   sixth line of the menu (status text under "leave") still fits.
2. Time to apply on 256x256: run `build/debug/tests/kr_mapdoc_tests.exe "[.measure]"` (or release for a fair figure).
   The renderer's `uploadWorld` is not in that figure.
3. `tools/README.md`: add `tab=resize` and `sides=L:T:R:B` to the `--editor-show` entry.
4. `CHANGELOG.md` line under [Unreleased].
5. Design documents: `docs/design/editor.md` (row 14, row C5, history decision: a change of size is one step holding
   the whole map before and after), `docs/design/editor-panel.md` (the size page of the Options tab).
6. `docs/design/deviations.md`, Polish, next free number: the original resizes live from the map editor's panel;
   here a page with tiles per side, a frame on the minimap and Apply (check Remake's behaviour before wording).

## State of the behaviour

- Rules are in `kr/mapdoc/resize.hpp`. Reveal areas (clear-ups) move with the content and are dropped when their
  centre is cut off (coordinator's rule, for slice C6). `all` reveals stay. Covered in `resize_test.cpp`.
- Computer players' start and attack positions are clamped onto the map; defence positions on cut tiles are dropped.
- Mission events (not stored in the format) have their tiles moved and cut actions dropped, so that nothing in the
  document points off the map.
- Enter in a number field only leaves the field; Apply is the button. Esc goes back to the menu.
- Page limits are the new-map ones (32..256 per side); the document itself accepts 1..1024.
- Shared files touched: `ui` (`AllowedChars::SignedDigits`), `EditorShow` (`Page::Resize`, `sides`),
  `command_line.cpp`, `own_texts.hpp` and `ui_texts.json` (10360-10372), `side_column.*`, CMake lists,
  `editor_menu_page_test.cpp` (the leave button is now the fifth).
