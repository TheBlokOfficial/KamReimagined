# S2a handover

State: code and tests are committed (`1107a17e`) on `feat/game-editor-column`; `-Filter 'game|ui|mapdoc'` passed
488 of 488; `--editor new` and an installed map run 120 frames with exit code 0 and no `error` lines.

## Left to do

1. Update `docs/design/editor.md` (no module dependency changed, so `overview.md` stays).
   - "## Module and interfaces": the code differs from the listing. `EditorContext` is in `ed/editor_context.hpp`
     with no `paths` yet (S2b adds it). `EditorSession` also holds `mapPath` and `apply`. The screen opens and closes
     the stroke around `MapTool::press` / `release`; `MapTool` also has `leave` and `takesWheel`. `EditorPage` owns its
     root control, and also has `escape` and `textFocus`; `TablessPage` adds `isOpen` / `close`; a page asks the
     screen through `EditorRequest` (Try, Quit, Open).
   - "## Input": remove the TODO on 1 to 8 and F3 (the editor shares no developer key with them: F5 to F12 are the
     match's).
   - "## Panel": the strip has plain stone instead of the swords; its buttons are stubs except Undo and Redo.
   - Not built and named by no slice: the tile and height text over the top left of the map. It needs a slice, and
     one that may edit `editor_screen.cpp` or a stub.
2. Optional: retake `10-match-panel.png` on a map where the hand sees ground (a mission under `Campaigns` or `Maps`);
   the one taken shows a black map beside a correct panel. Staging: force 1600x900 after the settings read in
   `application.cpp`, and for the Menu page call `m_pages.select(kEditorMenuTab)` in the `SideColumn` constructor.
   Rebuild after reverting, because `build/debug` still holds the staged binary.

## For the next slices

- S2b: handle `EditorRequest::Try` in `EditorScreen::frame` (now plays the file on disk); add Save to
  `EditorRequest::Kind` and a button in `ed/menu_page.cpp`; add `paths` to `EditorContext`.
- A1 to A3: `ed/terrain_page.{hpp,cpp}` (`TreeTool`, `TerrainPage`), `mapdoc/src/brush_{kind,height,deposit,objects}.cpp`.
  Alt for picking is read in `TerrainPage::handle`, which runs before the press. Override `takesWheel` for Ctrl and
  Shift with the wheel. A3 places a `CountersView` from `ed/check_view.hpp`.
- B1, B2: `ed/town_page.cpp` (drop `stub_page.hpp`), `ed/selection.cpp`, `mapdoc/src/place.cpp`.
- B3: `ed/players_page.cpp`, `ed/player_selector.cpp`, `mapdoc/src/players.cpp`. Write the active player to
  `session.player`; a page edit is stroke, `session.apply(stroke.takeChange())`, `endStroke`. Changed player colours
  are uploaded by the screen.
- C1: `ed/menu_page.cpp`, `mapdoc/src/new_map.cpp`; `EditorRequest::Open` already reopens.
- C2: `ed/check_view.cpp`, `mapdoc/src/validate.cpp`. C3: `ed/minimap_view.cpp` (the control is hidden until then),
  `ed/layers.cpp` (button disabled, box hidden with zero height).
- A4's gizmo file is not registered: it needs a line in the gizmo CMake list.
