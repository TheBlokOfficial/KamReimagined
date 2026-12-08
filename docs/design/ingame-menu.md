# In-game menu and pause

Design note for phase 4: the Menu tab of the sidebar (save, load, settings, quit) and the pause. Behaviour comes from
[gui-ingame-menu.md](../research/kam-remake/gui-ingame-menu.md) (Observable rows); the screens, save container and
options page it builds on are in [main-menu.md](main-menu.md) and [ADR-0024](../decisions/0024-main-menu.md). The
technical decisions are fixed in [ADR-0027](../decisions/0027-ingame-menu.md). Saves from inside a match are valid at
any frame since M12, so nothing here needs a `sim` change.

## What the player sees

**Menu tab.** The fourth sidebar tab (the fourth `kTabCount` button in `panel_ui`, hint text 105) opens a page in the
180-wide sub-panel: the 4 tabs hide, a Back button and the title "Options" (TX 110) take their place. Buttons (180x30)
from the top: Load Game (y 20), Save Game (60), Settings (100), Quit Mission (160); then "Game time:" with the HH:mm:ss
value (198, 218) and "Map:" with the map name (240, 260). The area below the map row stays free (the music track row
waits for audio; mission goals, see Later). There is no Restart and no Resume: Back or Esc leaves the page. Opening
any page deselects the selected unit or house.

**The menu does not pause.** The simulation keeps running behind the menu, Save, Load and Settings, as in Remake. Only
the pause key pauses.

**Quit page.** Sub-panel with the question "Are you sure you want to quit this mission?" (TX 113), Quit Mission (y 100)
and Go Back (y 190, TX 115, returns to the menu page). Yes opens the results screen with "Mission canceled", as in
Remake; that screen comes from [ADR-0025](../decisions/0025-mission-goals.md) ([mission-goals-end.md](mission-goals-end.md)).
Until it exists, Yes ends the match and the shell shows the Single Player page. Nothing is saved on quit and nothing
warns about lost progress.

**Save page.** Title "Save Game". A list of the saves (names only, 0,4, 180x220), an edit field (0,235) with focus
and the name preset to the last save name of this match or the map name, "Save already exists" with an Overwrite
checkbox (0,260 and 0,280), and Save (0,300). The existence check runs on every edit; Save is disabled while the name
exists and the checkbox is off, while the name is empty, while it has leading or trailing space, and while it breaks
the name rules (forbidden characters of [menu-load-save.md](../research/kam-remake/menu-load-save.md) section 3; the
stems `autosave` and `autosaveNN` are reserved, because the autosave rotation renames or deletes them). Picking a row
copies its name, so it asks for Overwrite. Save closes to the 4 tabs, with no message. The save is taken at the current
tick while the game runs. A match without a save template (`--map`, `--scenario`, no fingerprint) has Save disabled. An
in-match save also becomes `settings.menu.lastSave`, which the main Load page selects.

**Load page.** A names-only list ordered by name (Remake has no sort; 0,2, 180x260), a description line (map and time
of the selected save, 0,265) and Load (0,300); double click loads. Saves of another version are listed with Load
disabled. No delete, minimap or confirmation: Load replaces the running match at once, with no results screen. The
menu's loading page shows for one frame; Remake shows none here (unverified), a deliberate difference. A failed load
shows the error page.

**Settings.** Remake's popup form over the running game, which stays visible and is dimmed (black, 40 %); the game
is not paused. A parchment (GUIMain #18, stretched to 670x640 around Remake's 600x510 content area) centred on the
whole window, titled "Game Settings" (TX 1531), closed by its Close button (TX 1117) or Esc; a click outside does
nothing. The content is Remake's, at its positions: Graphics, Sound, Video clips (left) and Controls, Gameplay, Mods
(right). Rows with a setting of ours work (SFX and music volume, disable music, shuffle, scroll speed, autosave); the
others are disabled placeholders. Remake's Key-bindings button is left out for now. Window mode, VSync, UI scale and
the classic minimap are in the main menu's options only. Each control applies at once; settings are written when the
form closes.
**Pause.** The pause key P toggles it ("P" is in the overlay text; Remake's default is unverified). The overlay dims
the whole view, shows "PAUSE" (TX 181, `fntAntiqua`, at the vertical centre) and "Press "P" to resume the game" (TX 338,
grey, 20 below) with the pause sprite (rxGui 556, atlas unverified). While paused: the simulation stands still, world
clicks, selection and orders are ignored, the sidebar is blocked by the overlay, speed keys do nothing, and the camera
still scrolls and zooms by key. Pausing releases held scroll keys and cancels a troop-direction drag, as Remake does.
Resuming restores the previous speed, stored apart from the pause. Esc, the volume keys and chat-like keys stay live;
the speed indicator and game clock freeze. P does nothing while the mission-end hold popup or results screen is open.

**Keys.** Esc closes, in order: the join mode, the build tab, the Settings form, then Back if visible. With nothing to
close it does nothing (Remake); today's "Esc leaves the match" was a placeholder until this menu
([main-menu.md](main-menu.md)). Game hotkeys, the pause key included, are ignored while an edit field has focus (Remake
bug fixed in its changelog).

## Technical design

**Pause has reasons.** `MatchScreen` keeps a set of pause sources: the P key, the mission-end hold popup and the
results screen ([ADR-0025](../decisions/0025-mission-goals.md)), and the open in-game menu if a later decision
makes it pause (today it does not). One predicate `maySimulate()` is true when the set is empty; `phaseSimulation`
steps only then. P toggles only its own source; the overlay shows only for it, and the popups own the input while
open. While the gate is closed the match calls a `GameSession` method that only clears the frame events and keeps the
accumulator, so `phaseEvents` does not re-deliver the last frame's events (`followSplit`, jingles, the hold popup) on
every paused frame. `m_previousNs` keeps running, so resuming gives no catch-up burst. No `sim` command exists, so the
state hash, the command log and replays are unaffected. In multiplayer pause becomes a lockstep control message "stop
after tick T", not a `sim::Command`; the gate is where lockstep will feed it. Autosave is tick-driven, so none happens
while paused. Input: `GameInput::update` gets a `worldInput` flag; false skips clicks, drags and hotkeys but keeps
camera keys and zoom. Esc, F5-F8 and P are read in `MatchScreen::phaseInput`, so the text-focus and paused checks go
there before those reads.

**Where the pages live.** The sidebar pages go to `menu` (`InGameMenuPage`, `QuitPage`, `SavePage`, `LoadSidebar`),
built into the match's panel tree under a sub-panel, the way `LoadPage(tree, page, ...)` takes a tree and a parent.
`menu` stays free of `sim` and `game`. The match tree is built from the same `UiAssets` and drawn by the same renderer
as the menu; only sprite 556's atlas is checked. The 1024-wide pages cannot be reused (180 wide, names only), so the
logic is shared and the layout is new: the scan and status check (fingerprint test) move out of `LoadPage` into a
small `SaveCatalog` used by both. The list is `ColumnListState` with one column and no header.

**Settings owner.** The shell's `m_settings` owns the values. `Menu` reads it on show and the pages read and write
through it, so the main menu and the in-match form never hold diverging copies, and `saveSettings` no longer copies
from `m_menu`. The shell applies display each frame (differences only) and writes the file when the form closes.
Scroll speed reaches the camera through `GameInput::setScrollSpeed`, and autosave reads the gameplay setting on every
tick instead of choosing a callback at `enterMatch`. The in-match form is `OptionsPage` in a modal panel with an empty
`LanguageList`.

**Requests.** `MatchScreen::frame` returns `Transition::loadSave(path)` for load and, until the results screen
exists, `Transition::endMatch` for quit. Once it exists, Quit Yes is an internal `MatchScreen` state, not a
`Transition`; the slice that lands second wires it. Save is a callback in `MatchHost`, like `Autosave`:
`SaveAs(name, session, camera) -> bool`, provided by generalising `Shell::autosave` (same `m_saveTemplate`, another
file name), synchronous like autosave. The last save name goes into the session section's `last save name`.

**Load from a match.** The `LoadSave` case with a live match first closes it silently: a `closeMatch()` helper shared
with `endMatch` (reset panel, release cursor, restore title; no `onMatchEnded`, no Single Player page). It opens the
menu if absent (a command-line match has none), shows the loading page, and the existing `m_pendingLoad` path does the
load. A failure goes to the error page, then Main.

**Pause overlay and quit page.** The overlay is a full-window modal control of the match tree, so the `ui` rule "modal
blocks input below" covers the sidebar.

**Edit box.** A single-line `ui` edit control (text, caret, backspace, delete, arrows, Home/End, max length) fed by a
GLFW character callback in `platform::Input`. Keyboard routing sends keys to the focused control first, and
`phaseInput` and `GameInput` skip hotkeys when `ui` reports a text focus.

**Tests (critical only).** `SaveAs` writes the expected file name and `session.lastSaveName` round-trips. Name
validation (empty, spaces, forbidden characters, reserved stems). `SaveCatalog` status and order. Edit control text
editing. Save-then-load hash and pause give no scenario tests: the first is the M12/M13 test and pause is a frame
concept, not a tick command. The `menu` boundary test already covers `sim`.

## Later

**Mission goals in game.** [Deviation #57](deviations.md) (accepted: goals visible in game, text in existing widgets)
may live in this menu, in the free area under the map row or a separate page. It is a later slice owned by ADR-0025,
not counted below. Autosave at match end also stays with the mission-goals slices.

**Decided without change.** Esc with nothing to close does nothing. Quit is confirmed once, load never, as in Remake.
No pause behind the menu, none on focus loss (a setting only on request), no save feedback, no Restart in the menu
(reachable after Quit through the results screen). P is fixed until the controls row.

## Slices

Pause first, since the mission-goals hold popup needs it. Each slice is at most ~300 production lines.

| # | Goal | Files (main) | Lines |
|---|---|---|---|
| IG1 | Pause: P key, reasons and gate, overlay (sprite 556, TX 181/338), event clearing, `worldInput` flag, drag and scroll release, frozen clock | `game/match_screen*`, `game/game_input*`, `game/game_session*`, overlay control in `ui` | ~250 |
| IG2 | Menu tab page (Back, title, buttons, time, map), Quit page, Esc rules | `menu/ingame_menu*`, `game/panel_ui*`, `game/match_screen*` | ~250 |
| IG3 | `SaveCatalog`, sidebar Load page, `LoadSave` from a match with `closeMatch` | `menu/save_catalog*`, `menu/load_page*`, `menu/ingame_load*`, `game/shell*` | ~300 |
| IG4 | Edit control, character callback, basic Save page via `SaveAs`, hotkeys off in text focus | `ui/edit_box*`, `platform/input*`, `menu/ingame_save*`, `game/shell*`, `game/match_screen*` | ~300 |
| IG5 | Save rules: overwrite check, name validation, reserved stems, last save name, Save disabled without template | `menu/ingame_save*`, `game/shell*`, `tests/` | ~200 |
| IG6 | Settings owner in the shell, in-match Settings modal, live scroll speed and autosave | `menu/ingame_menu*`, `game/shell*`, `game/game_input*`, `game/match_screen*` | ~250 |
