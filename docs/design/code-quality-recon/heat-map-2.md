# Heat map rerun after the cleanup program (commit 27eb9d6)

Source: `tools/heat_map/heat_map.py` (lizard 1.26.1, same tool and settings as [heat-map.md](heat-map.md)), run on
detached checkouts of the report's base commit `773e081` and of `27eb9d6`, output in `$TEMP` (not in the repo). The
tool reads the full git history up to the checkout, so there is no separate window. NLOC is lizard's count over `src/`
(headers included, comments and blanks excluded); "lines" are raw `wc -l`. Matrix numbers stay heuristic (regex);
function and git numbers are exact. The base run reproduces the report (world.cpp 2220 NLOC, CCN 984, score 133824).

**Size.** Between the two commits `src/` went from 33985 to 33618 NLOC (-367, -1.1%) and from 56434 to 56841 raw lines
(+407, more header and comment lines). Files went from 244 to 270. Tests grew by 269 lines (`git diff --stat`, 25
files). Total CCN fell from 11900 to 11697.

| module | files | NLOC then | NLOC now | CCN then | CCN now |
|---|---|---|---|---|---|
| sim | 80 / 88 | 13096 | 13049 | 5011 | 5007 |
| data | 67 / 67 | 7989 | 6333 | 2777 | 2171 |
| game | 45 / 38 | 7550 | 4160 | 2486 | 1316 |
| content (new) | 0 / 25 | 0 | 4726 | 0 | 1581 |
| render | 23 / 23 | 2432 | 2432 | 696 | 692 |
| ui | 13 / 13 | 1889 | 1889 | 559 | 559 |
| core, platform, app | 16 / 16 | 1029 | 1029 | 371 | 371 |

`game` plus `data` plus `content` shrank from 15539 to 15219 NLOC; most of what left `game` and `data` is now
`content`. `sim` is unchanged in size (-47 NLOC): its split added 8 files, not fewer lines.

**Functions.** 2314 functions then, 2437 now (more, smaller). Thresholds are the tool's own.

| threshold | then | now |
|---|---|---|
| NLOC > 100 | 27 | 23 |
| CCN > 15 | 119 | 114 |
| CCN > 50 | 13 | 9 |
| params > 5 | 63 | 63 |

The two largest functions, `readExpect` (494 NLOC, CCN 172) and `readOrder` (429, CCN 172), are gone; their table
replacements are `expectTable` (241 NLOC, CCN 26) and a shorter order table. The rest of the top 8 by NLOC is
unchanged: `updateLogistics` 325 to 321, `HousePanel::apply` 313, `updateDeliver` 291 to 287 (CCN 131 both),
`housePanelModel` 263, `GameInput::updateUi` 254, `visitFields` 234 (now in `world_save.cpp`).

**15 largest files by NLOC.** Then: world.cpp 2220, scenario_file.cpp 1714, scenario.cpp 1000, house_work.cpp 934,
scenario_expect.cpp 872, game_input.cpp 822, group_order.cpp 817, application.cpp 737, unit_interaction.cpp 710,
mission_terrain.cpp 662, ui house_panel.cpp 640, house_types.cpp 579, widgets.cpp 549, work_plans.cpp 506,
unit_types.cpp 502. Now: house_work.cpp 929, group_order.cpp 817, game_input.cpp 806, world.cpp 805,
scenario_expect_table.cpp 796, unit_interaction.cpp 710, mission_terrain.cpp 662 (now in `content`), ui house_panel.cpp
640, house_types.cpp 604, widgets.cpp 549, work_plans.cpp 506, unit_types.cpp 503, terrain_appearance.cpp 489,
unit_sprites.cpp 485, world_houses.cpp 462. The largest file fell from 2220 to 929 NLOC. `world*.cpp` as a group went
from 4 files and 2887 NLOC (CCN 1155) to 9 files and 3116 NLOC (CCN 1248); the biggest of them is `world.cpp` at 805.

**Parallel work.** `git log --no-merges 773e081..27eb9d6 -- src` lists 22 commits: 20 `refactor(...)` (the program), one
`fix(sim)` (4908727, canonical command order, +11 lines) and one `docs(game)` comment fix (+1 -1). No feature commit
touched `src` in this range, so the whole change is program work. Refactor commits alone (`git show --numstat -- src`,
summed): +8011, -7595, net +416 raw lines; the other two net +11. The base-to-head diff of `src` is +6903 -6476. The raw
total grew while NLOC fell because the extracted files add headers and includes; the net NLOC drop is small.

**Hot spots, top 10 by score (commits times total CCN).** Scores of files created in the program restart from their
first commit (the tool uses `--no-renames`), so a split file scores low by construction; compare with the group sums
above, not only with the score.

| then | score | now | score |
|---|---|---|---|
| world.cpp | 133824 | world.cpp | 47664 |
| scenario_file.cpp | 18720 | game_input.cpp | 13254 |
| application.cpp | 16146 | group_order.cpp | 12390 |
| game_input.cpp | 13156 | house_work.cpp | 11682 |
| group_order.cpp | 12095 | unit.hpp | 11172 |
| unit.hpp | 11172 | unit_walk.cpp | 9680 |
| house_work.cpp | 10710 | application.cpp | 8715 |
| unit_walk.cpp | 9504 | unit_interaction.cpp | 7714 |
| scenario.cpp | 9483 | world.hpp | 6552 |
| scenario_expect.cpp | 8700 | house_types.cpp | 5000 |

Disappeared: `scenario_file.cpp`, `scenario.cpp`, `scenario_expect.cpp` (split into `content`, the largest piece
`scenario_expect_table.cpp` at CCN 243, one commit so far). Shrank: `world.cpp` (CCN 984 to 331, 136 to 144 commits, still
#1 on history), `application.cpp` (CCN 207 to 105; `command_line.cpp` CCN 73 and `startup_assets.cpp` CCN 27 carry
the rest). Moved: the `world.cpp` weight went to `world_check.cpp` (CCN 229), `world_save.cpp` (110), `world_houses.cpp`
(184), `world_commands.cpp` (99), `world_fields.cpp` (30); group CCN grew by 93, so the complexity is spread, not
removed. Unchanged: `game_input.cpp`, `group_order.cpp`, `house_work.cpp`, `unit.hpp`, `unit_walk.cpp`,
`unit_interaction.cpp` (same size, one to three commits more). New in the top 10: `world.hpp` (168 commits, CCN 39) and
`house_types.cpp` (CCN 200, rose from 190). `deliver.cpp` and `logistics.cpp` have the same CCN (132, 89).

**State access (heuristic).** The headline counts are identical: `World` 56 members, 31 written outside the class;
`House` 45 and 38; `Unit` 26 and 26. What changed:

- `m_logisticsDirty`: 12 writer files and 35 sites then, 1 file and 1 site now.
- `House::x/y` writers: 19 files (74 sites) to 13 (37); `Unit::action` 18 to 19 (67 sites both); `Unit::tile` 15 to 16;
  `Unit::task` 14 to 15; `House::type` 10 to 13. Members with 10 or more writer files: 10 then, 12 now.
- Members touched by exactly one file: 23 then, 14 now. Members with no writer: 32 both.
- Files touching 30 or more members: 7 then, 10 now. `world.cpp` 115 to 94 members; the checks, save visitor and
  house code that left it now rank next: `world_check.cpp` 59, `world_save.cpp` 54, `world_houses.cpp` 49.
- No system struct or per-role view appears in the numbers: the shared state still sits in `World`, `House` and
  `Unit`, accessed by the same number of members, so the matrix shows the cuts of steps 4 to 5 (file moves) but not
  yet the state ownership of steps 5 to 6.

**Duplicates and dependencies.** Duplicate rate was 1.68% (62 blocks) in the report; this rerun was not compared block
by block. Module count went from 8 to 9 (`content` added); the dependency graph is not measured by this tool.
