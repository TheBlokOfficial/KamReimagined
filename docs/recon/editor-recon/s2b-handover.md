# S2b handover

Branch `feat/game-editor-play-loop`, slot1. The loop was proven on the real screens with uncommitted input
staging (removed), and the defects found are fixed and committed. Formatted; all targets build without warnings;
`tools/check.ps1 -Filter 'game|content|mapdoc|menu|data'` passed 881/881.

## Steps not done

1. Slow cases of `tests/mapdoc/map_file_test.cpp` (tag `[kam][slow]`): every installed Remake map saved as a copy.
2. Runs: `--editor new --frames 120` and `--editor <installed .map> --frames 120` without any `error` line on stderr
   (the staged runs of both exited 0); `--editor <a broken .krmap> --frames 120` must exit 1.
3. Documents:
   - `docs/design/editor.md`: "Try map and return" and "## Input" as built; `paths` in `EditorContext`; closing the
     editor after a save reads the map lists again (`Transition::closeEditor(mapsSaved)`, `FlowActions::reloadMaps`).
     Remove the S2b notes under "## Slices", which are done.
   - `tools/README.md` or `README.md`, if either says the editor cannot save.
   - `CHANGELOG.md` under `[Unreleased]`: saving and trying the map; line 11 still says "The changes are not saved yet."
   - Move "For later slices" below to the notes under "## Slices" (F8's to `map-format.md`), then delete this file.

## Seen, not fixed

- A test match of a map on which the player owns nothing shows the whole map explored but dimmed, as ground no unit
  sees. The trees are visible.
- `content::writeKrMap` writes the layer file and then the `.krmap`, each atomically: a failure between the two on a
  save in place leaves a pair whose hash does not match, so the earlier save no longer opens. `kr_map.cpp` was out of
  this slice's scope.
- A natural end of a test match was staged by finishing the match as won; the results screen itself was not shown.

## As built

- `mapdoc/map_file.hpp`: save in place (only a `.krmap`), save as a new map in `Maps` (name refused when `Maps` or
  `MapsMP` has it), test copy in `<folder of settings.json>/EditorTry/<name>/`.
- A saved Remake map gets locations, default human, fight mode and the `.txt` flags. It loses the title, description
  and author (and their translations), mission text files and `.script`, and scripted events (noted in the name
  entry before saving; the test match also runs without them).
- New maps have `playableAsSp`. With nothing owned no goals arise, so the test match does not end.
- Close asks only with unsaved changes (Discard changes / Cancel).
- `EditorDocument::unsaved()` compares a per-step state id (`Edit::state`).

## For later slices

- C1: `ed/name_entry.hpp` is the dialog for Save as (`open`, `refuse`, result with or without a name). Open and New
  need the unsaved question of `EditorMenuPage` (today only Close asks it). Closing the window with unsaved changes
  does not ask yet.
- F8: `completeRemakeMap` in `mapdoc/src/map_file.cpp` is where texts and the rest of a faithful copy go.
- B3: `completeRemakeMap` fills `meta.locations`; `tryPlayer` reads `human` and `defaultHuman`. A new map has no
  locations until the Players page makes them, and nothing may be owned by a player without one.
