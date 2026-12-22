# Editor UI: what stays in the panel, what floats

Research note, 2026-12-22, for slice S2 of [editor.md](../../design/editor.md). Web pages read that day. "Community"
marks a source that is not the vendor's; "-" means not verified.

## Recommendation

One rule: **whatever is used or read while a tool is active never sits on a page that replaces the tool**. Put it in the
fixed part of the panel if it fits, on the tool's own page if it belongs to that tool, over the map only if neither.

- **Fixed part** (new): the free strip between minimap and tab row: player selector, Undo, Redo, Layers button, problem
  count.
- **One floating box**: layers and their legend, top right of the map, closed by default.
- Over the map otherwise only read-only text (tile and height).

## How mature editors place things

| Editor | Tool and settings | View layers | Undo, redo | Minimap; cursor; problems |
|---|---|---|---|---|
| Tiled | per-tool options toolbar [T1] | Layers dock beside the canvas, eye per layer [T1][T2] | standard keys [T3] | minimap dock [T1]; tile x,y in status bar [T4]; counter in status bar opens an Issues dock [T3] |
| OpenRA | tabbed panel on the right, one tab at a time, with a History tab [R1] | dropdown outside the tabs: Grid, Buildable, Marker, each with a hotkey [R1][R2] | buttons outside the tabs [R1] | radar top right, coordinate label outside the tabs [R1]; - |
| Unity Scene view | Tools and Tool Settings are overlays on the view [U1] | View Options overlay [U1] | - | overlays can be hidden, docked, saved as configurations [U2] |
| Unreal | mode switched in the main toolbar; Details docked right [E1] | show flags in the viewport toolbar [E1][E2] | - | log opens from the bottom bar [E1] |
| StarCraft II (community) | panel left of the view changes with the layer; palette per layer [S1] | View menu: pathing, placement grid [S1] | on the bar that is constant across modules, Ctrl+Z/Y [S2] | minimap upper left [S3]; -; - |
| OpenTTD | a floating terraform window holds tools and brush size; letter hotkeys [O1] | separate transparency toolbar, Ctrl+X, settings lockable [O2] | - | - |

Active player: Remake shows it beside the minimap, over every page
([editor-panels.md](../kam-remake/editor-panels.md)); AoE II DE selects it by number keys on most tabs [A1]
(community; the rest of that editor's layout could not be verified). OpenRA's and the others' placement: -.

Inference from these layouts: every editor here that has view toggles changes them **without leaving the tool**. Persistent
companions (layers, minimap, details) mostly sit in docks **beside** the canvas; what lies over it is small: toggles,
dropdowns, overlays the user can hide.

## Guidance

- A mode needs to be visible; NN/g recommends at least two indicators, because mode slips come from not knowing the
  active mode [N1]. Microsoft: change the pointer when a mode changes what the mouse does [M1].
- Modeless windows suit frequent, repeated work; reopen them in the state and place last used [M2][M1].
- A floating panel is for controls related to the content in use [H1]; Apple's warning against covering that content is
  said of HUD panels [H1].

## Every element of "## Panel"

| Element | Place | Shown | Reason |
|---|---|---|---|
| Tab row | fixed panel | always | as in a match |
| Minimap | fixed panel, top | always | navigation during any tool |
| Terrain tools, shape, size, strength, swatches | Terrain page | with the tab | they are the tool; wheel shortcuts already exist |
| Town: Houses, Units | Town page | with the tab | same |
| Player selector (colours, map's slots) | fixed panel | always | chooses whom the tool places for |
| Player settings: used, human, AI, team, colour, start | Players page | with the tab | set rarely |
| Active player's full counters and warnings | Players page | with the tab | comparison is its own task |
| Deposit and tree counts near the active start | Deposit and Tree controls | with the tool | feedback for that stroke |
| Undo, Redo | fixed panel, not Menu | always | needed mid-work, from any page |
| Layers button, with number of layers on ("Layers 2") | fixed panel, not Menu | always | opens the box without losing the tool |
| Layers and legend | floating box | on demand | read while painting; too tall for the strip |
| Tile and height | text top left of map, not clickable | while pointer is on map | read at the point of work |
| Problem count (errors, warnings) | fixed panel, replaces "Check map" | always | updated at stroke end; a problem is seen when made |
| Validation list | panel page, opened by the count | on demand | long, text-heavy, used between strokes |
| Selected house or group | panel page, replaces the current one | on selection | an inspector, as in a match |
| Save, Save as, New, Open, Try, Settings, Quit | Menu page | with the tab | rare or ending actions; Ctrl+S, Ctrl+T cover the frequent ones |

Fixed strip: with swords shown the tab row is at y 368 and the minimap ends at y 186
(`src/game/include/kr/game/panel_layout.hpp:24-40`), leaving about 175 px; three rows of 20 to 24 px fit. It covers the
swords decoration. Swords show from 750 px height and the minimum window is 1024x768
(`src/data/include/kr/data/settings.hpp:19-20`, kept by `ui_scale.hpp:30-33`), so the strip always exists. The brief's
1280x720 is below that minimum.

## The floating box

- **Place**: top right, 170 px wide, 8 px margin, as the match's gizmo panel already does
  (`src/game/src/match_gizmo.cpp:15-16,68`). Top left stays for the readout. At 1024x768 the map is 800x768; a box
  300 px tall (estimate) covers about 8 % of it.
- **Clicks**: the press owns the pointer until release. Starting on the box: never reaches the map. Starting on the map:
  the stroke goes on even across the box. While hovering the box: no brush outline, no wheel brush change.
- **Covering**: not draggable (no new widget). Where the camera is clamped at a map edge the corner under the box cannot
  be scrolled out, so folding must be one key.
- **Fold**: `L`, the Layers button, or a close button in its header; folding leaves the layers drawn. Esc does not
  close it (Esc keeps its order in "## Input").
- **Remembered**: open or closed and the enabled layers, per user, across sessions and across Try.
- **No layer hidden**: the button's count shows that layers are on while the box is closed.

## Shortcuts (none collides with "## Input")

| Key | Action |
|---|---|
| `L` | layers box |
| `G` | grid layer |
| `1`-`8` | active player |
| `F3` | camera to the next problem, list open or not |

Q W E R, the Ctrl combinations, arrows, Alt+click and Esc are untouched. Check `1`-`8` and `F3` against developer keys.

## One rule about tools and pages

A tool paints only while its page is shown; on Players, Menu or the problem list a left click selects. Returning to the
tab restores the tool. A brush outline on the ground and the highlighted tool button are the two indicators [N1].
"## Input" does not say this today.

## Changes to the slices

| Slice | Change |
|---|---|
| S2 | `side_column` gets the fixed strip (selector slot, Undo, Redo, Layers, problem count) and an anchor over the map with the pointer rule above; the tool/page rule in `EditorPage`/`MapTool`; stubs include a counters view that the Terrain page can call |
| C1 | Menu page drops Undo, Redo, Layers, Check map |
| C2 | counts exposed per player for the Terrain tools and the Players page; count button, list page, `F3`. The line in `terrain_page.cpp` belongs to track A, so S2 or A3 adds the call |
| C3 | layers box in `ed/layers.cpp` with `gizmo::TogglePanel`, header with close, legend, remembered state (also touches `data` settings), `L`, `G` |
| B3 | fills the selector in the fixed strip; no selector on the Players page |

Unchanged: tabs and their pages' tool controls, panel width, background and widgets, house and group panels, readout,
input table, Try flow, validation levels, gizmo layers, A4.

## Sources

- [T1] https://raw.githubusercontent.com/mapeditor/tiled/master/src/tiled/mapeditor.cpp
- [T2] https://doc.mapeditor.org/en/stable/manual/layers/
- [T3] https://raw.githubusercontent.com/mapeditor/tiled/master/src/tiled/mainwindow.cpp
- [T4] https://raw.githubusercontent.com/mapeditor/tiled/master/src/tiled/abstracttiletool.cpp
- [R1] https://raw.githubusercontent.com/OpenRA/OpenRA/bleed/mods/common/chrome/editor.yaml
- [R2] https://raw.githubusercontent.com/OpenRA/OpenRA/bleed/OpenRA.Mods.Common/Widgets/Logic/Editor/MapOverlaysLogic.cs
- [U1] https://docs.unity.com/en-us/engine/6000.0/manual/working-with-scenes/scenes-manage-gameobjects/overlays/default-overlays-reference
- [U2] https://docs.unity.com/en-us/engine/6000.0/manual/working-with-scenes/scenes-manage-gameobjects/overlays
- [E1] https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-editor-interface
- [E2] https://dev.epicgames.com/documentation/en-us/unreal-engine/viewport-show-flags-in-unreal-engine
- [S1] https://s2editor-guides.readthedocs.io/New_Tutorials/02_Terrain_Editor/019_Terrain_Editor_Interface/
- [S2] https://s2editor-guides.readthedocs.io/New_Tutorials/01_Introduction/003_Navigating_the_Interface/
- [S3] https://wiki.hiveworkshop.com/index.php/Editor (search excerpt only)
- [O1] https://raw.githubusercontent.com/OpenTTD/OpenTTD/master/src/terraform_gui.cpp
- [O2] https://wiki.openttd.org/en/Manual/Transparency%20options
- [A1] https://ugc.aoe2.rocks/scenarios/
- [N1] https://www.nngroup.com/articles/modes/
- [M1] https://learn.microsoft.com/en-us/windows/win32/uxguide/cmd-toolbars (Windows 7 guide)
- [M2] https://learn.microsoft.com/en-us/windows/win32/uxguide/win-dialog-box (Windows 7 guide)
- [H1] https://developer.apple.com/design/human-interface-guidelines/panels
