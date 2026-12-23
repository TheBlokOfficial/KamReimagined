# Phase 10 risk audit, part 4b: presentation outside the editor screen

Diff `35831e00..main`, read-only, nothing built or run. No major findings.

## Findings

1. **minor** `docs/design/deviations.md:32` — deviation #66 still says minimap roads have one neutral colour, but
   `src/game/src/minimap.cpp:395-398` paints a road in its owner's colour (`docs/design/minimap.md:52` agrees with the
   code; `docs/decisions/0032-minimap.md:6` records neutral roads). Effect: the document the owner decides from is
   wrong. Fix: update the first sentence of #66.
2. **nit** `src/render/src/terrain_appearance.cpp` (`groundLook`, two comments citing "ADR-0004, point 8") — comments
   of a new function point to a decision record. Fix: drop the references; the reasons are already in words.
3. **nit** `src/ui/include/kr/ui/panel_kit.hpp` (side page comment, "as Remake's do") — bare "Remake does X" on an
   added line. Fix: state the reason in game terms.
4. **nit** `src/game/src/match_gizmo.cpp:54-75` (`MatchGizmo::updatePanel`) — while the match UI holds the mouse the
   panel tree is not updated, so a checkbox hovered just before (the panel tree's windows overlap it) can keep its
   hover look. Developer build only. Fix: update the tree with a pointer outside the panel.

## Checked, no finding

- **Gizmo in multiplayer (match side):** no path found. `gizmoAllowed` refuses player builds, guests and more than one
  start slot (`match_launcher.cpp:449,557`); `GameSession::gizmo()` and both draw calls also check `multiplayer()`
  (`game_session.hpp:218`, `game_session.cpp:375,393`); the minimap tint is empty in multiplayer
  (`match_gizmo.cpp:16-23`); `Host::multiplayer()` stays true after peers leave.
- **Gizmo reads:** `const` `Terrain`/`PassabilityCache` only, matching the module's entry in `overview.md`; DEPS match.
  Tile, vertex and mark ranges are clipped to the map.
- **Gizmo cost:** nothing without `--gizmo`. With it and no layer on, an empty compose per tick; the minimap tint then
  walks every tile each 10 ticks (developer only).
- **Match refactors:** draw order, `drawWorld`, camera opening and clamping, minimap drag and aim, direction choice,
  settings and quit pages, build and statistics page closing behave as before. Intended changes: citizens and owner
  road colours on the minimap; a selection now closes the build page.
- **Renderer:** preview and style rectangles are clipped; `setTerrain` resets the preview; `MapDrawRenderer` recreates
  its texture on a size change; GL objects are RAII-owned.
- **Host lobby refusal:** `m_router` exists whenever a room is hosted, so `LobbyStartRefused` aborts the start. The
  map's fog lock is enforced by the room too (`lobby_room.cpp:540`).
- **Build:** the importer copy (`copy_if_different`) re-runs imports only on changed bytes; module-filtered
  `check.ps1` runs still build `kam_reimagined_data` for the suites that declare it (`tests/CMakeLists.txt`).

## Copies between editor and match or lobby

World drawing, rally flag, minimap aim and drag, settings window, quit page and map view cursors are now shared. One
pair seen outside the editor screen: the map fog rule in `menu/src/single_map_page.cpp:332-341` and
`lobby_setup_panel.cpp:172,196-200`. They differ on purpose in the fallback (dynamic against the host's last choice);
joining is not worth it.

## Missing critical tests

None established. `gizmoAllowed` appears covered by `tests/game/match_launcher_test.cpp` (matched by search, cases not
read). Whether the real `platform::isLink` (junction guard before a map is deleted) has a test was not verified.

## Unconfirmed

- `GameUi::setLanguage` (`game_ui.cpp:379`): if a font change rebuilds the atlas, the terrain and object pictures set
  once at `application.cpp:377-378` would turn blank.
- Packaging of the new data files (`objects/object_groups.json`, `ui/icons/*`): they are in the build's data list;
  the install/package rule was not read.
- `shell.cpp` (`--editor` missing file): `map->string()` can throw on a name outside the code page.
- `TerrainView::roadOwners` is live even in the fog-remembered view; no way found for a road to change owner unseen.
- `stb` now ships in the game (it was tests only, same pinned hash); whether that needed the owner's consent.

## Not covered

- `ui`: the `army_panel`, `house_panel`, `number_field` and `widgets` changes were read once for obvious faults only;
  `ui` headers not read.
- `menu`: map editor page file operations (`content::renameMap`/`deleteMap`, `map_files`, save name rules now in
  `content`) are outside this scope.
- `terrain_renderer` partial updates after mining (dirty mask for ground-only changes) not traced into `sim`.
- `tools/asset_import` beyond its `CMakeLists.txt`; `tools/package.ps1`; `cmake/Dependencies.cmake` licence files.
- `src/game/src/editor`, `editor_screen.*` (part 4a).

## Settled

Read-only, nothing built or run.

**(a) Editor pictures blank after a font-set language switch: refuted.** `Shell::switchLanguage` (`shell.cpp:1374-1379`)
calls `GameUi::setLanguage` (`game_ui.cpp:379-395`), which keeps the tree's atlas map and sprite sizes, moves the new
fonts in and calls `setFontPages`. `UiRenderer::setFontPages` (`ui_renderer.cpp:537-560`) replaces only the font
textures; the sprite atlas is built once (`ui_renderer.cpp:504-506`, via `GameUi::create`, `application.cpp:244,366`),
so the pixels written by `setPicture` at `application.cpp:377-378` stay. The editor builds its tree from the current
`assets()` (`editor_screen.cpp:46`).

**(b) Terrain not redrawn after a ground-only or other kind/height-less change: refuted.** The only ground read by the
look is under the last stone piece (`terrain_appearance.cpp:500-505`). A ground write marks `Kind`
(`document.cpp:229-232`), undo and redo included (`document.cpp:272-276`); the display world copies ground
(`display_world.cpp:264`); `Kind` recomputes the tiles around the vertex (`terrain_renderer.cpp:516-520`). `target`,
`tileBase` and `mineSite` are not read by `src/render`. Saved looks and styles mark `Deposit` (`document.cpp:198-211`,
`editor_screen.cpp:615-629`). In a match nothing in `sim` calls `TerrainState::setGround`.
Nit: the comment at `document.cpp:229` ("The ground is not drawn") is wrong for the last stone piece.

**(c) State errors in the widgets the editor uses: no major or minor one found; one nit, confirmed by reading.**
`NumberField` clears its hold state only inside `steps()` (`number_field.cpp:73-76`), which pages call only while the
field is in use (`town_page.cpp:123-128`, `selection.cpp:339-378`). Trigger: hold "+", let the field go away while held
(a key that changes the tool or the selection), release, show it again, press "+": `m_held` still equals the button and
`m_nextMs` is past, so it steps on the press instead of the release, and a hold of over 100 ms steps twice instead of
waiting 200 ms. Smallest fix: in `steps()`, take the press branch also when the previous call was not on the previous
frame, or add `release()` and call it where the page hides the field.
Read: `number_field`, `UiTree::update`, hit test, edit focus and stale-dropdown closing, `ArmyPanel::apply`, the parts
of `HousePanel` that show the editor's controls. Not read: drawing code, `column_list`, `edit_box`, `memo`,
`build_panel`; without the diff, "changed in phase 10" was not separated from older code.
