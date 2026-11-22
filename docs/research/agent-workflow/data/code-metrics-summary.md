# Code metrics

Repo `D:\Projekty\KamReimagined`; 384 C++ files under src/ and tests/.

## 1. Module sizes (files / total lines; code/comment/blank in CSV)

| module | public headers | impl | tests |
|---|---|---|---|
| app | - | 1 / 34 | - |
| core | 7 / 725 | 4 / 324 | 7 / 966 |
| data | 30 / 2901 | 30 / 7129 | 36 / 6187 |
| game | 20 / 1667 | 30 / 6393 | 29 / 6895 |
| platform | 4 / 322 | 2 / 676 | 2 / 216 |
| render | 11 / 1134 | 17 / 3219 | 14 / 3406 |
| sim | 38 / 4565 | 44 / 10532 | 43 / 13626 |
| ui | 4 / 551 | 4 / 1091 | 7 / 1372 |

Largest files per module (src only, total lines):

| module | top 3 |
|---|---|
| app | main.cpp 34 |
| core | archive.hpp 255, binary_stream.cpp 217, fixed.hpp 138 |
| data | scenario_file.cpp 974, unit_types.cpp 494, house_types.cpp 491 |
| game | application.cpp 888, mission_terrain.cpp 808, scenario.cpp 557 |
| platform | window.cpp 550, input.hpp 181, input.cpp 126 |
| render | ui_renderer.cpp 524, terrain_renderer.cpp 473, terrain_appearance.cpp 449 |
| sim | world.cpp 1494, world.hpp 962, group_order.cpp 957 |
| ui | widgets.cpp 501, text_layout.cpp 250, widgets.hpp 214 |

## 2. Fan-in / fan-out

Top 10 headers by fan-in (files including them, incl. tests):

| header | fan-in | fan-out | lines |
|---|---|---|---|
| src/sim/include/kr/sim/world.hpp | 82 | 26 | 962 |
| src/data/include/kr/data/terrain_kinds.hpp | 52 | 1 | 72 |
| src/data/include/kr/data/map_elements.hpp | 46 | 0 | 80 |
| src/data/include/kr/data/unit_types.hpp | 44 | 3 | 164 |
| src/data/include/kr/data/house_types.hpp | 40 | 4 | 146 |
| src/sim/include/kr/sim/terrain.hpp | 35 | 1 | 217 |
| src/data/include/kr/data/unit_dat.hpp | 31 | 1 | 122 |
| src/core/include/kr/core/random.hpp | 23 | 1 | 102 |
| src/sim/include/kr/sim/direction.hpp | 23 | 0 | 50 |
| src/core/include/kr/core/binary_stream.hpp | 21 | 1 | 118 |

Fan-out per module (project includes per src file):

| module | files | mean | max |
|---|---|---|---|
| app | 1 | 1.0 | 1 |
| core | 11 | 0.9 | 3 |
| data | 60 | 1.6 | 5 |
| game | 50 | 5.0 | 39 |
| platform | 6 | 0.7 | 2 |
| render | 28 | 2.8 | 9 |
| sim | 82 | 3.1 | 26 |
| ui | 8 | 2.5 | 6 |

## 3. Context cost (transitive project-header closure of each src .cpp)

| module | .cpp | mean files | median lines | mean lines | p90 lines | max lines | mean lines from other modules |
|---|---|---|---|---|---|---|---|
| app | 1 | 1.0 | 100 | 100 | 100 | 100 | 100 |
| core | 4 | 1.8 | 223 | 179 | 256 | 256 | 0 |
| data | 27 | 4.8 | 647 | 548 | 876 | 1127 | 57 |
| game | 24 | 48.1 | 7092 | 5852 | 9377 | 11249 | 5414 |
| platform | 2 | 2.0 | 239 | 239 | 297 | 297 | 0 |
| render | 13 | 13.5 | 1383 | 1217 | 1923 | 2637 | 769 |
| sim | 42 | 33.7 | 5932 | 4541 | 6086 | 6492 | 1414 |
| ui | 4 | 8.2 | 1087 | 925 | 1339 | 1339 | 582 |

Top 20 .cpp by closure lines (own file lines excluded):

| cpp | own | closure files | closure lines | other-module lines |
|---|---|---|---|---|
| src/game/src/application.cpp | 888 | 100 | 11249 | 9290 |
| src/game/src/game_input.cpp | 263 | 94 | 10918 | 9068 |
| src/game/src/game_ui.cpp | 204 | 76 | 9377 | 8574 |
| src/game/src/game_session.cpp | 138 | 76 | 9121 | 8042 |
| src/game/src/group_panel.cpp | 142 | 69 | 8663 | 8294 |
| src/game/src/group_march.cpp | 150 | 62 | 7867 | 7473 |
| src/sim/src/world.cpp | 1494 | 48 | 6492 | 2189 |
| src/game/src/scenario_expect.cpp | 462 | 59 | 7431 | 6941 |
| src/game/src/unit_sprites.cpp | 498 | 59 | 7365 | 7152 |
| src/game/src/scenario.cpp | 557 | 57 | 7285 | 6867 |
| src/game/src/mission_terrain.cpp | 808 | 54 | 6948 | 6561 |
| src/game/src/unit_pick.cpp | 69 | 59 | 7473 | 7181 |
| src/game/src/group_attack.cpp | 23 | 60 | 7497 | 7181 |
| src/game/src/mission_units.cpp | 423 | 54 | 6977 | 6635 |
| src/game/src/original_map.cpp | 270 | 55 | 7032 | 6645 |
| src/game/src/house_panel.cpp | 98 | 56 | 7152 | 7104 |
| src/game/src/world_assembly.cpp | 234 | 54 | 6910 | 6590 |
| src/sim/src/group_order.cpp | 957 | 47 | 6097 | 1748 |
| src/sim/src/unit_interaction.cpp | 919 | 44 | 5978 | 1748 |
| src/sim/src/house_work.cpp | 514 | 46 | 6034 | 1776 |

All 117 src .cpp: median closure 1617 lines, p90 7032, max 11249.

## 4. Size distribution

| files | src | tests |
|---|---|---|
| > 300 lines | 27 | 31 |
| > 600 lines | 8 | 8 |
| > 1000 lines | 1 | 3 |

Functions (brace-matched, src only, signature through closing brace):

1887 functions; over 50 lines: 79, over 100: 11, over 200: 0.

| module | functions | >50 | >100 | >200 | longest |
|---|---|---|---|---|---|
| app | 2 | 0 | 0 | 0 | 13 |
| core | 111 | 0 | 0 | 0 | 18 |
| data | 427 | 11 | 1 | 0 | 197 |
| game | 352 | 17 | 3 | 0 | 136 |
| platform | 63 | 3 | 0 | 0 | 63 |
| render | 181 | 5 | 0 | 0 | 63 |
| sim | 678 | 41 | 7 | 0 | 191 |
| ui | 73 | 2 | 0 | 0 | 76 |

Top 20 longest functions:

| function | file:line | lines |
|---|---|---|
| Parser::readExpect | src/data/src/scenario_file.cpp:623 | 197 |
| World::updateLogistics | src/sim/src/logistics.cpp:25 | 191 |
| World::visitFields | src/sim/src/world.cpp:1270 | 190 |
| World::updateFieldWork | src/sim/src/house_work.cpp:333 | 164 |
| World::updateDeliver | src/sim/src/deliver.cpp:32 | 163 |
| loadSimData | src/game/src/world_assembly.cpp:25 | 136 |
| parseCommandLine | src/game/src/application.cpp:679 | 128 |
| Pathfinder::findRoute | src/sim/src/pathfinder.cpp:145 | 117 |
| checkGroup | src/game/src/scenario_expect.cpp:93 | 112 |
| World::takeOrderFrom | src/sim/src/delivery_target.cpp:131 | 111 |
| World::destroyHouse | src/sim/src/world.cpp:982 | 110 |
| Parser::readOrder | src/data/src/scenario_file.cpp:371 | 99 |
| World::takeMemberOrder | src/sim/src/group_order.cpp:600 | 96 |
| World::updateHouseAttack | src/sim/src/house_attack.cpp:44 | 91 |
| World::planFieldWork | src/sim/src/house_work.cpp:171 | 91 |
| World::updateRangedHouseAttack | src/sim/src/house_attack.cpp:138 | 90 |
| buildScript | src/game/src/scenario.cpp:156 | 89 |
| World::updateUnit | src/sim/src/unit_walk.cpp:268 | 88 |
| World::followTarget | src/sim/src/group_order.cpp:776 | 87 |
| World::updateFight | src/sim/src/combat_fight.cpp:173 | 85 |

Top 10 largest src files:

| file | lines |
|---|---|
| src/sim/src/world.cpp | 1494 |
| src/data/src/scenario_file.cpp | 974 |
| src/sim/include/kr/sim/world.hpp | 962 |
| src/sim/src/group_order.cpp | 957 |
| src/sim/src/unit_interaction.cpp | 919 |
| src/game/src/application.cpp | 888 |
| src/game/src/mission_terrain.cpp | 808 |
| src/sim/include/kr/sim/unit.hpp | 742 |
| src/game/src/scenario.cpp | 557 |
| src/platform/src/window.cpp | 550 |

## 5. Git history of src/ and tests/

345 commits touch src/ (of 498 touching src/ or tests/).

feat/fix commits touching src/: 312. Files per commit (src only): median 4, mean 4.7, p90 9, max 17; src+tests: median 6, mean 6.4, p90 12.

| files per commit | src files | src+test files |
|---|---|---|
| 1 | 36 | 20 |
| 2 | 56 | 25 |
| 3 | 47 | 45 |
| 4-5 | 62 | 61 |
| 6-10 | 92 | 109 |
| 11-20 | 19 | 51 |
| 21+ | 0 | 1 |

feat/fix commits spanning more than one src module: 68 of 312.

| module | feat/fix commits touching it | median src files in them |
|---|---|---|
| (other) | 5 | 8 |
| app | 14 | 6 |
| core | 6 | 4 |
| data | 52 | 4 |
| game | 105 | 5 |
| platform | 9 | 3 |
| render | 27 | 5 |
| sim | 161 | 5 |
| ui | 15 | 4 |

Top 30 co-changed src file pairs (only files still existing; commits with more than 30 src files skipped):

| file a | file b | commits |
|---|---|---|
| src/sim/include/kr/sim/world.hpp | src/sim/src/world.cpp | 57 |
| src/sim/include/kr/sim/world.hpp | src/sim/src/unit_walk.cpp | 40 |
| src/sim/include/kr/sim/unit.hpp | src/sim/include/kr/sim/world.hpp | 39 |
| src/sim/include/kr/sim/world.hpp | src/sim/include/kr/sim/world_save.hpp | 32 |
| src/sim/include/kr/sim/world_save.hpp | src/sim/src/world.cpp | 29 |
| src/sim/include/kr/sim/unit.hpp | src/sim/src/unit_walk.cpp | 28 |
| src/sim/include/kr/sim/world.hpp | src/sim/src/group_order.cpp | 28 |
| src/sim/include/kr/sim/unit.hpp | src/sim/src/world.cpp | 25 |
| src/sim/include/kr/sim/unit.hpp | src/sim/include/kr/sim/world_save.hpp | 19 |
| src/sim/src/unit_walk.cpp | src/sim/src/world.cpp | 18 |
| src/sim/include/kr/sim/world.hpp | src/sim/src/unit_interaction.cpp | 17 |
| src/game/include/kr/game/original_map.hpp | src/game/src/original_map.cpp | 16 |
| src/game/src/game_input.cpp | src/game/src/game_input.hpp | 16 |
| src/game/include/kr/game/application.hpp | src/game/src/application.cpp | 15 |
| src/sim/include/kr/sim/group.hpp | src/sim/src/group_order.cpp | 15 |
| src/sim/src/group_order.cpp | src/sim/src/world.cpp | 15 |
| src/sim/src/unit_interaction.cpp | src/sim/src/unit_walk.cpp | 14 |
| src/sim/include/kr/sim/unit.hpp | src/sim/src/unit_interaction.cpp | 14 |
| src/sim/include/kr/sim/world_save.hpp | src/sim/src/unit_walk.cpp | 13 |
| src/sim/include/kr/sim/unit.hpp | src/sim/src/group_order.cpp | 13 |
| src/game/src/application.cpp | src/game/src/game_input.cpp | 12 |
| src/game/src/application.cpp | src/game/src/game_input.hpp | 12 |
| src/sim/include/kr/sim/group.hpp | src/sim/include/kr/sim/world.hpp | 12 |
| src/sim/include/kr/sim/unit.hpp | src/sim/src/unit.cpp | 12 |
| src/sim/include/kr/sim/world.hpp | src/sim/src/unit.cpp | 12 |
| src/sim/include/kr/sim/group.hpp | src/sim/src/world.cpp | 12 |
| src/sim/include/kr/sim/rng_domain.hpp | src/sim/include/kr/sim/world.hpp | 11 |
| src/sim/include/kr/sim/world.hpp | src/sim/src/unit_death.cpp | 11 |
| src/sim/include/kr/sim/world.hpp | src/sim/include/kr/sim/world_event.hpp | 11 |
| src/sim/src/group_order.cpp | src/sim/src/unit_walk.cpp | 11 |

Top 20 hotspots (commits touching the file x current lines):

| file | changes | lines | score |
|---|---|---|---|
| src/sim/src/world.cpp | 79 | 1494 | 118026 |
| src/sim/include/kr/sim/world.hpp | 101 | 962 | 97162 |
| src/game/src/application.cpp | 66 | 888 | 58608 |
| src/sim/include/kr/sim/unit.hpp | 52 | 742 | 38584 |
| src/sim/src/group_order.cpp | 40 | 957 | 38280 |
| src/sim/src/unit_interaction.cpp | 29 | 919 | 26651 |
| src/sim/src/unit_walk.cpp | 45 | 459 | 20655 |
| src/game/src/mission_terrain.cpp | 11 | 808 | 8888 |
| src/render/src/terrain_renderer.cpp | 13 | 473 | 6149 |
| src/data/src/scenario_file.cpp | 6 | 974 | 5844 |
| src/platform/src/window.cpp | 10 | 550 | 5500 |
| src/game/src/unit_sprites.cpp | 11 | 498 | 5478 |
| src/sim/src/house_work.cpp | 10 | 514 | 5140 |
| src/data/src/house_types.cpp | 10 | 491 | 4910 |
| src/render/src/terrain_shaders.hpp | 14 | 339 | 4746 |
| src/game/src/game_input.cpp | 18 | 263 | 4734 |
| src/game/src/original_map.cpp | 17 | 270 | 4590 |
| src/game/include/kr/game/original_map.hpp | 17 | 232 | 3944 |
| src/data/src/unit_types.cpp | 7 | 494 | 3458 |
| src/sim/src/combat_fight.cpp | 12 | 288 | 3456 |

Commits touching src/, last 30 days vs earlier:

| period | commits | feat/fix | mean src files | src lines changed |
|---|---|---|---|---|
| last 30 days | 345 | 312 | 4.8 | 63542 |
| earlier | 0 | 0 | - | 0 |

## 6. Interface documentation

| module | headers | named in docs | named outside sessions | best doc (headers named) | decls doc-commented | comment ratio |
|---|---|---|---|---|---|---|
| core | 7 | 4 | 4 | docs/archive/recon/combat-recon/c5a-code-map.md (4) | 44/111 = 0.40 | 0.20 |
| data | 30 | 17 | 17 | docs/archive/recon/economy-recon/code-inventory.md (5) | 158/368 = 0.43 | 0.24 |
| game | 20 | 16 | 12 | docs/archive/recon/economy-recon/g1-code-map-data-ui.md (5) | 123/165 = 0.75 | 0.29 |
| platform | 4 | 1 | 0 | - (0) | 24/59 = 0.41 | 0.20 |
| render | 11 | 6 | 6 | docs/archive/recon/combat-recon/c12b-code-map.md (2) | 96/145 = 0.66 | 0.31 |
| sim | 38 | 35 | 31 | docs/archive/recon/economy-recon/g2-3-placement-map.md (11) | 347/482 = 0.72 | 0.31 |
| ui | 4 | 4 | 2 | docs/archive/recon/combat-recon/c11b-code-map.md (2) | 36/70 = 0.51 | 0.21 |

## Heuristic limits

- Lines: code = any non-comment character on the line; comment = comment only; blank = rest. Raw strings and digit
  separators are handled approximately.
- Include resolution: quoted/angle includes that resolve to a file under `src/` or `tests/` (`kr/<m>/...`, relative to
  the including file, or to the module's `src/` or `include/`); anything else (std, third party) is ignored. Closure
  ignores `#if` conditions, so conditional includes count. Closure is headers only, the `.cpp` itself is excluded
  (`own_plus_closure_lines` adds it).
- Declarations/functions come from a brace-matching scanner over comment- and string-stripped text, not a parser.
  Constructors with brace-init lists, macros that look like functions, and lambdas at namespace scope can be
  misclassified. Function length runs from the first signature line (incl. `template<...>`) to the closing brace.
- Doc coverage counts public classes/structs/enums and public functions/methods (private/protected sections and
  `detail`/anonymous namespaces skipped; `= default`/`= delete` skipped). A declaration is documented when the line
  right above it is comment-only, or it has a trailing comment. Trivial one-line accessors count as undocumented, so the
  ratio understates documentation of the non-trivial API.
- Git: `--no-renames`, so a rename shows as delete plus add; hotspots use only files that still exist. Co-change pairs
  cover src files only. "Last 30 days" is relative to the wall clock at run time.
- Docs coverage: a header counts as described when its file name appears as a word in some `docs/**/*.md`; a generic
  name (e.g. `types.hpp`) can match unrelated text, and a mention is not proof of a real description.

