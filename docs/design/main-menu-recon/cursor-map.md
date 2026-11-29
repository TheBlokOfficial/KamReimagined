pinned to commit 3cc1f62

# Cursor map: Remake cursors vs our code, and the slice split

Tags: **O** Observable, **I** Internal. Remake refs in `D:\Projekty\kam_remake_ref` (**R**), read only.

## 1. Findings

- The match already has the full cursor set (gauntlet, 8 scroll arrows, drag, info, attack, join yes/no), built as GLFW hardware cursors from GUI.rxx. The OS arrow shows **only outside a match**: `Shell::menuFrame` never calls `showCursor`, and `GameUi::buildCursors` runs lazily on the first `showCursor` call (match only). So the menu fix is one call.
- Not yet in our code and visible in Remake matches: Beacon (456), Edit (453, text field), DragUp (449, slider/dragger), the troop direction selector (Dir0-7/NA, 511-519), Invisible. Map editor only: PaintBucket (661).
- Remake keeps the default cursor (not Info) while a placement mode (road/field/wine/erase/house) is active, so there is **no placement-specific cursor to add**; the placement look is the tile overlay we already draw (`build_cursor.cpp`).
- Nothing in the changelog after r16397 changes cursor sprites (only "do not allow beacon cursor over game stats screen", Changelog.txt:727, which is older and already in the sprite set).

## 2. Remake

| Tag | Finding | Src |
|---|---|---|
| O | Kinds: Default, Info, Attack, JoinYes, JoinNo, Edit, DragUp, Dir0-7, DirNA, Scroll0-7, Beacon, Drag, Invisible, PaintBucket, AnimatedDirSelector (custom `cur1.ani`, optional file) | R src/res/KM_ResTypes.pas:229-237; KM_System.pas:92,177-193 |
| O | Sprites in GUI.rx (1-based ids): Default 1, Info 452, Attack 457, JoinYes 460, JoinNo 450, Edit 453, DragUp 449, Dir0-7 511-518, DirNA 519, Scroll0-7 = 4,7,3,9,5,8,2,6, Beacon 456, Drag 451, PaintBucket 661, Invisible 999 (a 1x1 transparent cursor) | R KM_ResTypes.pas:241-245 |
| O | Hotspot = max(-pivot + manual offset, 0) per axis. Offsets X: Info 0, Attack 20, JoinYes 0, JoinNo 0, Edit -8, DragUp 9, Scroll 8/17/17/17/8/0/0/0 (SH=8, SF=17) ; Y: Info 9, Attack 10, JoinYes 18, JoinNo 20, Edit 44, DragUp 13, Scroll 0/0/8/17/17/17/8/0, Beacon 28, PaintBucket 28 | R KM_System.pas:86-90,149-150 |
| I | Made once at start: each sprite RGBA -> 32-bit DIB, alpha 0 or 255 (binary), `CreateIconIndirect` into `Screen.Cursors`; hardware OS cursors, not drawn by the renderer. A missing sprite is skipped (OS arrow) | R KM_System.pas:110-171 |
| I | Switching = `gSystem.Cursor := kind` (sets `Screen.Cursor`); resets to Default on game start/end and resource load | R KM_System.pas:77-81; KM_Game.pas:510,1168; KM_Resource.pas:173; KM_GameApp.pas:709 |
| O | Menu: Default; Edit over text fields, DragUp over draggers (set by controls on mouse move, reset to Default off them); Credits page sets Default | R KM_Controls.pas:2026-2032; KM_GUIMenuCredits.pas:125 |
| O | Match, in priority: Beacon (beacon mode, also over controls); over a control: Default (keeps Edit/DragUp, Scroll); direction selection: Invisible + the Dir image; placement mode (`cmNone` not): Default; Join mode: JoinYes (own warrior of the same group type, not in the group) else JoinNo; own/ally entity: Info; selected own group over a revealed tile: Attack on an enemy, else Default; else Default | R KM_InterfaceGamePlay.pas:3740-3869 |
| O | Edge scroll: 16-entry table maps the viewport edge flags to Scroll0-7 (up, then clockwise); Drag while the middle button drags the map | R src/gui/KM_Viewport.pas:364-367; KM_InterfaceGame.pas:407 |

## 3. Our code

| Need | Today | Src |
|---|---|---|
| Kinds and sprites | `CursorKind`: Default, Scroll0-7, Drag, Info, Attack, JoinYes, JoinNo; `cursorSpec`: sprite ids and offsets equal Remake's table (1; 4,7,3,9,5,8,2,6; 451; 452; 457; 460; 450) | src/game/include/kr/game/panel_layout.hpp:63-97; src/game/src/panel_layout.cpp:5-23 |
| Sprites in memory | `UiFiles::gui` (GUI.rxx `RxxSprite` with `rgba`, `pivotX/Y`) stays alive in `GameUi`; the 14 cursor sprites are copied into `m_cursorSprites` in the ctor, so any GUI sprite id is available | src/game/src/game_ui.cpp:157-162; game_ui.hpp:116 |
| Build and show | `buildCursors` (alpha forced to 0/255, `createCursor` with `cursorHotspot`), `showCursor` (builds lazily, skips if unchanged, `resetCursor` when the sprite is missing) | src/game/src/game_ui.cpp:25-36,227-263 |
| Window API | `createCursor(CursorImage)` -> `CursorHandle` (`glfwCreateCursor`), `setCursor`, `resetCursor`, `destroyCursor`, `setCursorVisible`, `setCursorConfined` | src/platform/src/window.cpp:484-519; window.hpp:25-35,78-95 |
| Match choice | `MatchScreen::cursorKind`: Drag, edge arrow, Join, Attack, Info/Default, called each frame from `phaseCursor` | src/game/src/match_screen.cpp:187-193,225-242 |
| Placement | Default while a build mode is active (falls through to Info only over an own unit/house); Remake gives Default. Check whether `overOwnUnit()` is suppressed in build mode | match_screen.cpp:241 vs R KM_InterfaceGamePlay.pas:3815-3821 |
| Menu | `Shell::menuFrame` polls, updates, draws; no cursor call. `m_ui` (GameUi) exists there | src/game/src/shell.cpp:205-238 |
| Not done | Beacon, Edit, DragUp, direction selector (march uses an image drawn by `GameUi::draw` + hidden cursor via `syncCursor`), PaintBucket | game_ui.cpp:174-187; group_march.hpp:77-79 |

## 4. Recommendation

Keep the hardware cursor (`glfwCreateCursor`), as it is. It has no lag, honours VSync-independent pointer speed, and the code exists; drawing in the renderer adds a frame of latency and a hidden OS cursor for nothing. The API shape is already `GameUi::showCursor(window, CursorKind)` with cursors created once; no new `platform` API. The hardware cursor limits it to the image size the OS accepts (GUI sprites are small), the same as Remake.

Slices:

| Slice | Content | Files | Lines |
|---|---|---|---|
| S1 gauntlet in the menu | In `Shell::menuFrame` call `m_ui->showCursor(m_window, CursorKind::Default)` once per frame (it is cached, so cheap); optional: after a match returns to the menu the cursor is Default again, covered by the same call | src/game/src/shell.cpp | ~5 |
| S1b (optional, same slice) | Edit cursor over text fields and DragUp over sliders in menu pages: needs `CursorKind::Edit/DragUp` (453/449, offsets -8,44 / 9,13), and a "hover" query from the menu; a visible change, so it goes to deviations.md only if we deviate | panel_layout.hpp/.cpp, menu pages | ~60 |
| S2 match | Already done except: Beacon (456, offset 0,28) if beacons exist in the game (they do not in our scope; check game.md first); confirm the placement-mode rule above; direction selector uses the image path, no work | match_screen.cpp | ~10-20 |

Result: S1 is a ~5-line change plus a test-free in-game check; there is no S2 edge-scroll or army work left, as these exist.

## 5. Not verified

- Whether our menu has text edits or sliders that would show Edit/DragUp (Remake does; I did not grep `src/menu`).
- Whether `overOwnUnit()` is false in build mode (source of `m_input` flags not read).
- Why the owner saw the arrow in a match, if they did; if so, a missing GUI.rxx sprite 1 or a focus issue would be the other cause (`buildCursors` falls back to the OS arrow when a sprite is absent, game_ui.cpp:234-236).
