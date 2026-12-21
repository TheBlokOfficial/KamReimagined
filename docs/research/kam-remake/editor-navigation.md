# Map editor navigation (r16397)

Flow from the main menu into the map editor and back: pages, dialogs, transitions, save, quick play. Feeds the screen stack. Paths are in `D:\Projekty\kam_remake_ref` (`src\...`). Tags: Observable (the player sees it) or Internal (how Remake does it). Changelog check: the only entries after r16397 (`Changelog.txt:17-21`, heading `r_____`) are a terrain-connectivity fix, a replay fix and an animal fix; none touches editor navigation. Entries older than r16397 mentioning MapEd menu changes (F5 refresh, human-count column, size hint, favourites) are already in r16397.

## Already covered

[menu-shell.md](menu-shell.md) lists `gpMapEditor` in the page table (Main button, Back to Main, "map editor end" return) and the label text id 285. Nothing else on editor navigation exists in the notes; this note adds the rest.

## Q1. Entering from the main menu

- Observable: the main menu has a "Map Editor" button (third button column, `gui\pages_menu\KM_GUIMenuMain.pas:60`, click opens `gpMapEditor` at `:96-97`). No confirmation; the page is a full menu page with a "Back" button at its bottom-left.
- Observable: Back and Esc both return to the main menu (`gui\pages_menu\KM_GUIMenuMapEditor.pas:313-315`, `:896-904`, `:883-893`). Esc first closes an open popup (delete, rename, move), only then goes back.
- Internal: the page is `TKMMenuMapEditor`, one of the menu pages switched by `PageChange`; settings (selected map, filters, new-map size) are saved on Back (`:901`).

## Q2. The map editor page (new map, list, filters, preview)

One screen, three columns (`KM_GUIMenuMapEditor.pas:171-313`):

- Left top, filter panel (Observable): map kind radio (single-player / multiplayer / downloaded, `:176-181`), build/fight radio and coop/special radio (both can be unchecked, `:184-195`), "by player count" checkbox with a 1..12 slider (`:198-205`), eight size checkboxes 32..256 (`:207-216`), "Reset filter" button (`:218`). The coop filter is disabled for single-player maps (`:612-619`).
- Left bottom, new map panel (Observable): width and height each as a radio of 32, 64, 96, 128, 160, 192, 224, 256 plus a numeric box (min `MIN_MAP_SIZE`, max `MAX_MAP_SIZE`, clamped, default 64x64; `:229-257`, `:529-533`); the radio and the numeric box stay in sync. "Create new map" button. Radio rows are hidden when the window is too short, least important sizes first (`:420-448`). The last chosen size is remembered between visits (`:564-576`, `:1158-1162`).
- Middle, map list (Observable): sortable column box of the maps of the selected kind with columns favourite star, build/fight icon, name, human players, locations, size (hint shows dimensions) (`:265-276`); typing searches by name (`:270`); click on a header sorts (`:800-837`); click on the star toggles favourite and saves at once (`:451-485`). Buttons below: "Load existing map" (also double click), "Rename" (replaced by "Move to my maps" for downloaded maps), "Delete" (`:278-293`, `:622-633`). Hotkeys: Enter confirms the open popup, F2 rename, F5 rescan, Delete delete (`:867-880`).
- Right, info panel (Observable): minimap of the selected map (loaded from the map file, not rendered by the game), type labels (coop, special, playable as single-player), description memo, "view readme" button when a readme exists (`:295-311`, `:1057-1119`). Hidden when nothing is selected.
- Popups (Observable): delete confirm (Delete / Cancel), rename (file-name edit, Confirm disabled while the name is invalid or taken), move-to-my-maps (name edit, "exists, overwrite" checkbox) (`:317-406`, `:907-993`, `:1029-1054`, `:1122-1149`). All three are modal over the page.
- Internal: the list is filled by a background scan (`:650-678`); the previously selected map is reselected by its CRC (`:772-779`); the list holds single-player, multiplayer and downloaded kinds together and filters by kind (`:164`, `:740-742`).

## Q3. Entering the editor

- Create (Observable): "Create new map" starts a blank map of the chosen size in the editor (`KM_GUIMenuMapEditor.pas:488-499`; `KM_GameApp.pas:1048-1058`, size clamped again). There is no name step; the map is unnamed until the first save.
- Load (Observable): "Load existing map" or double click opens the selected map in the editor (`:502-526`). The editor remembers whether the map is single-player or multiplayer from the list kind (`:521`, `KM_GameApp.pas:1063`).
- A failed load leaves the menu in place (`KM_GameApp.pas:1060-1061`).

## Q4. Inside the editor: where screen switching happens

- Editor UI is a gameplay-style interface (side panel, map view, minimap) with five tab buttons; the fifth, "Menu", holds the screen-level actions (`gui\KM_InterfaceMapEditor.pas:305-312`, `:1261`; `gui\pages_maped\menu\KM_GUIMapEdMenu.pas:72-91`). Its buttons, top to bottom: Resize map, Quick play, Load, Save, Settings, Quit editor. Each opens a sub-page in the same side panel (Observable) except Quick play and Settings, which are popups over the map (`KM_GUIMapEdMenu.pas:122-145`; quick play is a form, `KM_GUIMapEdMenuQuickPlay.pas:78`).
- Everything else (terrain, village, scripts, mission tabs, tools) is the editor itself, not screen switching.
- Esc closes, in order, the Settings popup, the current tool or sub-page, then the message and extras panels (`KM_InterfaceMapEditor.pas:964-982`). Esc does not quit the editor. Hotkeys can open each menu sub-page (`KM_GUIMapEdMenu.pas:107-119`, `:187-192`).

## Q5. Save, save as, load inside the editor

- Save (Observable): the Save sub-page has a kind radio (single-player / multiplayer), a file-name edit prefilled with the current map name, an "exists, overwrite" warning with a checkbox, Save and Cancel (`KM_GUIMapEdMenuSave.pas:53-78`, `:129-136`). Save is disabled while the name is invalid, and while the file exists until the overwrite box is ticked (`:90-101`). After saving the side panel returns to the Menu page (`:114`). This is both "save" and "save as": there is no separate command; changing the name saves under the new name.
- Ctrl+S (Observable): quick save to the current name and kind without a dialog (`KM_InterfaceMapEditor.pas:1073-1074`).
- Load (Observable): the Load sub-page has the kind radio (single-player, multiplayer, downloaded), a searchable plain list of names (no preview, no filters), Load (or double click) and Cancel (`KM_GUIMapEdMenuLoad.pas:56-81`, `:96-112`). Load replaces the open map at once. There is no unsaved-changes prompt (see Q6).

## Q6. Quit and unsaved changes

- Observable: "Quit editor" shows a page with the text "Any unsaved changes will be lost" and two buttons: "Quit Editor" and "Go back" (`KM_GUIMapEdMenuQuit.pas:41-48`; texts `KM_TextIDs.inc:128,130,543`). Yes ends the editor and returns to the map editor menu page (`:56-60`; `KM_GameApp.pas:675`). No returns to the Menu page.
- Observable: the prompt is shown on every quit, even when nothing changed. Remake keeps no dirty flag for the map: a search for unsaved/modified state in `maped\KM_MapEditor.pas` found only `fIsNewMap` and `fSavedMapIsPlayable` (`:18-19`). Loading another map from the Load sub-page and the Resize page give no prompt at all.
- Internal: a quit goes through `StopGame(grMapEdEnd)`; the game object is destroyed, the menu page is re-shown and rescans (`KM_GameApp.pas:651-678`, `KM_GUIMenuMapEditor.pas:1169-1175`), so the list shows the maps as saved and the last map is selected again by CRC.

## Q7. Play test (Quick play)

- Observable: the "Quick play" popup in the editor starts the current map as a normal single-player game (`KM_GUIMapEdMenuQuickPlay.pas:137-193`). It offers a player picker (only locations that are human-playable and have assets), AI type (classic or advanced, each disabled if the map cannot have it), difficulty list when the map has levels, and two ways to start: "Start without save" (enabled only for an already saved, non-new map with a playable location, `:212-214`) and "Save and start" (the embedded save form: kind, name, overwrite) (`:99`, `:119-126`). Cancel or Esc closes it.
- Observable: the game that starts is the saved file on disk, so unsaved edits are not in it. This is the reason for the two start buttons.
- Observable: during that game the in-game menu and the win/defeat panel gain a "Return to MapEd" button (`gui\KM_InterfaceGamePlay.pas:1060-1064`, `:1474-1477`, `:2471-2482`). Pressing it reopens the same map in the editor from its file (`:1769-1790`, `KM_GameApp.pas:1048-1052`). The edit session (undo history, selection) is lost.
- Observable: the ordinary "quit mission" there ends the game as a single-player result and returns to the single-player map list, not to the editor (`KM_GameApp.pas:656-657`); only "Return to MapEd" goes back.
- Internal: flags `StartedFromMapEditor` and `StartedFromMapEdAsMPMap` on the game (`game\KM_Game.pas:156-157`).

## What the screen stack must host

| Screen or dialog | Kind | Reached from | Leaves to |
|---|---|---|---|
| Map editor menu page (new/list/filters/info) | menu page | Main menu | Main menu, editor (create, load) |
| Delete, rename, move popups | modal on that page | the page | the page |
| Editor session (map view plus side panel) | game screen | menu page, Return to MapEd | map editor menu page (quit), quick-play game |
| Menu sub-pages: Resize, Save, Load, Quit | side-panel pages | editor menu tab | editor |
| Quick play popup (incl. save form) | modal over editor | editor menu tab | editor, or a game |
| Quick-play game | normal game with extra button | quick play | editor (Return to MapEd) or single-player list |

## Not found or not checked

- The Resize sub-page flow and Settings popup were not read (Resize also takes a page-change event, `KM_GUIMapEdMenu.pas:63`).
- Multiplayer-kind map lists inside the editor use the same list; no separate "multiplayer map list" screen exists.
