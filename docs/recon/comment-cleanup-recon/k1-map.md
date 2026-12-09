# K1 map: bare reference comments

Scope: comments that are only a reference (link, document, ADR, slice or finding number) with no reason in words, per CLAUDE.md "Comments". Fix: restore the reason in words in place, or delete when there is no why. Comment-only edits; no behaviour change.

Checked against `main` at `7c73d1bc`. Survey lines have moved; the survey's "whole-line bare" list (14 entries) was checked line by line: 13 of them carry the reason in words on the line before or in the same sentence, so they are strip-only and are not K1 (listed below). The bare set is 7 entries.

## K1 entries

| # | path:line | verbatim comment | source for the reason | action |
|---|---|---|---|---|
| 1 | tests/game/game_speed_test.cpp:9 | `// Specification: docs/design/scenario-tests.md, E5.` | docs/design/scenario-tests.md `### E5. Prędkość gry` (line 128): F5-F8 select the speed through `nextSpeed`, time scaling and the speed limit. Restore: `// The F5..F8 speed keys and their scaling, as the scenario-tests spec E5 sets them.` | restore |
| 2 | tests/game/game_speed_test.cpp:26 | `// Specification: docs/design/scenario-tests.md, E6; docs/research/kam-remake/game-speed.md, section 4.` | scenario-tests.md `### E6. Wskaźnik prędkości` (line 145): the speed indicator in the panel. Restore: `// The time text of the speed indicator: HH:mm:ss from 10 ticks a second, as scenario-tests E6 sets it.` (game-speed.md section 4 not read; the implementer may read its heading, about 20 lines) | restore |
| 3 | tests/data/combat_rules_test.cpp:55 | `// Values: combat.md §5 and ADR-0011 pkt 17.` | The test name already says the reason: the r16397 fight constants with the ADR-0011 changes. combat.md section 5 (line 503) is the table of `assets_src/units/combat.json`. Restore: `// The fight constants of combat.json as Remake r16397 has them, with the deliberate changes of ADR-0011 point 17 (table in combat.md section 5).` | restore |
| 4 | tests/data/ware_distribution_test.cpp:22 | `// economy-g5-market-panel.md R1, research economy-g5-distribution.md section 1.` | Not read. The test name gives the topic (Remake's rationed pairs and defaults). Restore from economy-g5-market-panel.md R1: `// The rationed ware pairs and their defaults, as Remake's distribution sets them (economy-g5-market-panel.md R1).` Acceptable alternative: delete (the name carries the what; the source is kept by the design note). Implementer reads the R1 row, about 15 lines. | restore (or delete) |
| 5 | tests/data/work_plans_test.cpp:368 | `// economy-g3-deposits.md DP:18-29` | docs/research/kam-remake/economy-g3-deposits.md, rows DP:18-29 (not read here; the file is under docs/research, not docs/design): the mines' ore areas and steps. Restore: `// The mines' ore areas and steps as Remake's deposit table gives them (DP:18-29).` Implementer reads DP:18-29, about 12 lines. | restore |
| 6 | src/menu/src/options_page.cpp:101 | `// (1600).` (the comment is lines 100-101: `// The section is full at 768 px: the classic minimap takes the place of the last unused Remake row` / `// (1600).`) | Not verified what 1600 is (probably a Remake pixel or text id; not found in the reason). The reason is already on line 100. | delete `(1600).` from line 101; if the implementer verifies what 1600 names, restore that in words instead. |
| 7 | src/audio/include/kr/audio/spatial.hpp:25 | `// Remake's sound slots (docs/research/kam-remake/sound.md section 2).` (near-bare: names the constant, gives no why) | docs/research/kam-remake/sound.md section 2 "What plays when", line 50: "32 sound slots in total (S:12), no slot stealing"; line 55: attenuated sounds dropped at 3/4 of slots so slots stay free for menus and troops. Restore: `// Remake's 32 sound slots in total, with no stealing: the count the original plays under.` (the 3/4 and 1/2 rules are already on lines 45-47). | restore |

No entry needs more than a comment edit. Entry 4 and 5 touch a test file: the test's behaviour stays, only the comment text changes.

## Checked, not K1 (reason in words; the pointer is stripped in the strip slices)

These the survey listed as bare. Each has the reason in the same comment block:

- src/data/include/kr/data/house_dat.hpp:17 (reason on :16), map_elements.hpp:14 (reason on :13), unit_dat.hpp:17 (reason on :16)
- src/data/include/kr/data/house_types.hpp:135 (reason on :134), unit_types.hpp:114 (reason on :113)
- src/game/src/unit_sprites.cpp:234 (reason on :231-233), :327 (reason on :326)
- src/sim/src/house_work.cpp:28 (header block names what the file holds), :161 (reason on :160), :1009 (reason on :1008)
- src/sim/src/combat_fight.cpp:17 (header names melee and ranged actions), src/sim/src/unit_walk.cpp:19 (header names the unit phase), src/sim/src/unit_interaction.cpp:156 (reason on :153-155)
- src/content/include/kr/content/scenario_file.hpp:284 (reason on :283), src/sim/include/kr/sim/house.hpp:23 (reason on :22)
- src/sim/src/world_houses.cpp:296 `(F-164)`, src/content/src/mission_terrain.cpp:670 `54)` (reasons on the same comment), src/game/src/game_input.cpp:459 `(HP 1.1, 1.2, 1.4)` (reason on :458)
- tests/data/house_types_test.cpp:473 (reason on :471-472), tests/sim/house_attack_ranged_test.cpp:2 (reason on :1), tests/content/mission_ai_test.cpp:2 (reason on :1), tests/audio/spatial_test.cpp:2 (reason on :1)
- tests/sim/world_save_test.cpp:356 (the SaveVersion history line :355 has the words; strip only the ref)
- tests/render/house_build_steps_test.cpp:9 (reason on :8), tests/game/group_panel_test.cpp:2 (reason on :1)

Near-bare, lead-in rewrite (not K1; put with the strip slices): src/ai/include/kr/ai/classic_controller.hpp:24 (`ADR-0030 "Distances":` as subject), tests/ui/modal_test.cpp:2 (`in git history`, reason on :1).

Strip-only, history or finding ids that the survey missed: tests/content/hungry_walk_save_test.cpp:11 (`Slice 29:` prefix), tests/data/mission_script_test.cpp:267 (`(audit: parsers, finding 2)`).

Not a reference (survey false hits): src/sim/src/projectile.cpp:143 (`Q16.16`), src/sim/include/kr/sim/terrain.hpp:162 (`/ 10.`), src/data/src/minimap_settings.cpp:18 (`"#RRGGBB"`).

## Size (read / write lines)

One slice, K1 (sonnet). Reads: the 7 comment sites with 6 lines of context each, about 45 lines; source ranges the implementer reads: scenario-tests.md 128-160 (about 35), economy-g3-deposits.md DP:18-29 (about 12), economy-g5-market-panel.md R1 (about 15, optional if entry 4 is deleted), sound.md 50-55 (already in this map, not needed). Total read about 100 lines.
Writes: 7 sites, about 9 lines.
Fit: about 100 read + 9 write is far under the ~110k of work after the ~40k fixed; with the ~40k build/test cost the slice fits in one agent. No split.

Build: a comment-only change; the implementer still runs `tools/check.ps1` once (formatter, warning-free build, quick suite) before `done`.

## Survey corrections

- The "bare" count in the survey (50-80 lines) is an overestimate for the bare class; the bare class is 7 entries here. Most of the survey's bare-pointer entries are strip-only because the reason is on the same comment block.
- Entry 5 (`work_plans_test.cpp:368`) was in the survey's bare list. Entries 1-4 (`game_speed_test.cpp` x2, `combat_rules_test.cpp:55`, `ware_distribution_test.cpp:22`) and entry 6 (`options_page.cpp:101`) were not in it; the grep for label-led comments (`Specification:`, `Values:`) found the first four.
