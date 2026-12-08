# Backlog triage (2026-12-08)

Scope: every item of `docs/backlog.md` plus F-164c and K1 from `docs/status.md:50,54`. Checked against the working
tree on `main` (cff86ef5). Skim depth: a verdict "present" means the code still shows the gap at the cited line, not
that the bug was reproduced. Cost: S = up to ~100 written lines in one module, M = 100-300 or two modules, L = more.
Certainty: H/M/L for root cause and fix being clear. "Owner" = needs an owner decision (contract `## User decisions`).

## Fix order

Bugs first, cheapest and most certain on top; then tech-debt and test gaps; features last (see Owner decisions).
"Parallel group" = rows with different module sets can run in parallel; rows sharing a module should not.

| # | Item | Kind | Present? | Cost | Certainty | Owner? | Modules |
|---|------|------|----------|------|-----------|--------|---------|
| 1 | B-074 | bug (test) | present: `warrior_civilian_switch.json:37` still `knownBug`, expects the switch | S (one JSON + doc rows) | H | no (owner already rejected #20) | tests/data only; docs `deviations.md`, `scenario-tests.md:219` |
| 2 | B-073 | bug | present: hover adds `kHoverLift` 0.4 to every image (`src/ui/src/widgets.cpp:686`); Remake sets the unit picture's `HighlightCoef := 0.1` (`KM_GUIGameUnit.pas:110`, default coef elsewhere) | S (per-control lift field + set it on the unit picture) | H for brightness; "click moves camera to the unit" not checked | no (Remake value) | ui, game |
| 3 | B-071 | bug | present: a homeless worker holds `GoHomeTask{Seek}` (`src/sim/src/citizen_home.cpp:88`), while `updateEat` starts only from `NoTask` (`src/sim/src/inn.cpp:50`), so a homeless hungry worker never eats. Remake checks hunger before the home search, which is a 20-tick stay, not a task (`KM_Units.pas:631-651`) | S (sim + one scenario) | H | no (Remake verified) | sim, tests |
| 4 | B-063 | bug | present: `GameUi::draw` draws the minimap image and view rectangle every frame after the panel, whatever page is open (`src/game/src/game_ui.cpp:229-241`) | S | H | no | game |
| 5 | B-018 (key repeat) | bug | partly: platform now reports repeats (`src/platform/src/window.cpp:298`, `Input::wasTyped`), but the list still reads `wasPressed` for Up/Down/PgUp/PgDn (`src/ui/src/column_list.cpp:178-185`) | S (switch to `wasTyped`) | H | no | ui |
| 6 | B-036 (`besideIn`) | bug | present: 8 neighbours, own tile excluded (`src/sim/src/logistics.cpp:72-80`); Remake: own tile + 4 orthogonal. Also used for warrior food (`:234`), check Remake uses the same route check there | S | H (M for the food use) | no | sim |
| 7 | B-019 | bug (UI) | present: description is a wrapped label (`src/menu/src/single_map_page.cpp:109-111`); a memo widget (`addMemo`, used in `campaigns_page.cpp:54`) and `[$BBGGRR]` colour tags (`src/ui/src/text_layout.cpp:76`) now exist | S | H | no | menu |
| 8 | B-059 | bug (UI) | present: `setKeyList` is called only in `src/menu/src/menu.cpp:84`, never in `LoadSidebar::open` (`src/menu/src/ingame_load.cpp:35`); campaigns memo part unchecked | S | M (arrow keys vs camera scroll must be checked) | no | menu (+game if the in-game tree needs it) |
| 9 | B-064 | bug | present: the camera clamps its centre to the map frame (`src/game/src/camera.cpp:41-49`), i.e. Remake's `zbLoose`; Remake's default is `zbFull` (`KM_GameSettings.pas:432`), which clamps the view edges by half the view size (`KM_Viewport.pas:213-229`). Minimap rectangle offset: likely the same cause, unverified | S-M | M | no if Remake default is followed (contract: Remake answer is default) | game |
| 10 | B-075 + B-033 (duplicates) | bug | present: `cropField` is set only by mission import (`src/content/src/mission_terrain.cpp:87`); `tileSurroundings` never sets it (`src/sim/src/passability.cpp:207-223`), and `walk_connect.cpp:122` builds from terrain alone. Field registry exists (`World::fieldAt`, `world.hpp:280`) | M (feed fields into passability + walk connect, recompute on field add/remove in `build_field.cpp`/`build_dig.cpp`) | M-H | no | sim |
| 11 | B-034 | bug | partly: step-aside still rejects any lock (`src/sim/src/unit_interaction.cpp:525`, `:706`), the site exit allows Fenced (`:744`); tree planting rejects any lock (`src/sim/src/tree_growth.cpp:99,115`). The `group_march.cpp` bullet is obsolete (file gone; marching uses lock passability) | S | M (which locks Remake allows per check needs a short look) | no | sim |
| 12 | B-037 | bug (import) | partly: barracks arms now import (`src/content/src/mission_terrain.cpp:329-341`); recipe-house input/output wares still skipped, and `UNIT_ADD_TO_LAST` has no handler (no match in `src/`) | M | H for wares, M for recruits | no | content, sim |
| 13 | B-021 (rest) | bug (UI) | partly: drop-list scroll bar done (`src/ui/src/widgets.cpp:998-1001`, `:372-393`); no keyboard navigation, empty state draws nothing (`widgets.cpp:950`), colour index across maps unchecked | S-M | M | no | ui, menu |
| 14 | B-072 | bug | unsure: barracks recruit icon is set (`src/game/src/house_panel.cpp:375`, `houses.json:25` worker recruit) and drawn (`src/ui/src/house_panel.cpp:478-481`); "inside the barracks" may mean the panel cell or a world sprite. Needs a repro | S once found | L | no | game or ui |
| 15 | B-070 | bug | unsure: a citizen gets a second "hand" layer from its own record (`src/game/src/unit_sprites.cpp:333-342`); a wrong hand action for the breeder is the first suspect, unverified | S once found | L | no | game (maybe sim snapshot) |
| 16 | B-031 (rest) | feature gap | partly: closed mark, hungry icon, site page, demolish confirm and woodcutter page exist (`src/ui/src/house_panel.cpp:78-87,353-401,536-548`); magnifier in build mode fixed (`src/game/src/game_input.cpp:982-986`, flags set only in `updateSelection` `:1003,:1015`). Left: town hall max-gold -/+ row (no command; max fixed in data, `house_types.hpp:143`) | M (command, save/hash, panel) | H | no (Remake behaviour) | sim, game, ui |
| 17 | F-164c | test gap | present: logistics-pass scenario not written; `units[].insideHouse` exists only as an expectation (`src/content/include/kr/content/scenario_file.hpp:335`), not as setup ([handover](../f164-occupancy-recon/fix-handover.md)) | M (setup vocabulary + measured scenario) | M-L (repro needs a one-tick race) | no | content, tests |
| 18 | B-076 | test gap | present: no test mentions `rulesInputs` (no match in `tests/`) | S | H | no | tests (content) |
| 19 | B-052 | tech-debt | present: `src/sim/src/world.cpp:100-102,137-139`; same pattern in `src/game/src/game_input.cpp:741`, `src/data/src/goal_sets.cpp:139` | S-M (data roles + loader) | H | no | data, sim, game |
| 20 | B-053 | tech-debt | present: `src/data/src/scenario_palette.cpp`, used by `content`, `game/shell.cpp` | S-M (move file, CMake) | H | no | data, content, game |
| 21 | K1 | doc/tech-debt | present: 50-80 bare-pointer comments ([survey](../comment-cleanup-recon/survey.md):23-40) | M (many files, few lines each) | H | small: whether save-version history tables stay (survey :27-30) | all modules, run alone |
| 22 | B-029 / B-069 | tech-debt | present: `kChopStillFrame` etc. in `src/sim/src/house_work.cpp:37-40,246`; rule constants in code | M (loader + data) | H | no | data, sim |
| 23 | B-002 | bug | present: `march_column_pass.json`, `march_mountain_detour.json` keep `knownBug` | M-L | L | no | sim |
| 24 | B-003 | bug | present (no repro in open field; `archer_retreat` passes) | M | L | no | sim, tests |
| 25 | B-032, B-028, B-035, B-038 | bug/fidelity, unobserved | present by text (no fix found: `deliver.cpp:86` Rethink loop unchanged; no street push rule) | M each | M | no | sim |
| 26 | B-040 | tech-debt mix | unsure (not checked in depth) | S each | M | no | game, sim, data |
| 27 | B-043, B-058, B-068, B-044 | test gaps | present: none of scenario list #11, #13-#20 found by keyword (`docs/design/scenario-tests.md:218-227`), some covered by C++ tests; B-043/B-058/B-068 need new vocabulary | M each | H | no | content, tests |
| 28 | B-027, B-062 | performance | present (not measured) | M | M | no | sim / render, game |
| 29 | B-067 | infra | present: no ccache in CMake or tools | S | H | already approved | cmake, tools |

## Delete candidates

- **B-060**: obsolete. `deviations.md` has no index table any more (no `|` rows; entries are anchored bullets, #62-64
  present at `docs/design/deviations.md:54-59`).
- **B-004**: resolved by pinning Remake. `archers_house_crowd.json` has no `knownBug` and expects Remake's behaviour
  (members under RangeMin 4 stand 20 ticks and drop the task, house unharmed; description at :3, checks :37-41).
- **B-005**: same. `archers_house_blocked.json` has no `knownBug` and expects the 20-tick stand then the end of the task
  (:3, :33-38). The 7-tick retry is now the data rule `walk.attackHouseRetry` for an ongoing march only
  (`src/sim/src/house_attack.cpp:57-67`).
- **B-017**: likely done for single player. Remake allows scroll and zoom keys on pause in SP
  (`KM_InterfaceGamePlay.pas:411-412`, `:3106`); ours keeps the camera running in the P pause
  (`src/game/src/match_screen.hpp:111-117`) and key scrolling when input is frozen (`src/game/src/game_input.cpp:148`).
  The MP lock (scroll blocked on pause unless speed changes are allowed, `:3107-3111`) belongs with phase 8.
- **B-025**: matches Remake. Remake's `AttemptExchange` never moves leftover In to Out when the amount reaches 0
  (`KM_HouseMarket.pas:258-273`); ours behaves the same (`src/sim/src/market.cpp:60-89`). Medium confidence: Remake's
  `SetWareOrder` path was not read.
- **B-033**: duplicate of B-075; keep one.
- **B-031, B-021, B-018, B-034, B-037**: shrink to the remainders named in the table (parts verified done).

## Owner decisions

- **B-001** woodcutter cutting point (feature; command, save, minimap right click): scheduling only, behaviour is
  Remake's. sim, game.
- **B-007** minimap alerts, beacons, colour mode, squad markers: which extras to adopt (#66). game, render.
- **B-008** fog transition variant: owner picks, then the F9-F11 panel goes (`src/game/src/match_screen.cpp:464-477`).
- **B-009** field fences, **B-010** animation smoothing, **B-011** UI scale (#16), **B-012** brightness: look
  decisions; B-012 needs research first.
- **B-020** single-map minimap preview and goal icons: look and scope (feature, M-L, menu + render).
- **B-023** roads in owner colour: needs a per-tile owner array with a save version bump (sim, M); direction call.
- **B-024** market flags, fires, horses; **B-030** workshop shelves: look, need sprite research.
- **B-056** warrior food retarget at pickup: small design first (debug duplicate-key guard).
- **B-065** (phase 12) and **B-066** (phase 8): already directed; no action before those phases.
- **B-051** unit state name / overlay: whether wanted.
- **K1**: keep or drop the save-version history comment tables.
- **B-064**: none needed if Remake's default (`zbFull`) is followed; ask only if the loose clamp was chosen on purpose.

## Evidence per item

Citations are inline in the table and lists above. Not checked: B-040 bullets, B-021 colour index, B-059 campaigns
memo part, B-073 click-to-camera, B-028/B-035/B-038 Remake details, scenario coverage of B-044 beyond file-name and
keyword search.
