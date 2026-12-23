# Editor Generator page: handover

State: the page is implemented and committed on `feat/editor-generator-page`; release build of `kam_reimagined` is
warning-free, `tools/check.ps1 -Filter "^game\."` passes 325 of 325 (the column layout test included).

Code: `src/game/src/editor/generator_view.{hpp,cpp}` (settings, worker thread, confirmation, result), hosted by
`TerrainPage` as the fourth sub-tab; input is blocked while generating in `SideColumn::handle` and
`EditorScreen::frame`. Icon: GUI sprite 672 (green circular arrow). Own texts 10450-10473.
`--editor-show tab=generator` opens the page. `generator.json` was already in the data list of
`src/app/CMakeLists.txt`, and the package installs the whole `data/`.

## Open

1. **No click has been seen to work in the running game.** Generate, confirm, undo, redo are unverified. Messages
   posted to the window (mouse move and buttons, with WM_SETFOCUS) did not register, most likely because the UI
   drops presses of an unfocused window; this was not proven. A click that does nothing for a person would be a bug
   in `GeneratorView::handle` or its call in `TerrainPage::handle`.
2. To check: generate, undo, redo on an equal and another map size (picture, minimap, camera); texts in English (only
   the Polish idle page was seen: nothing cut); status and question texts (at most 100 px high); the map check row
   "Postaw spichlerz i ludzi"; start markers on the minimap; save and load of a generated map.
3. Screenshots (3-5) of the page and generated maps are still to be made.
4. A frame can be saved from the running game at will with a temporary hook in `Shell::run` (set the present handler
   to `render::writeScreenshot` when a request file exists); `PrintWindow` gives a white picture. Driver script:
   `C:\Users\TheBlok\AppData\Local\Temp\claude\s\059116372080\scratchpad\drive.ps1`. The release exe in the slot still
   holds that hook (the source does not); rebuild before using the exe.
