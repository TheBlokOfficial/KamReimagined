# Lobby polish recon: location icons, team lines, edit-field selection/clipboard

Reference: `D:\Projekty\kam_remake_ref` (read-only). Tags: O = observable, I = internal. Nothing found in Changelog.txt that changes
these three features after r16397 (Grep for selection/clipboard hits only older entries, e.g. line 1054 Ctrl+arrows word jump,
line 1453 chat markup selection; not verified against the r16397 date line by line).

## A. Clickable numbered location icons on the lobby minimap

Remake
- O: `TKMMinimapView` with `ShowLocs := True` draws, per hand with `HandShow` and a non-zero `HandLocs`, a filled circle of radius
  `fLocRad = 8` in `HandColors[I]`, then the number `I+1` centred (font `fntOutline`, y offset -6). All circles first, then all
  numbers, so close circles do not cover digits. `KM_ControlsMinimapView.pas:84,303-331`. No sprites: circle plus font text.
- O: Colour = the colour of the player who holds that location; a free location is `$7F000000` (half-transparent black).
  `KM_GUIMenuLobby.pas:1906-1914`. Only locations that `CanHuman` are shown (`KM_MinimapMission.pas:61-62`).
- O: Click (on mouse-up, left or any button, no button check) inside a circle (distance < 8) fires `OnMinimapLocationClick(I)`; the
  first match wins for overlapping circles. `KM_ControlsMinimapView.pas:216-229`.
- O: Handler `MinimapLocClick` sets the click only when `canEdit` = (host, or room not "host does setup") and (host, or my
  slot not ready). Then `SelectHand(mySlot, loc+1)` and the row's location drop-down is synced.
  `KM_GUIMenuLobby.pas:2110-2127`. A taken location: the circle is clickable like any other; the outcome is whatever `SelectHand`
  does (not read here; open question). Save mode: the same code path; the minimap is only built for `ngkMap` updates (line 1917),
  so no minimap for a loaded save (inferred, not verified).
- I: single minimap control reused by menus and game; the lobby sets `ShowLocs` after construction (line 593).

Ours
- Markers already exist and match Remake's look: `MapPreviewMarker`, `drawMapPreviewMarkers` (disc, number, radius 8,
  discs then numbers), `markerAt` hit test (Remake's distance < radius test). `src/content/include/kr/content/map_preview.hpp:50-107`,
  used for drawing by `src/game/src/game_ui.cpp:322-330`.
- Lobby build: `LobbySetupPanel::showPreview` pushes markers for every `canBeHuman` location with the map's own colour
  (`src/menu/src/lobby_setup_panel.cpp:292-322`); preview only rebuilt on map choice, so the disc is not the occupant's colour and
  does not go half-transparent when free (inferred; no code recolours it).
- Missing: click handling in the lobby. The single-player page already does exactly this (`src/menu/src/single_map_page.cpp:498-514`,
  `markerAt` over `m_hitImage`, then drop-down sync) so the pattern is reusable. The lobby panel does not keep a hit image.
- Sprites: none needed (discs are drawn into the image; Outline font already used).

## B. Lines between allied locations

Remake
- O: Before the circles, for every pair I<K of shown hands with the same non-zero `HandTeam`, a line from centre to centre in white
  `$FFFFFFFF` via `TKMRenderUI.WriteLine` (width not set in the call; default 1 px, not verified). `KM_ControlsMinimapView.pas:305-315`.
- O: Team source: occupant's team; for an unoccupied location the team of "random" players if all remaining
  free locations are filled by random-location players of one team, else 0 (no line). `KM_GUIMenuLobby.pas:1921-1965`.
  Lines also drawn under the numbers/discs (order above).

Ours
- Nothing: no team input to the preview and no line drawing in `drawMapPreviewMarkers`. The lobby panel does not seem to know
  rows' teams at preview time (I did not read the room model; `Grep team` in `kr/content` loc headers found nothing).
- Needs: team per location from the room state, plus recolouring markers by occupant (shared with A), then a line rasteriser
  (Bresenham, 1 px white) in the marker drawing function, called before discs. No sprites.

## C. Edit fields: mouse selection, shortcuts, clipboard

Remake (`TKMSelectableEdit`, `src/controls/KM_ControlsEdit.pas`)
- O keyboard: Ctrl+A select all (336), Ctrl+C copy selection (339), Ctrl+X cut (341), Ctrl+V paste replacing selection or inserting
  at caret (348-361); Backspace/Delete remove the selection first (367-378); Left/Right/Home/End with Shift extend the selection
  (`IsSelecting`, 391-402); Ctrl+Left/Right jump by word (304-310; Changelog line 1054). Typing over a selection replaces it (414).
  Allowed Ctrl combos in an edit: Left, Right, A, C, X, V only (650), so other Ctrl+key (e.g. beacon) pass through.
- O mouse: left-down focuses and puts the caret at the clicked char; Shift+left-down extends the selection from the old caret
  (432-450); left-drag selects from the press point, and drags past the left edge scroll the text (453-470); release ends the drag
  (473-478). Click on another control clears selection (511-514). No double-click word select found.
- O look: highlight rectangle at `AbsTop+3`, height `Height-6`, from the text offset +4, clamped to `Width-8`, colour
  `clTextSelection = icSteelBlue` (`KM_Defaults.pas:1038`, `KM_ControlsEdit.pas:481-495`).
- I: clipboard is the Delphi VCL `Clipboard.AsText` (system clipboard, Unicode); pasted text is not filtered here by me
  (not checked whether disallowed chars are stripped, check `IsCharValid` use at 414-420 before adopting).

Ours
- `ui::EditBox` (`src/ui/include/kr/ui/edit_box.hpp:25-64`, `src/ui/src/edit_box.cpp:74-95`): text plus one caret, single-byte chars;
  handles typed chars, Backspace, Delete, Left, Right, Home, End. No selection, no Ctrl handling, no mouse caret placement (not
  verified in `widgets.cpp` `drawEdit`/click code; `widgets.hpp:688,720`). Edit widgets live in `UiTree` (`m_edits`, `addEdit`).
- Input has what is needed for shortcuts: `Modifiers{shift,ctrl,...}` at press edges and key edges
  (`src/platform/include/kr/platform/input.hpp:55-56,89-145`) and `Key::A..Z`; mouse down/up/position exist.
- Clipboard: none in our code (Grep found no "clipboard"). Platform layer is GLFW (`src/platform/src/window.cpp:8`); GLFW provides
  `glfwGetClipboardString` / `glfwSetClipboardString` (UTF-8, needs the window handle, main thread). No new dependency: add
  `getClipboard()/setClipboard()` to `platform::Window` and hand the paste text to the UI as a string per frame (UiTree stays
  platform-free). GLFW version quote not checked against `cmake/Dependencies.cmake`; the functions exist since 3.0.
- Sprites: none; selection is a filled rectangle (steel blue) like Remake; the bevel/label approach (`display()` string with "|")
  needs a rect drawn behind the text, so the widget needs the text metrics for the selection width (font advance sums).

## Proposed slices

| # | Goal | Files | Size | Owner decision / dependency |
|---|------|-------|------|------------------------------|
| 1 | Lobby: click a location marker to pick it (same canEdit rule as the drop-down, host-does-setup, ready) | `src/menu/src/lobby_setup_panel.cpp/.hpp`, lobby page glue | read ~4 files, write ~60 lines; cheap model | none; copy single_map_page pattern. Need to read what `SelectHand`-equivalent does when location taken |
| 2 | Marker colour = occupant's colour, half-transparent black when free, refreshed on room change | lobby_setup_panel, `map_preview.cpp` (alpha for disc) | read ~5, write ~80 | none; do before or with slice 1 (visible effect of A) |
| 3 | Ally lines on the marker image (needs team per location, incl. random-team rule) | `map_preview.cpp/.hpp` (+ tests: line pixels), lobby panel | read ~4, write ~100 | none; confirm the rng-team rule is wanted or take the simple "occupied only" rule |
| 4 | EditBox selection model + Ctrl+A/X/C/V, Shift+arrows/Home/End, Ctrl+arrows (word) | `edit_box.hpp/.cpp`, unit test (selection logic is a critical parser-like test) | read ~3, write ~200 | none |
| 5 | Clipboard in `platform::Window` and plumbing to `UiTree` | `window.hpp/.cpp`, `input.hpp` or frame text, `widgets.cpp` | read ~5, write ~60 | no new dependency (GLFW already present); a scope check that platform may export it |
| 6 | Mouse caret placement, drag selection, Shift+click, selection rectangle (steel blue) in `drawEdit` | `widgets.cpp/.hpp` (click/drag, glyph advances) | read ~4, write ~150 | none; Opus not needed, but needs font-metrics access in the widget |

Order: 4, 5, 6 (C) are independent of 1-3 (A, B). Opus only likely worth it for 6 if font metrics are entangled; otherwise Sonnet.
Open questions: SelectHand result for an occupied location; whether paste strips disallowed chars (we should: keep `AllowedChars`
rules and the max length).
