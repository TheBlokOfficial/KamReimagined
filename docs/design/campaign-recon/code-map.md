# Campaign code map

Code-map for slices K1-K4. Paths relative to the repo root; line numbers from the tree at ff16cc3. Not verified by
building anything.

## Shared facts

**Install paths.** `src/app/src/main.cpp:17-21` sets `mapsDir = installDir/"Maps"`, `savesDir = installDir/"Saves"`,
`settingsPath = installDir/"settings.json"` from `platform::installDir()` (`src/platform/include/kr/platform/install_dir.hpp`,
exe directory). Defaults in `src/game/include/kr/game/application.hpp:77-81` (`ApplicationOptions`). The Remake directory
is `resolveKamDir(options)` (`src/game/src/startup_assets.cpp:119`: `--kam-dir`, else env `KR_KAM_REMAKE_DIR`). Maps
come from `mapsDir`, not kamDir; decide which root `Campaigns/` lives under (inferred: add `campaignsDir` next to
`mapsDir`, same pattern).

**Module rules** (`src/*/CMakeLists.txt` DEPS): data(core), content(core data sim), menu(core platform data render ui
content), game(all), audio(core only). Parsers of file formats are in `data` (libx, rxx, settings); install scanning
plus assembly in `content` (`MapCatalog`).

## K1 headless campaign data

**Place.** Pure parsers (`info.cmp` bytes to struct, unlock rules, progress file read/write) in `src/data`
(`campaign_info.hpp`, `campaign_progress.hpp`), like `libx_file.hpp` / `settings.hpp`. Install scan (`Campaigns/<name>/`,
resolving libx ids through a language chain) in `src/content` as `CampaignCatalog`, modelled on `MapCatalog::scan`
(`src/content/include/kr/content/map_catalog.hpp:47`, takes `mapsDir` + `languageChain`, sorted, missing dir = empty).

**Reuse.** `data::parseLibx` / `readLibx` (`src/data/include/kr/data/libx_file.hpp:36,52`; `TextLibrary::find(id)`
returns nullptr when absent, so a language chain falls through) and `readLocales`. Language chain from
`m_ui->languageChain()` (`src/game/src/shell.cpp:438`).

**Progress file.** One per campaign in `savesDir` (e.g. `Saves/campaign_<name>.json`). Writing pattern: `writeNamedSave`
/ `writeAutosave` (`src/game/src/autosave.cpp:31-50`, `create_directories`, temp-file then rename); settings JSON
read/write `data::readSettings/writeSettings` (`src/data/include/kr/data/settings.hpp`; `src/game/src/shell.cpp:185`).

**Switch `--unlock-campaigns`.** Add in `src/game/src/command_line.cpp` before the `unknown argument` fallthrough (line
229), same shape as `--dynamic-fog` (line 201), plus a bool in `ApplicationOptions`. Existing command-line tests:
grep `parseCommandLine` in `tests/`.

**Tests.** `tests/data/libx_reader_test.cpp` and `tests/content/map_catalog_test.cpp` (registered at
`tests/CMakeLists.txt:65` and `:216`) are the templates; real-data variants exist (`tests/data/libx_kam_remake_test.cpp`,
`rxx_kam_remake_test.cpp`, opt-in). No campaign scenario vocabulary needed for K1.

**Risks.** info.cmp layout is only in the research docs; no existing binary-parser to copy beyond rxx. Progress path
must not collide with `SaveCatalog::scan` of `Saves/` (`src/menu/src/save_catalog.cpp`; it lists `*.krsave`, so a
different extension is safe: inferred, not checked).

## K2 Campaigns list screen

**Touch.**
- `src/menu/src/single_player_page.cpp:17-22`: the table row `{227, 100, false}` becomes `true`; add
  `m_campaigns` button (as `m_play`, lines 37-43) and `SinglePlayerAction::Campaigns` in
  `src/menu/include/kr/menu/single_player_page.hpp:10`.
- New `src/menu/{include/kr/menu,src}/campaigns_page.{hpp,cpp}` modelled on `single_map_page` (header
  `src/menu/include/kr/menu/single_map_page.hpp`).
- `src/menu/include/kr/menu/menu.hpp:85-94` `enum class Page` (add `Campaigns`, `CampaignMap`), `m_pages{...}`
  initializer in `src/menu/src/menu.cpp:27-28` (one `addFramedPage` per page), member + constructor argument
  (`CampaignCatalog`, progress), `Menu::show` (menu.cpp:46), `Menu::update` switch (menu.cpp:84-188; copy the
  `SingleMap` case 136-158: Escape goes back, action switch).
- `src/game/src/shell.cpp:436-442` `openMenu()` builds the menu: pass the scanned catalogue and progress.

**Widgets** (`src/ui/include/kr/ui/widgets.hpp:287-363`): `addColumnList` (scrolling list with scroll bar, sort,
used by the map list), `addLabel(... FontId, parent, TextAlign)` with `Control::wrap` (line 144) for wrapped text,
`addImage`, `addMenuButton`, `addRadioGroup`, `addDropdown`, `addCheckbox`, `addPanel/Bevel/Frame`. Fonts
`FontId {Outline, Grey, Metal, Game, Mini, Antiqua}` (line 43). No dedicated Memo widget: a wrapped Label is the
nearest; a long briefing needing scroll would need a new widget or a ColumnList of lines (inferred).

**Texts.** `data::LocalizedTexts::text(id)` (captions by TX id), campaign names from the campaign's own libx.

**Risks.** `Page` array size is fixed by the initializer list; keep it in sync. `Menu::onMatchEnded()` currently
always shows SinglePlayer (menu.hpp:82).

## K3 Campaign map screen

**Background and sprites.** The UI atlas is a fixed packing of `GUI.rxx` + Houses_a flag frames + `GUIMain.rxx`
(`src/game/src/game_ui.cpp:60-66,147,183`; `render::UiRenderer::create(gui, houses, guiMain)`;
`ui::UiAssets::atlas`, `spriteSizesOf` in `src/ui/include/kr/ui/widgets.hpp:71`). Loading is the same everywhere:
`data::readRxx(path, RxxLayout::Standard)` (`startup_assets.cpp:23` etc.; sprites are `RxxSprite` with RGBA, pivot,
team mask). A campaign `images.rxx` is not in the atlas: Easy path is a fourth span passed to `UiRenderer::create`
and `UiAtlasMap` (`src/render/include/kr/render/ui_atlas.hpp`) plus `UiTree::campaignSprite(n)`, mirroring
`guiMain(n)` (`widgets.hpp:300`). Size limit: atlas "fails when the pages exceed" a limit (ui_renderer.hpp:32), and
campaign map backgrounds are large; check before planning. Per-campaign atlas rebuild on entering the map screen
would need a renderer API change (not present).

**Flags, path dots, parchment.** `addImage` / `addImageStack` at pixel boxes; flag sprites from images.rxx.

**Mp3 voice.** `audio::Audio::playMusic(path)` / `stopMusic` (`src/audio/include/kr/audio/audio.hpp:47-48`) streams
.mp2/.mp3 and replaces the playing track; it is the music channel (a one-off briefing voice clip would cut the
playlist; resume via `startPlaylist`). `audio` depends on `core` only, so `menu` cannot call it: the shell
(`game`) must own playback and the menu report a request (as `ClickSound` via `takeClickSound`, menu.hpp:58).

**Start Mission.** See K4 section for the request path; the briefing page returns a `StartMission` request.

## K4 Results, Continue, unlock, save

**Mission start.** `SingleMapPage` fills `MenuRequest.match` (`src/menu/src/menu.cpp:142-151`:
`mapPath`, `fightMode`, `hand`, `color`, `dynamicFog`), type `content::MatchRequest`
(`src/content/include/kr/content/match_request.hpp:16`; `hand` none = first human hand, per `.dat`). Shell:
`menuFrame` (shell.cpp:408) stores `m_menuRequest`, returns `Transition::startMission()`; `runLoop` (shell.cpp:331)
shows the loading page and builds in `startMatch` (shell.cpp:515). Campaign start reuses this with the mission's .dat
path; `.dat` is read as `<name>.dat` next to `<name>.map` (map_catalog.hpp:29).

**Results screen.** `MatchScreen` (`src/game/src/match_screen.cpp:127 openResults`, 240-258): Back sets `m_ended =
MatchResult::{Won,Lost,Quit}` (line 251); `Transition::endMatch(result)` (match_screen.cpp:123; `transition.hpp:14-34`
already carries `MatchResult`). The results panel is `src/game/src/panel_ui.cpp:136-152` (`ResultsChoice::{Restart,
Back}`). There is no "Continue" label distinct from Back yet (inferred; verify TX in campaign-ui.md).

**Hook.** `Shell::runLoop` case `Transition::Kind::EndMatch` (shell.cpp:340) calls `endMatch()` and drops
`transition.result`. Insert: if the match was a campaign mission (new field on the shell, set when the request came
from the campaign page) and `result == Won`, write progress (unlock next), then `m_menu->onMatchEnded()` becomes
`m_menu->showCampaignMap(campaign)` instead of SinglePlayer (`Shell::endMatch` shell.cpp:510, `Menu::onMatchEnded`
menu.hpp:82). Restart path (`Transition::Kind::Restart`, shell.cpp:343) must keep the campaign context.

**Risks.** `fromMenu` matches are the only ones saved (shell.cpp:522); campaign matches should count as menu matches
for save/load, but loading a mid-mission save then winning has no campaign context (save header would need the
campaign id and mission index; touches save format and fingerprint).

## Settings and command line

Settings: `data::Settings` / `MenuMemory` (`src/data/include/kr/data/settings.hpp:74-87`), written by
`Shell::saveSettings` (shell.cpp:185) when options close and before each match. Last-selected campaign could go in
`MenuMemory` (changes settings JSON schema; version/migration unchecked). Command line: `parseCommandLine`
(`src/game/src/command_line.cpp:121`), hand-rolled `if (arg == ...)` chain; options struct in `application.hpp`.

## Attention

- Whether `Campaigns/` is read from `installDir()` (like `Maps/`) or the `--kam-dir`: not decided in code.
- `audio` has no one-shot streamed voice channel; playMusic interrupts the playlist.
- UI atlas is static (GUI + Houses flags + GUIMain); images.rxx needs a renderer-side extension.
