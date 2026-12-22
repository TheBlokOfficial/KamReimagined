# S2b handover

Branch `feat/game-editor-play-loop`, slot1. The feature code is written and committed; formatted, built, and
`tools/check.ps1 -Filter 'game|content|mapdoc|menu|data'` passed 880/880. `main` built clean after the merge except
for what this slice added.

## Steps not done

1. Run the slow cases of `tests/mapdoc/map_file_test.cpp` (tag `[kam][slow]`, needs `KR_KAM_REMAKE_DIR`): every
   installed Remake map saved as a copy. The quick run most likely left it out.
2. Runs: `--editor new --frames 120` and `--editor <installed .map> --frames 120`, exit 0, no `error` on stderr. Also
   `--editor <a broken .krmap> --frames 120` must exit 1.
3. Prove the loop in the running game with temporary, uncommitted staging code (nothing drives the screens in tests):
   edit, save under a name, try, leave the match, undo, save again. Watch:
   - the editor after the return: no fog or other match state left in the shared `TerrainRenderer`;
   - a new map with nothing owned: the match screen with no units, map visible (the copy explores it for the player);
   - Restart from inside the test match (the copy must still exist), and the copy gone once editing goes on;
   - the name field gets the keyboard after Ctrl+S from another tab; Enter and Esc work in it.
4. Screenshots 1600x900 into `C:\Users\TheBlok\AppData\Local\Temp\claude\s\766913520605\scratchpad\shots\`:
   `18-save.png` (name entry open), `19-try.png` (test match on a changed map). Check margins and clipping; the Menu
   page layout (`ed/menu_page.cpp`, `ed/name_entry.cpp`) has not been seen on screen. The notice label "Map saved"
   sits 20 px under the pointer readout (`editor_screen.cpp`).
5. Text ids 343 ("Save") and 551 ("Cancel") were taken from their use elsewhere; confirm the captions on screen.
6. Documents: `docs/design/editor.md` (S2b notes under "## Slices" are now done; "Try map and return" and "## Input"
   as built; `paths` in `EditorContext`), `tools/README.md` or `README.md` if it says the editor cannot save,
   a line under `[Unreleased]` in `CHANGELOG.md`.

## As built

- `mapdoc/map_file.hpp`: save in place (only a `.krmap`), save as a new map in `Maps` (name refused when `Maps` or
  `MapsMP` has it), test copy in `<folder of settings.json>/EditorTry/<name>/`.
- A saved Remake map gets locations, default human, fight mode and the `.txt` flags. It loses the title, description
  and author (and their translations), mission text files and `.script`, and scripted events (noted in the name
  entry before saving; the test match also runs without them).
- New maps have `playableAsSp`. With nothing owned no goals arise, so the test match does not end.
- Close asks only with unsaved changes (Discard changes / Cancel). Closing the window does not ask.
- `EditorDocument::unsaved()` compares a per-step state id (`Edit::state`).

## For later slices

- C1: `ed/name_entry.hpp` is the dialog for Save as (`open`, `refuse`, result with or without a name). Open and New
  need the unsaved question of `EditorMenuPage` (today only Close asks it).
- F8: `completeRemakeMap` in `mapdoc/src/map_file.cpp` is where texts and the rest of a faithful copy go.
- B3: `completeRemakeMap` fills `meta.locations`; `tryPlayer` reads `human` and `defaultHuman`. A new map has no
  locations until the Players page makes them, and nothing may be owned by a player without one.
