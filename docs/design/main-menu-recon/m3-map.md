pinned to commit 252e451

# M3 code map: Single Player page, assembleMatch, loading page, menu state across a match

Line numbers are of main at 252e451. Reuse m2-map.md for GameSession/GameUi internals (still true except that application.cpp no longer holds the glue; it is in shell.cpp now, see below).

## 1. Shell, menu, transition (src/game)

`shell.hpp:33-50` (members): `m_menu` is `std::optional<menu::Menu>`, `m_match` `std::optional<MatchScreen>`; private `menuFrame()`, `startMatch()`, `endMatch()`, `openMenu()`.

Loop and transition switch, `shell.cpp:173-206`:

```
175  if (m_ui && !m_options.startMatch) { openMenu(); } else if (!startMatch()) { return 1; }
182      const Transition transition = m_match ? m_match->frame() : menuFrame();
183      switch (transition.kind) {
184      case Quit: return 0;
186      case StartMission: if (!startMatch()) return 1; break;
191      case EndMatch: endMatch(); break;
194      case ShowError: fprintf(stderr, "error: ..."); return 1;
197      case None: case LoadSave: break;
201      if (m_options.maxFrames && ++frames >= *m_options.maxFrames) break;
```

Menu frame and (re)creation, `shell.cpp:208-239`:

```
211  switch (m_menu->update(m_window.input(), size)) {
212  case menu::MenuRequest::StartMatch: return Transition::startMission();
214  case menu::MenuRequest::Quit: return Transition::quit();
219  glViewport(...); glClear(...);  m_ui->drawMenu(*m_menu, {w, h});  swapBuffers
229  void Shell::openMenu() { m_menu.emplace(m_ui->assets(), m_ui->texts()); }
233  void Shell::endMatch() { m_match.reset(); setCursorConfined(nullopt); setTitle(engineTitle()); m_ui->resetPanel(); openMenu(); }
```

`startMatch` ends with `m_menu.reset();` (shell.cpp:293) before `m_match.emplace(...)`. Both lines are what kill page state: the menu is destroyed on start and rebuilt on end.

`transition.hpp:11,16-19`: `enum class MatchResult : uint8_t { Quit };` and `Transition{kind, result, path, text}` with `startMission()` (no payload), `loadSave(path)`, `endMatch(result)`, `quit()`, `showError(text)`.

Menu public API (`menu.hpp:14-29`, `main_page.hpp:12-31`):

```
enum class MenuRequest : std::uint8_t { None, StartMatch, Quit };        // main_page.hpp:12
Menu(ui::UiAssets assets, const data::LocalizedTexts& texts);
MenuRequest update(const platform::Input& input, platform::FramebufferSize framebuffer);
void draw(render::UiDrawList& list, int windowHeight) const;
members: UiTree m_tree; ControlId m_background, m_page; MainPage m_main;
MainPage(ui::UiTree& tree, ui::ControlId page, const data::LocalizedTexts& texts);  MenuRequest update(const ui::UiUpdate&) const;
```

`menu.cpp:22-48` (how the single page panel works): ctor builds `m_background` (GUIMain 17, tiled), `m_page = addFramedPage(tree)` (a 1024x768 `ui::addPage` with the #18 frame as its first child), `m_main(m_tree, m_page, texts)`, then `ui::showPage(m_tree, m_page, true)`. `update` centres the page (`ui::placePage`) and returns `m_main.update(m_tree.update(input))`. There is exactly one page panel today.

`main_page.cpp:11-65`: `ButtonSpec{text TX, y, enabled}` table `kButtons` (7 entries: 284/0 on, 234/40, 285/80, 625/120, 235/160, 236/200 off, 237/290 on); logo `tree.addImage({300,120,..}, guiMain(4), page)`; decorations 5 and 6 at (50,220), (705,220) stretched x1.3 with `anchors = {true,true,true,true}`; label "Reimagined" `{512-200,300,400,20}`, `FontId::Metal`, `TextAlign::Center`; buttons via `tree.addMenuButton({337, 340+y, 350, 30}, texts.text(tx), page)`, `control(b).enabled = spec.enabled`; the version label `{8,8,400,20}` `FontId::Antiqua` is added WITHOUT parent (a root), so it would stay visible on every page unless hidden separately. `update` loops `update.clicks`, left button only, compares `click.control` with `m_single`/`m_exit`.

Findings:
- Pages are added as: one `ui::addPage` panel in the one tree + one class owning the ControlIds, constructed in `Menu`'s ctor; switching = `ui::showPage(tree, page, bool)` (panel_kit.hpp:28, `[[nodiscard]]`, returns shown). `kPageWidth/Height` live in main_page.hpp:14-15.
- Main page's Single Player click returns `StartMatch` today (main_page.cpp:72-73). In M3 it must show the SP page instead; `StartMatch` is then issued by SP page Play Single Map (see open decision 1).
- Decorations/logo/label are repeated per page: a shared helper (`addPageDecor(tree, page)`) taken from MainPage lines 39-48 and used by both pages avoids copy-paste. Version label: main page only (design note line 14), so its ControlId must be kept to hide it on SP page (not just `showPage` of a page, as it is a root) or reparented to the main page panel (it hangs from the window corner by design, line 20 of main_page.cpp comment; with a per-page panel centred in the window it would move: keep it a root and toggle `visible`; check `Control` has a `visible` field before relying on it, not read).
- Esc: `Menu::update` already receives `platform::Input` (`input.wasPressed(platform::Key::Escape)`, as application.cpp used). Main page: Esc does nothing (design note line 21). The key must be handled in Menu (it holds the current page), not in the pages' `update(UiUpdate)`.
- State across a match (what must change): (a) `Shell::startMatch` must not `m_menu.reset()`; keep the Menu alive, only stop calling it while `m_match` is set (the loop already prefers `m_match->frame()`). (b) `Shell::endMatch` must not `openMenu()`; call `m_menu->onMatchEnded(result)` instead, which shows the SP page. (c) `Menu` constructed once in `run()` (shell.cpp:176) and in `startMatch` path when `m_options.startMatch` (command line `--map`): then `m_menu` is empty at EndMatch; `endMatch` should `openMenu()` if `!m_menu` (design note line 175: with --map the menu opens after the match; in that case the first page is Main or SP? Remake after a SP game shows SP; for a command-line match choose SP, i.e. `onMatchEnded` after construction). Without `m_ui` (no UI) there is no menu: Esc keeps closing (m2-map.md line 162): today `endMatch` dereferences `m_ui` (`m_ui->resetPanel()`, shell.cpp:237) so check `Esc`-without-UI path before touching it, not verified.
- The menu's `LocalizedTexts` is borrowed by const ref only in the ctor (texts copied into captions), `UiAssets` by value: no dangling reference across a match. `GameUi::assets()/texts()` stay valid (the loop proves it today).
- Rebuild cost today: `openMenu` rebuilds the tree each EndMatch; kept state means none.
- `MenuRequest` flows: `Menu::update` -> `Shell::menuFrame` switch (shell.cpp:211-218) -> `Transition` -> `run()` switch. ADR wants `MenuRequest::StartMission{MatchRequest}` (ADR 0024 lines 24-26). M3 minimal: `MenuRequest` becomes a struct/variant `{kind, MatchRequest request}`; `menu` deps already contain `content` (CMake above), so it can name `content::MatchRequest` if that header includes no `sim` header (boundary test `menu.boundary.no_sim_include`, tests/CMakeLists.txt:169): keep `MatchRequest` free of sim types (paths, ints, `std::optional`), and put `MatchSetup` and `assembleMatch` in a header that includes sim (`match_assembly.hpp` per design note line 83), with `MatchRequest` in a sim-free `match_request.hpp`.

## 2. The glue to move (src/game/src/shell.cpp)

| Function | Lines | game-only dependency | Where |
|---|---|---|---|
| `buildMenuHouses` | 36-48 | `GameInput::BuildHouse` | stays in game |
| `defaultPlayerColors(StartupAssets)` | 51-56 | `assets.importData.playerColors` | content, takes `ImportData` |
| `loadMapWithMission` | 58-62 | `StartupAssets` (sim, importData) | content (`makeMissionRules` + `loadMapFile`) |
| `loadStartingMap(options, assets, error)` | 66-104 | `ApplicationOptions` (mapPath, mapWidth/Height/Seed), `StartupAssets`, stderr notes | content; request carries mapPath or generated size+mapSeed |
| `loadStartingScenario` | 108-124 | `ApplicationOptions` (dataDir, scenarioPath, matchSeed), `StartupAssets`, `data::readScenarioPalette` | see below |
| `drawMatchSeed` | 128-132 | `std::random_device` | stays in game |
| `chooseLocalHand` | 138-157 | stderr warning naming `--hand` | content, request carries `std::optional<uint8_t> hand` |
| body of `startMatch` | 241-297 | scenario/map split, driver, session, input options | split: lines 242-280 (world, look, colours, hand, seed) go to assembleMatch; 281-296 (GameSession, GameInput::Options, MatchScreen) stay |

Stderr: `loadStartingMap` prints mission warnings and a stats line (89-101) and "--hand N is not controlled by a human" (153). `content::buildWorld` already reports on stderr (world_assembly.hpp:91-92), so a `std::fprintf(stderr,...)` in content has precedent; cleaner: `MatchSetup::notes` (vector<string>) printed by game. Propose `notes`: deterministic, testable.

What `content` offers (`world_assembly.hpp:62-95`, `original_map.hpp:114-147,234-236`, `scenario.hpp:32-68`):

```
struct OriginalMap { sim::Terrain terrain; data::SavedTerrainLook look; houses; std::array<data::Rgb8,kMaxPlayers> playerColors; units; groups; groupOrders; alliances; houseLocks; fields; };
struct OriginalMapResult { std::optional<OriginalMap> map; std::string error; MissionTerrainStats mission; };
OriginalMapResult loadMapFile(const fs::path& mapPath, const data::TerrainTransitions&, const MissionTerrainRules* rules, std::string& missionNote);
MissionTerrainRules makeMissionRules(const SimData&, const ImportData&);   // points into both
sim::World buildWorld(OriginalMap&, const SimData&, uint64_t matchSeed, PopulatedIds* = nullptr);
struct Scenario { description; sim::World world; data::SavedTerrainLook look; uint64_t seed; uint8_t localHand; orders; ids; expect; checks; slow; knownBug; };
ScenarioLoadResult loadScenario(path, const SimData&, const ImportData&, const data::ScenarioPalette&, optional<uint64_t> seed = nullopt);
```

CMake (`src/content/CMakeLists.txt:1-2`): `kr_add_module(content DEPS core data sim ...)`. The glue needs `data` (SavedTerrainLook, Rgb8, ScenarioPalette, TerrainTransitions), `sim` (World, `generateTerrain`, `HandController`), `content` itself. Nothing else (`kr/game/data_file_policy.hpp` is only in shell.cpp's includes; `kr/render/terrain_appearance.hpp` is used for `withSelectionColors` in game, stays). No new CMake edge; new files `src/match_assembly.cpp` (+ headers) just join SOURCES. `sim::generateTerrain` is in `kr/sim/terrain_generator.hpp` (content already links sim).

Scenario path: the scenario loader is already in content (`loadScenario`); what stays in game is `ContentScenarioDriver` (`content_scenario_driver.hpp`, in game, shell.cpp:3, 269-272: built from the `Scenario` before its world is moved out) and the palette location `options.dataDir / "scenarios" / "palette.json"`. Recommendation: `assembleMatch` handles map and generated worlds only (the menu and the game use these); the scenario path stays in game (test/automation feature with a driver that needs the whole `Scenario`: orders, expectations), only its two shared helpers (`chooseLocalHand`, `defaultPlayerColors`) become content functions that game calls. A `MatchSetup` that also carries a `Scenario` would drag `ScenarioOrder/Expect` into the setup and the boundary header. Alternative if the owner wants one entry: `MatchRequest::scenarioPath` + `MatchSetup::scenario` (optional). Open decision 2.

Proposed fields (sim-free request, `content/match_request.hpp`; setup in `content/match_assembly.hpp`):

```
struct MatchRequest {
    std::filesystem::path mapPath;       // a .map (with its .dat); empty = a generated world
    std::int32_t generatedWidth = 0, generatedHeight = 0;  std::uint64_t generatedSeed = 0;   // generated terrain (--map-size, --map-seed)
    std::uint64_t seed = 0;              // match seed: required, the caller draws it (drawMatchSeed or --seed)
    std::optional<std::uint8_t> hand;    // the location the player chose; none = first human hand
};   // later (M5): colour, difficulty
struct MatchSetup {
    sim::World world;  data::SavedTerrainLook look;
    std::array<data::Rgb8, kMaxPlayers> playerColors;
    std::uint8_t localHand;  std::string mapName;      // folder/file stem, "" for generated
    MissionMode mode;                                  // enum {Single, ...}: today only Single (not in the codebase yet, define)
    std::vector<std::string> notes;                    // mission warnings/stat line, "--hand not human"
};
struct MatchResult { std::optional<MatchSetup> setup; std::string error; bool ok() const; };   // name clash: game already has game::MatchResult, call it AssembleResult
AssembleResult assembleMatch(const MatchRequest&, const SimData&, const ImportData&);
```

Notes: `ApplicationOptions` fields it replaces: `mapPath`, `mapWidth`, `mapHeight`, `mapSeed` (application.hpp:32-40), `matchSeed`, `hand` (:29,57). `GameSession` receives `options.mapSeed` itself for `setTerrain` (game_session.cpp:24; m2-map.md): the generated seed also goes to render, keep game passing it. `mapName` and `mode` are fields the shell has no use for yet (title, saves M13). Scenario seed: `Scenario::seed` is the file's, `--seed` replaces it inside `loadScenario`.

## 3. Spec rows (docs/research/kam-remake/menu-shell.md:59-82)

Single Player page (KM_GUIMenuSinglePlayer.pas:49-71). Same logo, label, decorations, panel (337,340,350x400) as Main. Buttons 350x30 bsMenu:

| y | Button | TX | English |
|---|---|---|---|
| 0 | Town Tutorial | 282 | Town Tutorial |
| 40 | Battle Tutorial | 283 | Battle Tutorial |
| 100 | Campaigns | 227 | Campaigns |
| 160 | Play Single Map | 230 | Play Single Map |
| 200 | Load Saved Game | 233 | Load Saved Game |
| 290 | Back | 232 | Back to Menu |

Loading page (KM_GUIMenuLoading.pas:36-42): panel stretches to the window; title TX 314 "Loading... Please wait", `fntOutline`, centred at (W/2, H/2-20); below at (W/2, H/2+10) a `fntGrey` label "..." replaced on show by the argument text. No background of its own (shared tiled background), no progress bar, no buttons. Start sequence (menu-shell.md:92-93): gpLoading shown with empty text and rendered at once; then three status lines appended, rendering after each: "definitions" (TX 636), "initializing" (TX 631), "script" (TX 632), each with trailing line break. Design note (main-menu.md:55-59): "Loading... Please wait" centred with the status lines below, shown for one frame, then the match. Esc on SP page: back to Main (design note :25-26). Esc on error page: back to Main (menu-shell.md:95). End of a single-player match: SP page for win/defeat/cancel (:99-109).

Findings: only the TX 314 title is required by the brief; the status lines are an option (a frame is drawn once, so only the final text would ever show: "script" line or none). Recommend drawing the title plus one grey line only if cheap; otherwise title only and log as a deviation-free omission (not player-visible in any practical way). `FontId::Outline` and `::Grey` exist (widgets.hpp:40). Loading page is a page panel without the #18 frame? Spec says only "no background image of its own"; frame on every page (design note :13) so reuse `addFramedPage`, centred labels at page centre. Page is 1024x768 centred and clipped to window height: use page-relative (512, 384-20) and (512, 384+10), which equals window centre at a >= 1024x768 window (differs from Remake's W/2 only when the window is wider, where the panel is still centred: same point). TX 636/631/632 text values not read from the install in this note.

## 4. Tests

- Nothing in tests/game constructs Shell, Application, StartupAssets or the glue (m2-map.md:136 still true; grep over tests for `chooseLocalHand|loadStartingMap|defaultPlayerColors|loadMapWithMission` finds nothing). The move breaks no test.
- tests/content tests use `loadMapFile` + `makeMissionRules` + `buildWorld` directly: `mission_determinism_test.cpp:55-66` (`loadMission()`, TSK04.map from `KR_KAM_REMAKE_DIR/Campaigns/The Shattered Kingdom/TSK04/TSK04.map`, `kSeed`; `SKIP` when the variable is unset, line 159-160), `original_map_test.cpp`, `world_assembly_test.cpp`, `state_hash_dump_test.cpp`, `scenario_support.hpp` (`testing::scenarioData()` gives `sim` and `import`). They stay valid: the building blocks remain public.
- Registration, `tests/CMakeLists.txt:172-187`: `kr_add_tests(content SOURCES ... DEPS render)` and compile definitions incl. `KR_ASSETS_DIR`. Add `content/match_assembly_test.cpp` after line 177 (`world_assembly_test.cpp`). It can reuse `scenarioData()` and the `KR_KAM_REMAKE_DIR` skip pattern.
- Critical tests for M3b: (1) generated request (empty mapPath, 64x64, seed) twice with the same `seed` gives equal `world.stateHash()` (check the exact hash accessor name used in mission_determinism_test.cpp, not read here); (2) TSK04 request via `KR_KAM_REMAKE_DIR` builds a world equal (state hash) to today's `loadMission()` path, hand count/`localHand` expectation (hand 0 human), `playerColors` from the mission; a map without a mission (no `.dat`) yields `defaultPlayerColors` and a note; (3) `chooseLocalHand`: `requested` not human falls back to the first human hand with a note (needs a world; can use the generated one: all hands Human today, so the fallback branch only for out-of-range `hand >= kMaxPlayers`); (4) unreadable map path gives an error naming it.
- For the menu: Menu tests do not exist (grep not run; `tests/menu` is not registered, only `menu.boundary.no_sim_include`). Page switching is checked by hand in-game (owner checks only in the end report); a small test of the Menu state is optional.

## 5. Proposed slices

M3a (visible in game, no content change): menu module + game shell. Files: `src/menu/src/single_player_page.cpp/.hpp` (new; the six buttons and Back; shared decor helper), `src/menu/src/loading_page.cpp/.hpp` (new, or a part of `menu.cpp`), `menu.cpp/hpp` (current-page state, `showSinglePlayer/showLoading`, `onMatchEnded(MatchResult)`-like, Esc), `main_page.cpp` (Single Player click opens SP page; reuse decor helper), `shell.cpp/hpp` (no `m_menu.reset()`, no `openMenu()` in `endMatch`, a frame that draws the loading page once before `startMatch`, `onMatchEnded`), `src/menu/CMakeLists.txt` SOURCES. About 250-300 lines (3-4 production files + shell edits). Playable: Main - Single Player - SP page - Play Single Map starts today's default match (loading page for one frame) - Esc - SP page - Back/Esc - Main. Note: with `MenuRequest` unchanged (`StartMatch`).
  - Loading page needs the shell to run one extra frame: `Transition::StartMission` applied -> `menu.showLoading()` -> `menuFrame` draw once (needs the draw path of `menuFrame` without update) -> `startMatch`. Implement as a `m_pendingStart` flag in `Shell`: StartMission sets it and shows loading; the next loop iteration, after the draw, builds the match. Without this the loading page would never be presented (the match builds before the next present).
M3b (content): `src/content/include/kr/content/match_request.hpp`, `match_assembly.hpp`, `src/match_assembly.cpp` (about 150 lines moved from shell.cpp:51-157 plus `MatchSetup`), CMake SOURCES, game `shell.cpp` startMatch uses `assembleMatch` (scenario branch stays), `tests/content/match_assembly_test.cpp` + CMake line. Visible: command line `--map/--map-size/--hand/--seed` still works identical; no new in-game visible change, so verified by `--frames` smoke runs. About 250 lines (tests extra).
M3c (optional, if M5 map page is not next): `MenuRequest` becomes `StartMission{MatchRequest}`; SP page Play Single Map builds a request (see open decision 1) so the menu stops using `ApplicationOptions` through the shell; about 80 lines.

Order: M3a then M3b (M3b does not depend on a menu; M3a does not depend on content), either may go first; M3a first is visible sooner. Doing M3b first reduces conflict inside `shell.cpp` (both edit `startMatch` region: M3a touches lines 173-239 and 293, M3b touches 30-163 and 241-297, minor overlap at 293).

## Open decisions

1. Play Single Map and Load Saved Game before M5/M13. Proposal: Play Single Map enabled and starts today's default match through the loading page (a generated world, as the Main page Single Player does now, which this replaces; no more "Single Player starts a match" on Main), so the SP page is playable and the return flow can be checked; Load Saved Game shown disabled (no saves exist until M13), like tutorials and Campaigns. This is a player-visible change: Main - Single Player now opens a page instead of starting a match; document in deviations.md if the owner counts it (the design note already describes it).
2. Scenario path in `assembleMatch` or in `game` (recommended: stays in game, see section 2).
3. Version label visibility on the SP page (root control, needs toggling or reparenting).
4. Match opened by `--map` ends: menu opens on SP page (recommended) or Main (design note :174-175 says only "the menu opens").
5. `MenuRequest` change to `StartMission{MatchRequest}` in M3a or M3c; keeping `StartMatch` until the map page (M5) is smaller.
6. Status lines on the loading page (TX 636/631/632): title only or all (only visible for one frame).
7. Error page (TX 315) belongs to the next slice (brief says only the loading part here); `ShowError` still exits with code 1 (shell.cpp:194-196).
8. Not verified: `Control::visible` field and UiTree API for hiding a root control; TX 314/315/636/631/632 presence in `texts` (the libx reads ids by number; spec row says English strings exist); `assembleMatch` hand count expectation for TSK04 (not read from a mission file).
