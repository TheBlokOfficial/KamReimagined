# Phase 10 risk audit 4/4: editor screen, gizmo, render, menu

Diff `35831e00..main`. Read-only: nothing was built or run, so every finding comes from following the code.
**Verdict: approve with fixes.** No blocker, no major, 3 minor, 4 nit.

## Findings

### 1. [minor] A failed Save or Try can be invisible
`src/game/src/editor/side_column.hpp:39`, `src/game/src/editor/menu_page.cpp:167-174`,
`src/game/src/editor_screen.cpp:402-405, 437-443`

The failure text is `m_statusLabel`, a child of `m_menuRoot`, which is visible only while `atHome()`. `openMenu()`
only selects the tab and does not call `home()`; switching to another tab keeps the menu page's sub-view open.

Steps: Menu, Map settings (or Resize), then press Ctrl+S or Ctrl+T (from that view or any other page) and have the
write fail. For Ctrl+T the unsaved-changes question hides it too (`saved()` closes the question and the name entry
only on the save path). Effect: nothing on screen says the save failed; only the log has it, and the missing "Saved"
notice is the one hint.

Fix: call `m_menu.home()` in `EditorScreen::showFailure` before `showFailure(message)` (for example from
`SideColumn::openMenu()`; `askName` already does it).

Related nit, same cause: `PageSwitch::escape` (`page_switch.hpp:56-61`) opens the Menu page with whatever question or
name entry was left there, while a click on the Menu tab calls `home()`. The same `home()` call on that route fixes it.

### 2. [minor] A Remake map whose mission cannot be applied opens stripped, with no notice on screen
`src/game/src/editor_screen.cpp:140-153`

When `loadMapFile` returns a `missionNote`, the editor shows the terrain only (no houses, units, players' settings)
and writes one Info line to the log. The author may edit and save it as a new map believing it is complete. The
original file is safe, because a Remake map is never written in place.

Fix: show the note on the editor (the Menu page's status line, or the passing notice with its own text), at Warning
level in the log.

### 3. [minor] Reveal areas are recomposed every frame
`src/game/src/editor/players_page.cpp:111-162, 234-241, 506-518`, `src/game/src/editor/side_column.hpp:79-81`,
`src/game/src/editor_screen.cpp:756-763`

While a player's settings are shown, every reveal area of that player is cut into the ground triangle by triangle and
uploaded again each frame, and so is the area under the pointer with the reveal tool. The work grows with radius
squared: at `kMaxRevealRadius` = 64 one area walks about 33 000 triangles, clipping the rim ones against 48 edges,
with nothing changed. The frame cost was not measured.

Fix: keep the ground overlay and rebuild it only when the player, `mapChanges` or the list of reveals changes.

### 4. [nit] A digit key during a stroke hands the rest of it to another player
`src/game/src/editor/player_selector.cpp:77-82`

Keys 1 to 8 are read while a road, unit or reveal stroke runs; the tools read `session.player` on every drag, so one
undo step ends up split between two players. Fix: ignore the keys while `document.strokeOpen()`.

### 5. [nit] Small duplication inside the editor
- Centring the camera on a tile: `check_view.cpp:155-160` and `side_column.cpp:195-201`, identical. Worth one helper.
- "Player %d" filled by hand: `selection.cpp:37-43`, `check_view.cpp:27-34`, `player_selector.cpp:42-50`. Worth one
  helper, or `LocalizedTexts::text(id, argument)` if it fills `%d`.

### 6. [nit] Entity scans every frame
`minimap_view.cpp:131-139` computes `content::playerStandIn` for each player without a start on every frame while the
player settings are shown; `players_page.cpp:464-469` recounts the player's houses and people. Linear in entities, not
in map tiles. Fix only if it shows in a profile: key both on the document revision.

### 7. [nit] Comment rules
One group: `src/render/src/terrain_appearance.cpp`, 2 added lines that cite ADR-0004. A search of the added lines for
ADR numbers, `.md`, "slice", "previously", "used to", "finding" and "deviation" found nothing else (it does not catch
every form of history comment).

## Looked at, nothing found
- **Try map and return:** document, history, camera and tool stay; the world, look and team colours are uploaded
  again; the minimap and gizmo are invalidated; the scratch copy is removed only once editing goes on.
- **Unsaved state:** leaving asks; saved state survives undo, redo and history trimming; resize is one history step.
- **Name clash and overwrite:** in place only for our format under its own name; any other taken name is refused; a
  failed in-place write keeps the old pair and the document stays unsaved.
- **Lifetimes:** selection is held by type and tile and dropped when it no longer resolves or on resize; display world
  ids are looked up anew on each use; strokes end on page change, focus loss, save, try and leave.
- **Refresh:** no stale terrain, object, minimap, layer, problem list or vein label found after an edit, undo or
  resize; map problems are recomputed only on a new revision.
- **Gizmo in multiplayer:** no path found. Layers are created only if `gizmoAllowed`, and drawing, panel and minimap
  tint all check `multiplayer()` at use. Sources are const (`const sim::World&` is the read view by design).
- **Match and editor copies (item 4):** map view, world drawing, minimap drag, panel backdrop and quit page are shared.
  Both name entries use `isValidSaveName`.

## Missing critical tests
No clear gap where a silent bug could live: save and name clash, the test copy, unsaved state, screen flow with an
editor origin, the gizmo multiplayer gate and selection across undo have tests by name. The test bodies were mostly not
read, so their coverage of resize plus undo together with `unsaved()` is not confirmed.

## Suspicions, not confirmed
- `askName` presets the file's stem into an `Ansi7` field; a non-ASCII stem might be altered and then count as a new name.
- `platform/src/recycle.cpp:34`: with `FOF_NOCONFIRMATION` and no `FOF_WANTNUKEWARNING`, deleting a map on a volume
  without a recycle bin may remove it for good.
- Two game instances sharing one settings folder share `EditorTry/<map name>` and can remove each other's copy.

## Not covered
`command_line.cpp`; the match-side refactors (`game_session`, `match_screen`, `game_input`, `group_march`, `panel_ui`,
`match_launcher` beyond the gizmo gate); gizmo layers and toggle panel; render beyond parts of `terrain_renderer`
(GL resource lifetime in `map_draw_renderer` not checked); `ui` widgets and panels; the menu map page beyond rename and
delete; editor headers not quoted above, `editor_icons`, `picture_field`; `cmake`, `tools`; module dependencies against
`overview.md`.
