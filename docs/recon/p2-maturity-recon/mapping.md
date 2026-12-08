# P2 mapping: player/developer maturity switch

Source of the slice: `docs/status.md:41` (P2), spec ADR-0033 `## Decision` item 4 (`docs/decisions/0033-releases-and-asset-provenance.md:42-50`).
Status of this note: complete for the code map, slice split and questions. Per-mission AI/event vocabulary is only partly
classified (section 7). Not verified: any in-game appearance (nothing was built or run).

## 0. OWNER DECISION (coordinator message, overrides sections 5, 8, 9, 10 below where they conflict)

- In player mode EVERY game entry is greyed: single missions, load game, campaigns, multiplayer, skirmish. Only the main-menu shell stays active: Settings (needed to switch mode) and Exit.
- NO "in progress" hint or tooltip: only the disabled look. So the hint-overlay helper and the new own text of section 5 are DROPPED.
- Maturity levels in a data file (section 7 stands). Per-mission maturity investigation dropped (section 8 is kept only as background, no further work, Q3 closed).
- DOC UPDATE NEEDED: ADR-0033 item 4 (`0033-releases-and-asset-provenance.md:45` "greyed out with an 'in progress' hint" and `:50` "Initially player mode offers single missions and settings; campaigns, multiplayer and skirmish are greyed out") no longer matches. Only a brief changes an ADR's status (contract `## Documents`), so the orchestrator must order the edit; also `docs/status.md:41` (P2 goal text), `CHANGELOG.md` when an area opens.
- Effect on the code map: the entry points to grey are (a) main page Single Player button (`main_page.cpp:19`, `enabled` today `true`) as the gate for everything behind it; (b) Multiplayer already `false` (`main_page.cpp:20`); (c) per-area buttons on the single player page (`single_player_page.cpp:19-21`: Campaigns, Play Single Map, Load) so that opening one area later needs only a data edit. Skirmish has no entry (Q1 below). Settings (`main_page.cpp:23`) and Exit (`:25`) stay `true`. Rule for (a): enabled when developer mode, or any of the areas behind it (singleMissions, loadGame, campaigns) is open.

## 1. Spec rows (ADR-0033 point 4, lines 42-50, verbatim)

```
4. **Maturity switch.** Two modes: player mode and developer mode.
   - Selected by the launch flag `--dev` and by an option in settings. The release package defaults to player mode, the
     developer build to developer mode.
   - Each area carries a maturity level. In player mode an unfinished area is greyed out with an "in progress" hint.
   - Purpose: a clear boundary during testing between what is finished and what is not. Opening an area to player mode
     is a deliberate step and is recorded in the changelog.
   - It serves internal testing until 1.0, not outside players.
   - It touches UI and menus only, never `sim` (determinism, saves, multiplayer).
   - Initially player mode offers single missions and settings; campaigns, multiplayer and skirmish are greyed out.
```
Consequences line 74: "Menus and settings gain a mode and per-area maturity levels; `sim` is untouched."
Constraint (CLAUDE.md Conventions): game data lives in data files, not code tables.

## 2. Launch flags (app entry point)

- Entry: `src/app/src/main.cpp:51-64` calls `kr::game::parseCommandLine(args)`, then sets install-dir paths, then `runApplication`.
  ```
  51    auto commandLine = kr::game::parseCommandLine(args);
  52    if (!commandLine.ok()) {
  ...
  64    return kr::game::runApplication(commandLine.options);
  ```
- Parser: `src/game/src/command_line.cpp:121-254`. Flag precedent with no value, same shape as the new `--dev`
  (`command_line.cpp:205-208`):
  ```
  205            if (arg == "--unlock-campaigns") {
  206                result.options.unlockCampaigns = true;
  207                continue;
  208            }
  ```
  Unknown arguments are an error (`command_line.cpp:233-234`), so `--dev` must be added there.
- Options struct: `src/game/include/kr/game/application.hpp:25-88`. Dev-switch precedent (`application.hpp:56-58`):
  ```
  56        // --unlock-campaigns: development and testing switch; every campaign mission is selectable regardless
  57        // of the saved progress.
  58        bool unlockCampaigns = false;
  ```
  and the language precedent for "flag wins and is not written back" (`application.hpp:59-64`, used at
  `src/game/src/shell.cpp:212-214`: `if (!m_options.languageGiven) { m_settings.language = m_menu->language(); }`).
- Usage string: `application.hpp:98-102` (`kCommandLineUsage`) must list the new flag.
- Silent runs do not read/write settings: `application.hpp:122-124` (`shouldPersistSettings`: not `--frames`, not `--scenario`).
  Consequence for the mode: in those runs the mode comes from flag/build default only.
- Existing tests: `tests/game/command_line_test.cpp` (cases at lines 47-109+, tag `[game][cli]`).

## 3. Settings storage and screen

- Format: `settings.json` next to the exe (`main.cpp:61`). Struct `kr::data::Settings` `src/data/include/kr/data/settings.hpp:83-94`
  (groups display/input/gameplay/audio/menu + `language`). Reader/writer `src/data/src/settings.cpp:36-110` (read, missing key keeps
  default, bad type = missing) and `:112-156` (write). Adding a bool needs: a field, a `readBool` line, an `addBool` line.
  Excerpt (`settings.cpp:82-83` / `135-136`):
  ```
  82        readBool(gameplay, "autosave", settings.gameplay.autosave);
  83        readBool(gameplay, "minimapClassic", settings.gameplay.minimapClassic);
  ...
  135        writer.addBool("autosave", settings.gameplay.autosave);
  136        writer.addBool("minimapClassic", settings.gameplay.minimapClassic);
  ```
- Tests: `tests/data/settings_test.cpp` ("settings round trip" line 32; missing-key defaults line 114).
- Options page: `src/menu/src/options_page.cpp` (class `src/menu/include/kr/menu/options_page.hpp:32-61`). A bool option is a
  `checkbox` in a `Section` plus a branch in `update` (`options_page.cpp:158-178`). Example of an own-text row
  (`options_page.cpp:98-102`):
  ```
  98        // The section is full at 768 px: the classic minimap takes the place of the last unused Remake row
  99        // (1600).
  100        m_minimapClassic =
  101            gameplaySection.checkbox(texts.text(data::kTextClassicMinimap), true, gameplay.minimapClassic);
  ```
  RISK: the page is full at 768 px (comment above). Candidate spots: the otherwise disabled placeholder `mods.checkbox(texts.text(1405), false)`
  (`options_page.cpp:108-110`) or `replays.checkbox(texts.text(1034), false)` (`:104-106`); a new section would overflow
  column 2. Layout test `tests/menu/options_layout_kam_remake_test.cpp:38` ("rows lie inside their sections", EN and PL) would catch overflow.
  The page saves on leaving: `src/menu/src/menu.cpp:219-229` returns `SettingsClosed`; `shell.cpp:488-489` calls `saveSettings()`.
- Own UI texts: `assets_src/texts/ui_texts.json` (ids 10001-10008, `{"eng","pol"}`), constants `src/data/include/kr/data/own_texts.hpp:20-27`
  (`kTextClassicMinimap = kOwnTextBase + 8` is the last). New texts: ids 10009+ (e.g. "In progress", "Developer mode").
  Test: `tests/data/own_texts_test.cpp` (not read; may pin ids).

## 4. Main menu entries (state today)

Page classes in one tree: `src/menu/src/menu.cpp:22-50` (ctor), page dispatch `menu.cpp:88-250`, page enum `menu.hpp:116-127`.

Main page `src/menu/src/main_page.cpp:18-25` (verbatim; text ids are Remake TX ids, order = Single Player, Multiplayer, Map Editor, Replays, Options, Credits, Quit):
```
18        // Multiplayer, Map Editor, Replays and Credits are shown disabled.
19        constexpr std::array<ButtonSpec, 7> kButtons{{{284, 0, true},
20                                                      {234, 40, false},
21                                                      {285, 80, false},
22                                                      {625, 120, false},
23                                                      {235, 160, true},
24                                                      {236, 200, false},
25                                                      {237, 290, true}}};
```
Single player page `src/menu/src/single_player_page.cpp:16-22`:
```
16        // Town Tutorial, Battle Tutorial, Campaigns, Play Single Map, Load Saved Game, Back.
17        constexpr std::array<ButtonSpec, 6> kButtons{{{282, 0, false},
18                                                      {283, 40, false},
19                                                      {227, 100, true},
20                                                      {230, 160, true},
21                                                      {233, 200, true},
22                                                      {232, 290, true}}};
```
| Entry | Where | State |
|---|---|---|
| Single Player | `main_page.cpp:19,77` -> `MainAction::SinglePlayer` | works |
| Multiplayer (TX 234) | `main_page.cpp:20`, `enabled=false`, no handler | stub, ALREADY greyed (permanently, no hint) |
| Map Editor, Replays, Credits | `main_page.cpp:21-24`, `enabled=false` | stubs, already greyed |
| Options | `main_page.cpp:80`, `options_page.cpp` | works |
| Town / Battle Tutorial | `single_player_page.cpp:17-18`, `enabled=false` | stubs, already greyed |
| Campaigns (TX 227) | `single_player_page.cpp:19,54`, `campaigns_page.cpp`, `campaign_map_page.cpp`, `menu.cpp:180-218` | works (campaign K1-K4 done, status.md:29), enabled |
| Play Single Map (TX 230) | `single_player_page.cpp:20,57`, `single_map_page.cpp`, `menu.cpp:157-179` | works; this is the "single missions" entry |
| Load Saved Game (TX 233) | `single_player_page.cpp:21,60`, `load_page.cpp`, `menu.cpp:139-156` | works |
| Skirmish | NO separate entry exists (grep "skirmish": only comments `application.hpp:53`, `single_map_page.cpp:314`) | see open question Q1 |

Fact: the Single Map page (`single_map_page.cpp:52,94-102`) has four radios (Scenario, Building, Fighting, Special) over `assets_src/maps.json`
(10 maps); its comment `single_map_page.cpp:313-315` calls the list "skirmish maps only (campaign missions are not listed)".
So "single missions" and "skirmish" in ADR-0033 point at the same page in the current menu.
`ButtonSpec.enabled` is a constexpr table in code, set at `main_page.cpp:60` and `single_player_page.cpp:36`.

## 5. Greying with an "in progress" hint, existing sprites only

- A greyed menu button already exists: `tree.control(button).enabled = false` (`main_page.cpp:60`). `Control.enabled`: `src/ui/include/kr/ui/widgets.hpp:112`;
  drawing of disabled button text in grey `src/ui/src/widgets.cpp:759-769` (`options.defaultColor = c.enabled ? c.textColor : kGray;`).
  No new sprite needed.
- Hint mechanism: `Control.hint` (`widgets.hpp:116`: "shown in the hint bar while the pointer is over the control; not while disabled"), bar drawn at the window
  bottom by `UiTree::draw` (`widgets.cpp:1367-1380`), so `Menu::draw` (`menu.hpp:75`) shows it with no change. BUT a disabled control is skipped by hit testing
  (`widgets.cpp:453-455`: "Disabled controls are skipped as in Remake's HitControl: no hover, no hint"), so setting `hint` on the disabled button shows nothing.
- Workable, verified in code: add an enabled transparent `Panel` with a non-empty `hint` over the button. `hitTest` takes any enabled control that has a hint
  (`widgets.cpp:474-478`: `... || c.interactive || !c.hint.empty()`), the topmost (last created) wins (`:456`), a `Panel` draws nothing (`widgets.cpp:1275-1276`),
  and it is not clickable (`clickable`, `widgets.cpp:443-451`, Panel is not in the kind list). API: `UiTree::addPanel(Box, parent)` (`widgets.hpp:313`).
  A small helper in `menu` (about 15 lines) used by both pages. Unverified: visual placement of the hint bar (left 259 px, bottom) in the menu (game-UI constant `widgets.hpp:292`).
- Text for the hint: new own text (section 3), since Remake has no "in progress" string (unverified by grep of libx; the own-text range exists for this).

## 6. Debug vs Release vs package; where the default mode comes from

- `CMakePresets.json:10-21`: `debug` = Debug; `release` = **RelWithDebInfo**, used by developers too (`game-release`, `release-quick`, lines 25-27, 42-47).
  So "Release" does NOT mean "the package": a developer Release build would be player mode if the default followed `NDEBUG`. A dedicated switch is needed.
- Package: `tools/package.ps1:38` `cmake -S . -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release -DKR_BUILD_TESTS=OFF @deps` then `cpack` (`:47`); install rules
  `cmake/KrPackage.cmake:11-14` (called `src/app/CMakeLists.txt:83-84`).
- Existing build-type split: `src/app/CMakeLists.txt:80-81`:
  ```
  80  set_target_properties(kam_reimagined PROPERTIES WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>)
  81  target_compile_definitions(kam_reimagined PRIVATE $<$<NOT:$<CONFIG:Debug>>:KR_WINDOWED_BUILD>)
  ```
  and `main.cpp:14,35,42` (`#ifndef NDEBUG`, `#ifdef KR_WINDOWED_BUILD`). Options exist at `CMakeLists.txt:13-14` (`option(KR_BUILD_TESTS ...)`).
- Recommended mechanism: a new CMake `option(KR_PLAYER_BUILD "Default to player mode (release package)" OFF)` in the root `CMakeLists.txt` next to line 13,
  `-DKR_PLAYER_BUILD=ON` added in `package.ps1:38`, and `target_compile_definitions(kam_reimagined PRIVATE $<$<BOOL:${KR_PLAYER_BUILD}>:KR_PLAYER_BUILD>)`
  in `src/app/CMakeLists.txt`; `main.cpp` sets `commandLine.options.devMode` default from it before settings are read. Rationale: only the package turns it on, every
  other configure (debug, release, CLion) stays developer.

## 7. Where data files live; per-area maturity

- Game data files are `assets_src/<group>/<name>.json`, copied to `data/` next to the exe by the list at `src/app/CMakeLists.txt:8-12` and read by `kr::data`
  readers at startup. Closest model: `assets_src/ui/minimap.json` (15 lines) + `src/data/include/kr/data/minimap_settings.hpp` (parse + read functions, `error` result)
  + `src/data/src/minimap_settings.cpp` (100 lines) + loading `src/game/src/startup_assets.cpp:91-99` (`loadOptionalGameData`) + test `tests/game/minimap_test.cpp:302`
  ("the shipped minimap.json parses").
- Proposal: `assets_src/ui/maturity.json`, e.g. `{"areas": {"singleMissions": "open", "settings": "open", "loadGame": "open", "campaigns": "inProgress",
  "multiplayer": "inProgress", "skirmish": "inProgress"}}`; add `ui/maturity.json` to the list at `src/app/CMakeLists.txt:11`; reader `kr::data` (`maturity.hpp/.cpp`).
  Opening an area = editing this file (plus a changelog line, ADR point 4). Unknown area keys: ignored; a missing key: treated as in progress (safe default); missing file:
  everything open? Recommend: missing file = warning and everything in progress except single missions/settings (decided in the slice, listed under Deviations).
- Plumbing to the menu: `Shell::openMenu` `src/game/src/shell.cpp:512-520` constructs `menu::Menu(...)`, last arg `m_options.unlockCampaigns`; `Menu` ctor
  `src/menu/src/menu.cpp:22-26` / `menu.hpp:44-48`. Add one parameter (a small struct `MenuAccess{bool developer; MaturityTable table}`); pages take it by value.
  `StartupAssets` (`startup_assets.cpp`) carries data files to the shell (`assets.minimapSettings`).

## 8. Single missions and the paused features (feeds owner question Q3)

Facts:
- Single missions = the 10 maps of `assets_src/maps.json:3-12`: A Farmers Wish, A new Beginning, Another Day in Hell, Barbarians, Dark Ravines and Dangerous Hills,
  Intermediary, Invasion, Leather Wars, The Forbidden Land, The River. Copied by `cmake/KrMaps.cmake:34` with only `*.dat *.map *.txt *.libx`: **`.script` files are not
  shipped**, and ADR-0031 (`0031-mission-events.md:20-23`) supports only the 34 TSK/TPR campaign scripts ("Other campaigns, fan maps and hand-written event files are not supported").
  So on single maps scripts never run, silently.
- In `D:\Gry\KaM Remake Beta r16397\Maps` (read-only grep) 5 of the 10 have a `.script`: A new Beginning, Barbarians, Dark Ravines and Dangerous Hills, Invasion, Leather Wars.
  The other 5 (A Farmers Wish, Another Day in Hell, Intermediary, The Forbidden Land, The River) have none, so they lose nothing.
- Vocabulary used by those 5 scripts (first 25 matches each, not exhaustive): A new Beginning: `OverlayTextSet/Append`, `ShowMsg`, `FogRevealCircle`, `PlayerWin`, `PlayerDefeat`,
  `StatCitizenCount`, `States.MissionDifficulty`; Barbarians: `HouseWareBlock`, `GroupHungerSet`; Dark Ravines: `GiveUnit`, `GiveGroup`, `ShowMsg`, `KaMRandomI`;
  Invasion: `PlayerWin`/`PlayerDefeat`, `UnitHungerSet`, `OverlayTextSetFormatted`, `ShowMsg`, `GiveUnit`; Leather Wars: `PlayerWareDistribution`, `HouseWareBlock`,
  `MapTilesArraySetS`, `UnitHungerSet`. None is in the supported event set (timed messages, timed walks and attacks, fog cover, unit block; `0031-mission-events.md:34-47`):
  win/defeat, give-unit, overlay text and tile edits are outside it.
- Detection per mission is therefore possible by a cheap rule: "the map's source folder has a `.script`" (maintained by hand in the data file) or by a build-time check in
  `KrMaps.cmake`; classifying exact statements needs the importer's `readCampaignScript` (`tools/asset_import`, not read) and is NOT recommended for P2.
- AI: each `.dat` of the 10 maps contains AI player setup commands (`mission_ai.cpp` parses `SET_AI_ATTACK`, `SET_AI_CHARACTER`, ...; `src/content/src/mission_ai.cpp:27-68`).
  Which of the 10 have a computer-controlled hand, and how well the paused AI slices (12/14, status.md:30) cover them, I did not determine (budget).
- Mission goals for single maps (win/lose) come from the mission file via ADR-0025 goals, not from scripts (not verified per map).

## 9. Proposed slices (REVISED after the owner decision; the version below this block is superseded where it mentions the hint, own text, P2c, Q3)

Data file keys (replace section 7 example): `{"areas": {"singleMissions": "inProgress", "loadGame": "inProgress", "campaigns": "inProgress", "multiplayer": "inProgress", "skirmish": "inProgress"}}`;
settings and exit are not areas (always open).

**P2a (revised) - mode, flag, greying, sonnet.** `--dev` / `--player`, `devMode` option, `KR_PLAYER_BUILD` CMake option + `package.ps1:38`, `assets_src/ui/maturity.json` + reader + load, plumb to
`Menu`, grey Single Player (rule above), Campaigns, Play Single Map, Load; no hint helper, no new text, no `ui_texts.json` change. Tests: maturity parser + shipped file parses, `--dev`/`--player` parsing.
Size read about 1250 / write about 200 (about 150 lines less read and 60 less write than first estimated: no `own_texts`, no `ui_texts`, no helper). Estimated 19k + 4k tokens, fits 60k.
Fallback split if `partial`: P2a1 flag+mode+CMake+package (600/80), P2a2 data file+greying (800/120).

**P2b (revised) - option in settings.** Unchanged except one own text is needed for the checkbox label ("Developer mode"; `ui_texts.json` + `own_texts.hpp:27` pattern), in the Options page; the option must stay reachable
in player mode, since Settings is the only way out (so Q5's idea to hide it in the package is WITHDRAWN: it must be visible in player mode). Size read about 750 / write about 80.

**P2c - dropped** (per-mission maturity).

Superseded first version follows.

### (superseded) first version



Sizes are `read/write` lines; sonnet budget 100k, fixed ~40k for build/test/fix leaves ~60k for lines (about 13-15 tokens per line read, more for write).

**P2a - mode, flag and greying (end to end), agent sonnet.** Visible: with `--dev` or a dev build all as today; a package build (`-DKR_PLAYER_BUILD=ON`) or no
`--dev` + no dev default greys Campaigns (and Multiplayer, already grey, gets the hint) with the "in progress" hint.
- `application.hpp` (+`devMode`, usage), `command_line.cpp` (`--dev`, also `--player` to force player mode in a developer build; recommend yes), `main.cpp`, root and
  `src/app` CMake (`KR_PLAYER_BUILD`), `tools/package.ps1:38` (flag), `assets_src/ui/maturity.json` (+ `src/app/CMakeLists.txt:11`), `kr::data` maturity reader (copy of the minimap pattern),
  `startup_assets` load, `own_texts.hpp` + `ui_texts.json` (hint text), `shell.cpp:512-520` and `Menu` ctor, `main_page.cpp`, `single_player_page.cpp`, a hint helper.
- Tests (critical only): maturity parser/shipped file parses (data), `parseCommandLine` `--dev` / `--player` and unknown flag unchanged. No pixel tests.
- Size: read about 1400 (command_line 130 of 255, application.hpp 130, main.cpp 65, main_page 150, single_player_page 100, menu.cpp 90 of 250, menu.hpp 148, shell.cpp 60,
  startup_assets 60, minimap_settings.cpp 100 + hpp 45, own_texts.hpp 44, CMake 130, package.ps1 58, tests 150) / write about 260. Estimated 21k read + 5k write tokens, fits 60k.
  Fallback split if it returns `partial`: P2a1 = flag + mode + CMake + package (read 600 / write 80), P2a2 = data file + greying + hint (read 900 / write 180).

**P2b - the option in settings, sonnet.** `Settings.gameplay.developerMode` (or top-level `developerMode`), `settings.cpp` read/write, a checkbox in Options (spot, see section 3 risk),
two own texts, precedence flag > settings > build default (flag not written back, like `--lang`), the menu applied live or after restart (Q4). Tests: settings round trip + default (extend
`tests/data/settings_test.cpp`), options layout test must stay green. Size: read about 700 (settings.hpp 105, settings.cpp 158, options_page.cpp 218 + hpp 63, shell.cpp 60, settings_test 160) / write about 70.

**P2c - per-mission level (only if the owner answers Q3 with "also per mission"), sonnet.** Data: a `missions` map in `maturity.json` (map folder -> level); Single Map page list shows
immature maps greyed (`ColumnList` has no per-row enabled flag, `column_list.hpp:26`: "A per-row enabled flag ... left for the pages that need them"), so this adds widget work
in `kr::ui`; not sized precisely (read about 900 / write about 150, `single_map_page.cpp` is large and was only grepped). Recommend NOT now.

Order: P2a, P2b, (P2c). P2a leaves the queue head as soon as mapped; no dependency on other queue items (A1 touches the importer, not these files; P2b/P2a both touch `shell.cpp`
and `settings`, so no parallel run).

## 10. Open questions for the owner, with recommendations (Q3 closed by the owner decision; Q5 revised: the option must be visible in player mode; Q8 moot; Q2 closed: Load is greyed too, and tutorials/Map Editor/Replays/Credits stay permanently disabled)

1. Skirmish: no menu entry of that name exists; the only candidates are the Single Map page (which ADR-0033 also calls "single missions") or nothing. What does "skirmish greyed out"
   mean? Recommendation: treat "single missions" = Single Map page (open), and mark `skirmish` in the data file as an area with no UI yet (reserved key for the lobby of roadmap phase 7);
   nothing to grey now.
2. Load Saved Game and tutorials: not named by the ADR. Recommendation: Load = open (works, saves are versioned); tutorials stay as is (permanently disabled, no hint) since they are not "unfinished
   areas of ours" but absent features; Map Editor, Replays, Credits likewise unchanged. Alternative: give all of them the hint.
3. Per area only, or also per mission? Facts in section 8: 5 of 10 shipped maps have scripts the game ignores (no win/defeat script, no messages), none uses supported vocabulary; AI coverage unknown.
   Recommendation: per area only for P2; record the 5 script-bearing maps as a known caveat in the changelog; revisit with the mission-events/AI phase (12).
4. Does changing the mode in Options apply immediately (menu rebuild, as the language switch does, `shell.cpp:522-536`) or after restart? Recommendation: immediately by rebuilding the menu like
   `switchLanguage` (the area table is a constructor input), at the cost of about 15 more lines in P2b.
5. Where does the settings option sit given the full Options page? Recommendation: in the Remake "Mods" section's placeholder row (`options_page.cpp:108-110`), shown only when the build is not a player package (so
   the package hides it entirely), because ADR says the switch serves internal testing, not outside players. Alternative: always shown.
6. `--player` flag to force player mode in a developer build for testing the greying? Recommendation: yes, it is two lines and the only way to check the greyed menu without building the package.
7. Missing `maturity.json`: recommended fallback in section 7 (everything but single missions/settings in progress). Confirm or choose "all open".
8. In developer mode, should a greyed area be shown differently (e.g. no change)? Recommendation: no change; dev mode is identical to today's menus.

## 11. Not covered

Visual check of the hint bar over the main menu; per-map AI usage; `tools/asset_import` script classification; `tests/data/own_texts_test.cpp` contents; `single_map_page.cpp` beyond grep hits;
CPack settings for a `settings.json` default.
