pinned to commit 69586cd

# M9 code map: settings file, `Saves/`, window size, menu memory, no write under `--frames`/`--scenario`

Tags: **O** Observable, **I** Internal. Remake refs in `D:\Projekty\kam_remake_ref` (**R**), read only.

## 1. What is decided, and the Remake gaps

| Topic | Already decided | Src |
|---|---|---|
| File, format, location | `data::Settings` plain struct, yyjson reader and writer, `<install dir>/settings.json`; `platform` gives the exe dir; `Saves/` next to the exe | ADR-0024:40-41,80-82; main-menu.md:146-148 |
| Defaults and errors | missing key = default, bad value clamped, malformed file renamed `settings.json.bad`, logged, defaults used | ADR-0024:81-82; main-menu.md:147-149 |
| Sections | display (window size and position, mode, VSync), input, language, audio, gameplay, menu memory (map radio, map per radio, last save) | main-menu.md:149-152 |
| Window position | stored position checked against current monitors, as Remake does | main-menu.md:152 |
| When written | Options page: on Back and at exit; no write under `--frames` / `--scenario` | main-menu.md:47-48,143-144,174; ADR-0024:73 |
| Display | windowed or borderless fullscreen, VSync, remembered size; no resolution/refresh rows (#52, accepted); #51 is the label only, not M9 | deviations.md:336-350 |
| M9 scope row | `data/settings*`, `platform/install_dir*`, `game/shell*`, ~250 lines | main-menu.md:214 |

Not decided: chosen colour index memory (not in the section list), window state (maximised), Saves/ creation time, `Saves/` dir use before M13 (nothing writes there yet).

**Remake gaps** (settings are XML, not JSON; our format is decided)

| Tag | Finding | Src |
|---|---|---|
| O | Window params stored: Left, Top, Width, Height, State (normal/max/min; minimised restored as normal on load), Position, FixedPosition; `FullScreen` boolean in the Gfx node. Default size `max(1024x768, screen size)` | R src/settings/KM_MainSettings.pas:98,111-128,149,158-164 |
| O | Single Map page memory: **one map CRC per radio** (Scenario, Mission, Tactic, Special: `ScenarioMapCRC` ... `SpecialMapCRC`) in the `MenuSP` node; written to the settings object whenever a map is selected, read back when the page opens (fLastMapCRC by radio) | R KM_GameSettings.pas:131-134,533-536,723-726; R src/gui/pages_menu/KM_GUIMenuSingleMap.pas:445-451,572-576 |
| O | Radio index is also remembered: `MenuMapSPType` set from `Radio_MapType.ItemIndex` in the change handler (line 145); the page builder starts at 0 (181) and the stored value is applied on show | KM_GUIMenuSingleMap.pas:145,181 |
| O | Map identity is the map+dat CRC, not the name. Ours is the folder name (ADR-0024:49), so memory is a name per radio | KM_GUIMenuSingleMap.pas:445; ADR-0024:49 |
| O | No chosen flag colour for the single map page was found in `KM_GameSettings.pas` (only the in-game players-colour mode self/ally/enemy). Colour memory here is our own addition, kept across maps in the page only (`m_lastColor`) | KM_GameSettings.pas:76-79,454-461; single_map_page.hpp:77 |
| O | Save timing: the whole file (Main, Game, Keys) is written by `TKMGameAppSettings.SaveToFile`, which runs when the settings object is freed at exit (`FreeThenNil(gGameAppSettings)`); also explicit `SaveFavouriteMaps`. There is no per-change write for the menu memory. `SKIP_SETTINGS_SAVE` is a debug switch that disables all writes | R KM_Main.pas:303,423-424; KM_GameAppSettings.pas:100-126 |
| I | Window params are read back from the form at exit, so the saved size follows the last use | R KM_MainSettings.pas:134-164 |

Result: Remake writes at exit (plus Options-related explicit writes), so "on Back and at exit" in main-menu.md matches. Carry now: size, mode, per-radio map selection, radio index. Colour index: owner decision (D3).

## 2. Our code

| Need | Today | Src |
|---|---|---|
| Install dir | only `main` derives it: `dataDirNextTo(argv[0])` = `<exe dir>/data`; `mapsDir = dataDir.parent_path()/"Maps"`; both fall back to relative `data`/`Maps` when `argc == 0`. No `platform` function exists | src/app/src/main.cpp:14-18,30-33; application.hpp:65-71 |
| Options | `ApplicationOptions`: `maxFrames`, `scenarioPath`, `mapPath`, `mapSeed/Size`, `startMatch` (set by `--map`, `--scenario`, `--map-seed`, `--map-size`), `dataDir`, `mapsDir`, `language = "pol"` (default is still Polish; `--lang`) | application.hpp:25-72; command_line.cpp:128,180 |
| Run flow | `runApplication` builds the window at fixed `1024x768` and sets that as minimum size; passes `std::move(window)` to `Shell` | game/src/application.cpp:23-24,58-64,92 |
| Window API | `Window::create(width, height, title)` (`glfwCreateWindow`, no monitor); `framebufferSize()`, `setMinimumSize`, no window size getter, no position, no fullscreen/mode, no VSync call found | platform/window.hpp:43,58,62; window.cpp:353 |
| Shell loop | `Shell::run()`: `--frames` stops via `maxFrames` (return 0 at shell.cpp:148); `Quit` returns 0 at 116; the loop's other exits are `shouldClose` and error returns. One place to save at exit, but three return paths | game/src/shell.cpp:104-153 |
| Menu build | `Shell::openMenu()` emplaces `menu::Menu(assets, texts, MapCatalog::scan(mapsDir,...), importData)`; `Menu` builds pages once, `onMatchEnded()` returns to the single player page | shell.cpp:178-182; menu.hpp:27-28,45 |
| Single Map state | radio `m_radio` (`tree.radioSelected/setRadioSelected`, ui/widgets.hpp:287-291); selection `m_selected` = catalogue index; `m_entries` (`content::MapEntry`, has `mapPath`); colour `m_lastColor` (row), `m_chosenColor`. A radio change clears the selection (single_map_page.cpp:358-368). Selection changes at 352-356 | single_map_page.hpp:65-81; .cpp:350-384 |
| JSON | `data::parseJson`, `readJsonFile`, `readTextFile`, `JsonValue::find/asInt64/asBool/asString` (yyjson behind `kr/data/json.hpp`, ADR-0005). Reader only: `yyjson_read_opts` is the single use; the library is compiled from `yyjson.c` with the writer, but no wrapper exists | data/json.hpp:61-82,141-148; json.cpp:252-263; cmake/Dependencies.cmake:39-50 |
| Field helpers | `json_fields.hpp` (reading typed fields with positioned errors; not inspected further) | data/include/kr/data/json_fields.hpp |

**Module constraints** (overview.md:45-53): `platform` depends on `core` only, so `platform::installDir()` (exe dir via the OS) is allowed and cannot know `data`. `data` depends on `core` only: `data::Settings` is a plain struct and may use `std::filesystem`; it must not call `platform`; the path comes from `game` (the shell). `menu` may depend on `data` and `platform`, not on `game`, so menu memory travels as a `data::MenuMemory` value passed into `Menu` and read back out; `menu` never opens files. `game` links all of them and is the only writer caller.

## 3. Design findings

- **Writer**: no JSON writer in `kr/data/json.hpp`. Either add a small `JsonWriter` over `yyjson_mut_*` (adds a `.cpp` use of the same library; no new dependency) or format the fixed-schema file by hand (about 40 lines, no escaping risk for numbers, bools and map folder names need escaping). Recommend the yyjson mutable writer, ~60 lines, behind `json.hpp`. Write via temp file and rename so a crash never leaves a half file (hidden mechanism but standard for settings; flag as recommended).
- **Silent runs**: the guard is `options.startMatch`-independent: `maxFrames || !scenarioPath.empty()`. Put it in one `ApplicationOptions` predicate `persistSettings()`; reading still happens (settings affect window size), only writing is skipped. `--map` alone saves (it opens a match, then the menu).
- **Window size at start**: `runApplication` creates the window before the shell exists, so settings must be loaded in `runApplication` before `Window::create`. Clamp to the 1024x768 minimum and to the monitor (position check is M10 / later display slice). Needs `Window::size()` (window coordinates, not framebuffer) to save the size, read at exit; do not save while maximised or fullscreen.
- **Install dir**: `main` already holds the logic; move it to `platform::installDir()` (Windows: `GetModuleFileNameW`; avoids `argv[0]` being relative or a name found by PATH). `dataDir`, `mapsDir`, `settingsPath`, `savesDir` derive from it in `main`. `Saves/` is created lazily by the first save (M13), not at start; M9 only defines the path, creating an empty folder on a portable install is clutter. Decision D2.
- **Memory shape**: `data::MenuMemory { int mapRadio; std::array<std::string,4> mapByRadio (folder name); int colorIndex; }`. The page applies it after constructing: set radio, select the stored name in `m_entries` if present, which needs a "select by key" and scroll-into-view helper (exists: `scrollIntoView` at single_map_page.cpp:340) and also runs `showLocations/showSelection`. A missing map (folder deleted) = no selection, silently. Remake clears selection on radio change (O above), so on a radio change the page restores that radio's remembered map instead of nothing; this changes observable behaviour in a small way (Remake restores via CRC on page open, selection per radio is also what it stores), so it is in line with Remake, not a deviation, though our current "nothing is remembered across a filter change" comment (single_map_page.cpp:360) must be reworked.
- **Save points**: "Back" on the Options page and exit (Quit transition, window close) are the only triggers; the menu memory is read from `Menu` at those points. Add one `Shell::saveSettings()` called at the Quit return, `shouldClose` loop end and when a match starts from the menu (the process can be killed during a match, and the menu memory is then lost otherwise). That last trigger is an addition to the Remake model; keep it, cheap.
- **Language**: `ApplicationOptions::language` defaults to `"pol"`; the settings language wins over the default, `--lang` over the settings. Not M9 beyond the field; only to avoid inventing the precedence later. Flag for the Options slice.

## 4. Slices

| # | Slice | Files | ~Lines | Visible result |
|---|---|---|---|---|
| 1 | `platform::installDir()`; `main` uses it for `dataDir`, `mapsDir`, plus `settingsPath`, `savesDir` in options | `platform/install_dir.hpp/.cpp`, `app/main.cpp`, `game/application.hpp` | ~60 | game starts from any working dir as before; a log line with the install dir under a debug flag is not needed |
| 2 | `data::Settings` (display size and mode, menu memory) + reader (missing/clamp/`.bad`) + JSON writer + round-trip test | `data/settings.hpp/.cpp`, `data/json.hpp/.cpp`, `tests/data/settings_test.cpp` | ~220 | none alone; test-visible. Merge with 3 if short |
| 3 | Window size remembered: load before `Window::create`, `Window::size()`, save at exit via `Shell::saveSettings`, silent under `--frames`/`--scenario` | `game/application.cpp`, `game/shell.cpp/.hpp`, `platform/window.hpp/.cpp` | ~120 | resize the window, quit, relaunch: same size; a `--frames` run leaves the file untouched. Thin end-to-end first |
| 4 | Menu memory: `MenuMemory` in/out of `Menu`; Single Map page restores radio and per-radio map (and colour per D3) | `menu/menu.hpp/.cpp`, `menu/single_map_page.hpp/.cpp`, `game/shell.cpp` | ~150 | pick Mission radio and a map, quit, relaunch: page opens on it |
| 5 | Silent-run guard predicate and a scenario/CLI test that `--frames 2` and `--scenario` write no file | `game/application.hpp`, `game/command_line.cpp`, `tests/game/` | ~60 | none (test) |

Slices 2+3 can swap: 3 first with a minimal reader for two keys is thinner but throws it away. Recommend 1, then 2+3 combined at ~300, then 4, with 5 folded into 3.

## 5. Open decisions for the owner

- **D1 write timing**: Options Back and exit (as decided), plus match start; recommend yes (no player-visible difference).
- **D2 `Saves/` creation**: create at first save (M13) vs at startup; recommend first save.
- **D3 colour memory across runs**: Remake does not persist it; we only keep it per run. Persisting is a small player-visible addition and needs a deviations.md entry (#53, Polish). Recommend persist (`colorIndex` as a row, reset to 0 if the palette shrinks), since the same player would otherwise repick it every launch.
- **D4 default window size when no settings**: current 1024x768 (main-menu.md:15); Remake uses the larger of 1024x768 and the screen. Recommend keep 1024x768.
- Not a deviation: file format JSON (already accepted in ADR), install-dir portability (#51/#52 cover label and display).
