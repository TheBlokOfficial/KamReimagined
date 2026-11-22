# Design review: main menu and screens

Review of [main-menu.md](../main-menu.md) (phase 4) before its ADR, against the Remake research it cites, the code map
pinned to `df387d9`, [sim.md](../../architecture/sim.md), [overview.md](../../architecture/overview.md) and
[ADR-0022](../../decisions/0022-content-module.md). Checked in code: `src/sim/src/world_save.cpp:31-52`,
`src/ui/include/kr/ui/widgets.hpp:40`, `src/game/include/kr/game/camera.hpp:20-22`, and the install's `Maps` and
`Tutorials` folders.

**Verdict: approve with fixes.** The direction holds: a shell with two screens, synchronous builds, saves without the
original map, match assembly in `content`. What needs changing before the ADR: the slice cut, the save compatibility
key, the `Transition` ownership, the sim.md conflict on the pending queue, and three gaps (Antiqua font, runtime
language switch, brightness formula).

## Findings by severity

**1. Major: the slice list breaks the contract's slice rules.** M1 (atlas and button style) shows nothing in game
until M2. M2 moves `application.cpp` into `Shell` and `MatchScreen`, adds `Transition`, keeps the game data and
creates a whole module with its CMake and the main page: about 8 to 10 files over `game`, `menu`, CMake and
overview.md, well over ~300 lines. M4 (catalogue) and M5 (column list) are invisible until M6. M10 (save container,
`sim` format change, autosave) is invisible until M11. M8 and M9 hide work in files they do not list (finding 6).
The error page (M12) comes last, so M3 to M11 have no screen for parse or load failures. Fix: re-cut as follows.
- M1: `menu` module and the main page as the startup screen (GUIMain atlas, button style, background, logo, buttons,
  Exit). Single Player starts today's default match through the smallest screen switch in `application.cpp`.
- M2: proper `Shell` and `MatchScreen` extraction, game data kept, Esc returns to the menu, a second match from the
  menu.
- M3: Single Player page, `assembleMatch`, loading page.
- M4: error page (cheap, and every later failure needs it).
- M5: catalogue and a single map page with a plain name list, Start and Back.
- M6: column list widget replacing the plain list.
- M7: radio, title, description.
- M8: dropdowns.
- M9: settings file with window size and menu memory.
- M10: options page with fullscreen and scroll speed.
- M11: language switch.
- M12a: `sim` pending queue in the save, with its own mapping slice and an opus implementer, since it is a `sim`
  slice.
- M12b: save container, autosave and a minimal Load page (list, Load, Back).
- M13: popup and Delete.

**2. Major: the save compatibility key is undefined, and "build id" is the wrong one.** The header has a build id
and the note says "a version mismatch makes the save unloadable". If the key is the build id, every dev rebuild makes
all saves red, autosaves included. If the key is only `kWorldSaveVersion`, a save loads over changed game data:
`loadWorld` keeps the *current* definitions (`world_save.cpp:40-42`), so a JSON rules edit silently changes the loaded
match. Remake checks the revision and the data CRC (menu-load-save.md section 2). Fix: the header stores a container
version, `kWorldSaveVersion` and a fingerprint of the definitions `loadWorld` keeps (house types, unit definitions,
passability, tree rules, economy, field stages, wares, market ratios, distribution). Any mismatch makes the save red
and unloadable. The build id is shown in the Version column only.

**3. Major: saving `m_pending` contradicts sim.md, and the hash question is open.**
[sim.md](../../architecture/sim.md) lines 133-134 decide "a save with queued commands is rejected, not flushed", and
line 182 repeats it. Saving the queue is still the better choice. A clean-point save never happens while paused,
which is exactly when the pause menu saves, and it delays every autosave. Saving the queue costs one vector in the
save and fits replays and lockstep. Verdict: keep the queue in the save, but the ADR must:
- rewrite sim.md 133-134 and 182 and the comment at `world_save.hpp:22-23`;
- keep insertion order, because `tick()` stable-sorts by hand, so order within a hand is state;
- decide whether the state hash covers the queue. Recommendation: yes, through the same visit, so a save and load
  that loses a command fails the hash test;
- bump the save version to 76.

**4. Major: `fntAntiqua` does not exist in the toolkit.** The version label and the error title use it
(menu-shell.md section 2), but `FontId` is `{Outline, Grey, Metal, Game, Mini}` (`widgets.hpp:40`). Fix: add an
Antiqua row to the UI toolkit table (FontId, the font file in `loadUiAssets`), in M1.

**5. Major: switching the language at runtime is not designed.** In Remake the language applies at once and the whole
interface is rebuilt (menu-options.md, "When values apply"). Today texts and fonts load once in `loadUiAssets`, and
`GameUi` and the menu tree are built from them. Fix: the note states that the shell reloads `UiFiles` (texts, and
fonts when the locale needs others) and rebuilds the menu tree on the Options page, with the language row only in
the main menu, as in Remake. Make it a slice of its own.

**6. Major: the options rows hide work in other subsystems.**
- Brightness has no render support, and the research gives its range (0..20, default 1) but not its effect. **Open:**
  what does brightness 0..20 do to the image (gamma, multiplier, which layers)? Recommendation: leave the row out of
  phase 4 until a research question answers it.
- Scroll speed is `constexpr kScrollSpeed = 5` (`camera.hpp:22`). It must become a runtime value in `game/camera*`,
  with the slider position mapped to the stored value (×2.5, default position 2).
- Fullscreen needs code in `platform/window*`. Neither file is listed.

Fix: list these files in their slices and pin the defaults from menu-options.md.

**7. Minor: `Transition` defined in `menu` mixes two directions.** `EndMatch` and `ShowError` are made by `game` and
only *consumed* by the menu, so `menu` would define a vocabulary that it mostly does not emit. Replace with:
- `menu` returns a `MenuRequest` (`StartMission{MatchRequest}`, `LoadSave{path}`, `Quit`);
- `Transition` lives in `game`;
- the shell tells the menu what happened through `menu.onMatchEnded(result)` and `menu.showError(text)`.

The edge `game → menu` stays one-way, and the pause menu and end screen add values in `game` without touching `menu`.
`MatchScreen` must be able to emit `LoadSave` itself: Remake's in-game load is a "silent" stop with no page change
(menu-shell.md section 3).

**8. Minor: the `menu` module boundary.** Keep the module and its deps. `content` pulls in `sim` headers, so the
claim that "`menu` reads no simulation state" needs enforcing:
- `MapCatalog` and the save header get headers that include no `sim` header, apart from `save_file` and
  `match_assembly`;
- `menu` gets a boundary test like `ui.boundary.no_sim_include` (`tests/CMakeLists.txt:167`).

The ADR updates the overview row of `game` ("stany: menu") and adds the `menu` row. It also widens the scope of
ADR-0022 for `content` to the map catalogue and saves.

**9. Minor: assembling a match in `content` (keep), with two items to move out.** Not doing `sim::WorldBuilder` now
is right: the note depends on no part of it. Replace two items:
- `drawMatchSeed` (an entropy source) stays in `game`, and `MatchRequest` carries the seed as required, so `content`
  stays deterministic and testable;
- `buildMenuHouses` is UI data from `SimData`, not per match, so it stays in `game`.

**10. Minor: a load needs a template world that no function makes today.** Verified: `loadWorld` builds
`Terrain(1, 1)` and reads the terrain from the save (`world_save.cpp:40`), so the size does **not** go in the header.
Drop that conditional from the note. It still needs a `World` that holds the definitions. Fix: name
`content::makeRulesWorld(const SimData&)` (or the same thing through `buildWorld`) next to `assembleMatch`.

**11. Minor: the session section is under-specified for later items.** "Match settings" is vague. Pin these fields
now, so that later items need no version bump:
- seed, local hand and mission mode;
- difficulty (phase 5);
- the last save name. Remake's in-game save default name is stored in the save (menu-load-save.md section 3).
- the camera position. **Open:** does Remake restore the camera position on load? It was not researched. Recommend a
  one-question research slice.

**12. Minor: Delete removes the save for good, but Remake moves it to the recycle bin** (menu-load-save.md, `S:454`).
This is visible and is about data safety. Fix: delete through the shell's recycle-bin API in `platform`, or log the
change in deviations.md.

**13. Minor: writes to the user directory from automated runs.** Autosave and the settings write at exit would also
fire in `--frames N` and `--scenario` runs, which agents use for checks. These runs would overwrite the owner's
settings and autosaves. Also, a `--scenario` save cannot resume its schedule, which is not saved. Fix: no autosave and
no settings write under `--frames` or `--scenario`, or a `--user-dir` option.

**14. Minor: the tutorials run without their scripts.** `Tutorials/Town Tutorial` ships a `.script` and per-language
`.libx` files, so the tutorial without them is a plain map. **Open:** show the tutorial buttons disabled until
scripts exist, or start the plain map? This is the owner's call.

**15. Minor: facts to correct.**
- Owner question 1 says `Maps` has about 15 maps. The install has 48 folders in `Maps` and 216 in `MapsMP`. Restate
  the numbers after the catalogue's first count.
- The `.txt` descriptions of most maps use `SmallDescLIBX` and `BigDescLIBX`, resolved from
  `<name>.<locale>.libx`. The catalogue must read those (`Maps` has 186 `.libx` files).

## Per element

| Element | Class | Verdict |
|---|---|---|
| Shell layout, main and Single Player pages, Esc rules | O | keep; add Antiqua (4); pin positions from menu-shell.md in a layout test only after the owner accepts the look |
| Single map page, sort, Start rules, memory per radio | O | keep; test the size-class thresholds (XS ≤ 48², ... XXL ≤ 320², else `???`) in the catalogue test |
| Left-out controls (difficulty, AI type, Readme) | O | keep (Remake hides them too) |
| Load page, red rows, default sort newest first | O | keep; Delete as in 12 |
| Options without OK, write on Back and exit | O | keep; brightness open (6), language (5) |
| Autosave 600 ticks, 5 kept, `autosave01` newest | O | keep; test the rotation naming; add "autosave at game end" (default off) to the settings |
| Shell with `MenuScreen` and `MatchScreen`, synchronous build | I | keep |
| `Transition` in `menu` | I | replace (7) |
| `menu` module | I | keep (8) |
| Synchronous map scan, no `.mi`, identified by name | I | keep; measure on `Maps` and on `MapsMP` once that folder is in scope |
| Match assembly in `content`, no WorldBuilder now | I | keep (9) |
| Save container, load without the map | I | keep; key as in 2; template world as in 10 |
| Pending queue in the save | I | keep with sim.md change (3) |
| `data::Settings`, platform user directory | I | keep; check the stored window position against the current monitors, as Remake does |

## What later phase 4 items need from this design

- **End screen.** Remake draws results before it returns to the Single Player page. `MatchScreen` needs a results
  state before it emits `EndMatch{result}`, and the result carries the outcome (win, defeat, cancel) and the stats.
- **Goals.** The win and defeat signal comes from `sim` events and is read by `MatchScreen`. The goal rows of the map
  list come from a parse pass in `content` when a map is selected.
- **Pause menu.** It needs `LoadSave` from `MatchScreen` (7), the edit box with the character callback, the last save
  name in the session section (11), and the options panel reused with a menu or game flag.
- **Sound.** The shell owns the audio device and the music (the menu track, then the game music). Menu click sounds
  come from `UiUpdate` clicks played by the shell, so neither `menu` nor `ui` depends on `audio`.
- **Replays and multiplayer.** A container version separate from the world version (2) leaves room for a command log
  section. `MatchSetup` should carry a controller per hand, not just the local hand.
