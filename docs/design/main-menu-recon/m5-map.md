pinned to commit 96dac0c

# M5 code map: MapCatalog, map copy at configure time, Single Map page

## 1. Our code

**How `--map` loads** (`src/game/src/command_line.cpp:166-176`, `application.hpp:38-41,91-95`): `--map <file.map | dir>`; `resolveMapPath` returns a file as given, for a directory `<dir>/<dirname>.map`, else the only `*.map`. Result goes to `ApplicationOptions::mapPath`, then `commandLineRequest` (`shell.cpp:72`) fills `MatchRequest.mapPath`.

**MatchRequest** (`src/content/include/kr/content/match_request.hpp:14-25`):

```
15  std::filesystem::path mapPath; // a .map file with its mission; empty = a generated world
22  std::uint64_t seed = 0;        // the menu leaves it 0 for the shell to fill
24  std::optional<std::uint8_t> hand;
```

**assembleMatch** (`src/content/src/match_assembly.cpp:55-62,88`): non-empty `mapPath` goes to `loadMapFile(request.mapPath, importData.transitions, &rules, missionNote)`; failure returns `.error = "cannot load map '<path>': <err>"`; `mapName = request.mapPath.stem().string()`.

**Files read** (`src/content/src/original_map.cpp:206-228`): `data::readMap(mapPath)` (the `.map`), then `<same stem>.dat` via `replace_extension(".dat")`. A missing `.dat` is a note (map starts without mission); an unreadable one also. No `.libx`, `.txt`, `.script` is read anywhere in map loading. A `.script` is never read, so script maps load as plain terrain plus `.dat` commands.

**`.libx` parser** (`src/data/include/kr/data/libx_file.hpp:36,45-52`): `TextLibrary parseLibx(std::string_view)`, `LibxReadResult readLibx(const std::filesystem::path&)`; lines `<id>:<text>`, `TextLibrary::find(id)` returns `const std::string*` or nullptr when absent. `\n` becomes a newline, `|` is left alone. Currently used only for `text.<code>.libx` (`localized_texts.cpp:96-97`). No `.txt` (keyword) parser exists: grep of `src/` for `SmallDesc|BigDesc` finds nothing (not checked beyond `src/`).

**Libx sample** (`D:\Gry\KaM Remake Beta r16397\Maps\A Farmers Wish\A Farmers Wish.eng.libx:1`): `1:The small farmer village has been threatened. ...` (id 1 = the big description). Its `.txt` (`Maps\Another Day in Hell\Another Day in Hell.txt:1-5`): `SmallDesc` + next line literal `A mission by Hellracer`, `BigDescLIBX` + next line `1`. Keyword line, value line, blank line.

**Where the exe directory is known**: only in `src/app/src/main.cpp:14-18,30-32`: `dataDirNextTo(argv[0])` gives `<exe dir>/data`, stored in `ApplicationOptions::dataDir` (`application.hpp:68`, default `"data"`). There is no `mapsDir`; M5 needs a new option set the same way in `main.cpp` (`absolute.parent_path() / "Maps"`). ADR-0024 says `platform` provides the exe directory (`0024-main-menu.md:41`), but `platform` has no such function today (grep `exeDir|executableDirectory` in `src`: none).

**Build copy mechanism** (`src/app/CMakeLists.txt:5-22`): a hard-coded list of data files, each an `add_custom_command(OUTPUT ... copy_if_different ...)`, collected in the target `kam_reimagined_data ALL`, output `${CMAKE_CURRENT_BINARY_DIR}/data/<file>` (the exe's directory):

```
8   foreach (data_file IN ITEMS terrain/terrain_kinds.json ... wares/market_ratios.json)
11      set(data_source "${PROJECT_SOURCE_DIR}/assets_src/${data_file}")
12      set(data_output "${CMAKE_CURRENT_BINARY_DIR}/data/${data_file}")
14      add_custom_command(OUTPUT "${data_output}" COMMAND ${CMAKE_COMMAND} -E make_directory ...
16              COMMAND ${CMAKE_COMMAND} -E copy_if_different "${data_source}" "${data_output}" DEPENDS "${data_source}"
21  add_custom_target(kam_reimagined_data ALL DEPENDS ${KR_GAME_DATA_OUTPUTS})
```

The exe output dir is `${CMAKE_CURRENT_BINARY_DIR}` of `src/app` (there is no `RUNTIME_OUTPUT_DIRECTORY`; `kr_copy_mingw_runtime` in `cmake/KrRuntime.cmake:25` also uses it). CMake never reads a JSON list today: the data JSONs are listed by hand in CMake and read at runtime by the game. `assets_src/` holds 17 json files in `terrain/ objects/ houses/ units/ wares/ players/ scenarios/`; no `maps.json`. CMake does not know the Remake directory: `KR_KAM_REMAKE_DIR` is read only at runtime (`src/game/src/startup_assets.cpp:108-112`) and by tests (`tests/content/match_assembly_test.cpp:22`); `--kam-dir` (`command_line.cpp:194`). The importer `tools/asset_import` of ADR-0003 does not exist yet (`0003-asset-pipeline.md:40`, item 7). Configure-time JSON reading: CMake >= 3.19 `string(JSON ...)` is available (project needs >= 3.28), no new dependency.

**Which maps work with `--map`** (verified: only what tests and docs show). The only map exercised by tests or README is a campaign map: `Campaigns\The Shattered Kingdom\TSK04\TSK04.map` (`tests/content/match_assembly_test.cpp:22-23,74`; `mission_determinism_test.cpp:51`; README.md:59 names TSK01 style path). `tests/content/mission_units_test.cpp:525,612` and `mission_houses_test.cpp:446` walk all `Campaigns` maps through readers (not a full start). No document or test names a `Maps\` map as working: not verified by running (I could not run the game). Candidates, chosen by file listing only (`.dat` + `.map` + `.txt`, no `.script`, so nothing depends on Remake scripts, `0024-main-menu.md:43`; `Maps\` globs):

- `D:\Gry\KaM Remake Beta r16397\Maps\A Farmers Wish\` (`A Farmers Wish.dat/.map/.txt`, 13 `.libx`, `.dat:2-3` `!SET_MAX_PLAYER 6`, `!SET_HUMAN_PLAYER 0`)
- `...\Maps\Another Day in Hell\` (`.dat/.map/.txt`, 12 `.libx`)
- `...\Maps\Intermediary\` (`.dat/.map/.txt`, no `.libx`)

All three also hold a Remake `.mi` cache file (do not copy). The implementer must run each with `--map` before the list is fixed (not verified here). Remake's own `Maps\` has ~46 folders (`asset-inventory.md:21`), most with `.script`.

## 2. Menu side

**Page enum** (`src/menu/include/kr/menu/menu.hpp:44`): `enum class Page : std::uint8_t { Main, SinglePlayer, Loading, Error, Count };` One framed page panel per value, built in the init list (`src/menu/src/menu.cpp:24-26`):

```
24  m_pages{addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree), addFramedPage(m_tree)},
25  m_main(m_tree, m_pages[0], texts), m_single(m_tree, m_pages[1], texts),
26  m_error(m_tree, m_pages[static_cast<std::size_t>(Page::Error)], texts) {
```

The page-panel array is a literal of four `addFramedPage` calls (`menu.cpp:24`), so adding `Page::SingleMap` means a fifth. `Menu` constructor is `Menu(ui::UiAssets, const data::LocalizedTexts&)` (`menu.hpp:24`), created at `src/game/src/shell.cpp:177`: `m_menu.emplace(m_ui->assets(), m_ui->texts());`. A catalogue or a maps path has to arrive as a new constructor argument (or a setter) from `shell.cpp`.

**Play Single Map wiring today** (`menu.cpp:76-91`):

```
76  case Page::SinglePlayer:
77      if (input.wasPressed(platform::Key::Escape)) { show(Page::Main); break; }
81      switch (m_single.update(update)) {
82      case SinglePlayerAction::PlaySingleMap:
83          // Today's default match: a generated world of the MatchRequest defaults.
84          return {.kind = MenuRequest::Kind::StartMission, .match = {}};
85      case SinglePlayerAction::Back: show(Page::Main); break;
```

`MenuRequest` is `{Kind {None, StartMission, Quit}; content::MatchRequest match;}` (`main_page.hpp:14-19`); the shell stores `request.match` in `m_menuRequest` (`shell.cpp:158-160`) and `startMatch` uses it (`shell.cpp:205`). The map page returns `StartMission` with `match.mapPath` set.

**Page class pattern** (`single_player_page.hpp/.cpp`, `error_page.*`): ctor `(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts)` builds controls as children of `page` (`addPageDecor(tree, page)` first, `single_player_page.cpp:32`), saves the ids it needs, `update(const ui::UiUpdate&) const` walks `update.clicks` with `click.control == m_x` and `click.button == Left` (`single_player_page.cpp:45-58`), returns a `...Action` enum. Back text is TX 232, Start TX 231 (from `menu-single-map.md:47`; Back at `single_player_page.cpp:22`). Buttons are `tree.addMenuButton({x, y, w, h}, texts.text(id), page)` (`single_player_page.cpp:34`); button column `x=337, top=340, w=350, h=30` (`:23-26`). `menu.cpp` is 104 lines; module `menu` sources list is `src/menu/CMakeLists.txt:4-7` (already depends on `content`).

**List-like widget in `ui`**: none. `UiTree` has `addPanel/addImage/addButton/addMenuButton/addLabel/addImageStack` (`widgets.hpp:195-208`); `Control::down` ("Button: drawn pressed, as a selected mode button stays", `widgets.hpp:103`) gives a selected look, so a plain list can be one `addMenuButton` per map with `down = true` on the selected one. Panel-draw widgets for lists exist only inside house panels (private structs). M6 brings the column list.

## 3. Remake behaviour for the single map page (all Observable, from `docs/research/kam-remake/menu-single-map.md`, r16397, nothing after r16397 touches it, `:3`)

- **Name** = folder name, no title field in any file (`:95`, `KM_Maps.pas:363-365`). `.libx` is used only for description: `.txt` `SmallDescLIBX`/`BigDescLIBX <id>` resolved from `<name>.<locale>.libx`, or literal `SmallDesc`/`BigDesc` text (`:94`).
- **Listed when** `<name>/<name>.dat` and `<name>.map` both exist (`:78`); no other file needed. A failing map is skipped (`:81`). Remake scans `Maps`, `MapsMP`, `MapsDL` (`:77`); we scan only `Maps/` (owner decision).
- **Order**: default = by name, A-Z (`:63`, `KM_GUIMenuSingleMap.pas:806-834`; `KM_Maps.pas:1630-1664`). Case rule of the compare not checked.
- **Start**: enabled only with a selected valid row; nothing selected, Start disabled, description empty (`:56,:66`). Double-click or Enter on a row = Start (`:58-59`). Not remembered here: sort, difficulty, etc.; the selected map CRC is remembered across visits (`:64`), M5 need not.
- **Back** and Esc go to the single player page (`:61-62`). Our Esc already does this on the single player page (`menu.cpp:77`); the same applies here.
- **Page layout** (title list on the right, description left, Back/Start bottom-left at `(40, H-74)`, 30 high, T232 "Back to Menu", T231 "Start Map", `:47`). M5 needs only a name list, Start, Back.
- Description text, size, mode, location count, minimap, goals: out of M5 (M6+ column list and later).

## 4. Design findings

**Facts that change the roadmap wording.** (a) The map name is the folder name, not a libx text; libx gives only the descriptions, and only through a `.txt` that has `...LIBX <id>`. A plain name list therefore needs no `.libx` and no `.txt` parser. (b) The game has no CMake-known Remake path: the configure step needs a new cache variable (`KR_KAM_REMAKE_DIR` env is the existing convention; `--kam-dir` is runtime only). (c) ADR-0024 wants `platform` to give the exe directory, but it exists only as `main.cpp:14-18`.

**Proposed slices** (production lines):

- **M5a, catalogue and copy** (~140): `src/content/include/kr/content/map_catalog.hpp` (~35: `struct MapEntry {std::string name; std::filesystem::path mapPath;}`; `class MapCatalog { static MapCatalog scan(const std::filesystem::path& mapsDir); const std::vector<MapEntry>& maps() const; }`, sorted by name, entries need `<n>/<n>.dat` + `<n>.map`, skipping bad folders), `src/content/src/map_catalog.cpp` (~55), `assets_src/maps.json` (~10: `{"maps": ["A Farmers Wish", ...]}` with `Maps/<name>/<name>.{dat,map,txt}` and `<name>.*.libx` copied), `src/app/CMakeLists.txt` and/or `cmake/KrMaps.cmake` (~40: `file(READ maps.json)`, `string(JSON ...)`, `file(COPY ... DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/Maps/<name>)` at configure time, a warning and no failure when the install is missing), `src/app/src/main.cpp` and `application.hpp` (~6: `mapsDir`). Test `tests/content/map_catalog_test.cpp` on a temp directory (not production lines).
- **M5b, page and wiring** (~160): `src/menu/include/kr/menu/single_map_page.hpp` (~30), `src/menu/src/single_map_page.cpp` (~90: one `addMenuButton` row per map in a column, `down` for the selection, Start/Back buttons with Start `enabled` only with a selection, double-click on a row starts), `menu.hpp/.cpp` (~35: `Page::SingleMap`, fifth page panel, `PlaySingleMap` goes to it, Start returns `StartMission` with `mapPath`, `Menu` takes a `const content::MapCatalog&` or a maps dir), `src/game/src/shell.cpp` (~8: scans `m_options.mapsDir`, passes it to `Menu`), `src/menu/CMakeLists.txt` (1).

**Open decisions with a recommendation.**

1. Name list source: folder name (Remake) and no `.libx` in M5; descriptions arrive with M6/M7. Recommend this; `.libx` stays in the catalogue contract for later, as ADR-0024 states.
2. Candidate maps: A Farmers Wish, Another Day in Hell, Intermediary, as listed in section 1, but not verified to start. The M5a implementer runs each with `--map` first and drops any that fail.
3. Copy location: ADR-0003 wants this in the importer step; the importer does not exist. Recommend a small CMake file with `string(JSON ...)` at configure time (as the roadmap row says). Copy `.dat`, `.map`, `.txt`, `*.libx` only (not `.mi`, `.script`, `.pdf`, mp3).
4. Cache variable for the Remake path at configure: recommend `KR_KAM_REMAKE_DIR` (env as default, as in the contract), missing means a CMake `message(WARNING)` and an empty `Maps/`.
5. Missing or empty `Maps/`: recommend the list shows no rows and Start stays disabled (behaviour of Remake with nothing selected); no error page.
6. Start with a selection only: Remake disables Start with no selection; our `addMenuButton` has `enabled` (`single_player_page.cpp:36`), reuse it. The Start-on-double-click and keyboard handling of Remake are left to M6.
7. Where the catalogue is built: scan once in the shell at menu creation (synchronous, ADR-0024 `:48`), pass to `Menu`; the menu keeps no `sim` include (ADR boundary).
8. Minor defect seen: `src/menu/include/kr/menu/menu.hpp:34` has a stray tab inside a comment (`"with 	ext"`, should read "with text"); fix in M5b.
