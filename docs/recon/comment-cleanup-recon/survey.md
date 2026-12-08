# Comment-rule survey (src, tests, tools)

Rule: CLAUDE.md `**Comments.**` paragraph (line 48-52): every comment self-contained, the reason in words; a doc link only
after a long reason, never in place of it; no slice, session, review-finding or ADR numbers, no "changed in".

## Method and limits

Grep over `src/ tests/ tools/` (`.cpp .hpp .txt .cmake`), comment lines only (`//`, `/*`, leading `*`, `#`), pattern:
`ADR-?\d{2,4} | session \d | [SGABF]\d+(-S\d+)? | [A-Z]-\d{2,3} | docs/ | \w+\.md`. Result: **1597 hit lines in 406 files**
(a first, code-wide pass gave 1720; the 123 extra were code identifiers, so the comment-only figure is used).
Counts are lines, not comments; a wrapped comment whose reference falls on a continuation line counts once.

Not caught (a fixer should re-grep after the slice): references split across a line break ("ADR-" / "0030"), bare
"pkt N" / "point N" / "§N" after the ADR was stripped, finding ids with other shapes (`F7`, `K1`, `T5`, `R4`, `E14`,
`G6`, `S1b`, `S2c T2` appear as tails of `economy-*.md` or ADR citations and go with them), and JSON/data files
(not in scope). Format strings and test names were not separately excluded: spot checks found no false positives in the
comment-only pass; test `TEST_CASE` names are not comments and are not counted.

## Kinds of hit (all verified by sampling, shares are estimates)

- Reason plus pointer, strip only: about 90 %. Typical: `// Ticks of a step ..., from its stats and movement.json (ADR-0009 pkt 1). A type without an entry ...`
  (src/sim/include/kr/sim/unit.hpp:41). The words stay, the parenthesis goes (check the sentence still reads).
- Bare or near-bare pointer (the comment is only a reference, or the reference carries the why): about 3-5 %, i.e. 50-80 lines.
  Whole-line bare pointers found by grep: 14 (list below). Near-bare: `ADR-NNNN "Section"` standing as the subject
  of a sentence, e.g. src/ai/include/kr/ai/classic_controller.hpp:24 (`// ADR-0030 "Distances": a tile is within ...`);
  usually the sentence continues with the rule, so it is strip-and-reread, not doc lookup.
- Version-history comments, a rewrite rather than a strip: the SaveVersion tables in tests/sim/world_save_test.cpp:277-284
  (and further), each line "what v2..vN added (ADR-0011 pkt 3)". The words describe the change; this is history by nature
  ("changed in"). Owner/orchestrator should decide: keep as a description of the field set, ADR dropped.
  src/content/include/kr/content/save_file.hpp:23 is the same kind (`2: AI controller parts (ADR-0030), 3: map path ...`).
- Doc-name citations without ADR (`economy-g3-production.md F1`, `combat.md E14`, `house-placement.md §6.1`): very common in
  sim, content, data, game; counted in the hits above. They are "doc link as addition" only when a reason precedes them;
  most do, strip the parenthesis.

Bare-pointer lines (the ones that need the reason recovered, or deleting):
- src/data/include/kr/data/house_dat.hpp:17, map_elements.hpp:14, unit_dat.hpp:17 (`// docs/research/kam-remake/sprites-*.md §N.`)
- src/data/include/kr/data/house_types.hpp:132, unit_types.hpp:111; src/game/src/unit_sprites.cpp:225, :314
- src/sim/src/house_work.cpp:28; src/content/include/kr/content/scenario_file.hpp:284
- tests/data/house_types_test.cpp:455, work_plans_test.cpp:368 (`economy-g3-deposits.md DP:18-29`),
  tests/sim/house_attack_ranged_test.cpp:2, tests/content/mission_ai_test.cpp:2, tests/sim/world_save_test.cpp:356

## Per module

Lines = offending hit lines (src + tests). Strip = reason plus pointer. Bare = pointer-only or pointer-carries-reason.
Fixer effort: read about 6 lines of context per hit (the hit plus its comment block), rewrite 1-3 lines; strip-only hit
about 300-400 tokens all in, bare hit 1.5-3k (doc section read) if the reason must be recovered.

| Module | src | tests | Total | Strip | Bare | Lines read / written (est.) |
|---|---|---|---|---|---|---|
| sim (headers 461, src 274) | 735 | 258 (+2 support) | ~995 | ~950 | ~15 + save-version tables | 6000 / 2500 |
| game | 128 | 32 | 160 | ~155 | 3 | 1000 / 400 |
| data | 89 | 53 | 142 | ~135 | 7 | 900 / 350 |
| content | 83 | 47 | 130 | ~125 | 5 | 800 / 330 |
| render | 42 | 11 | 53 | ~52 | 1 | 330 / 130 |
| ui | 35 | 18 | 53 | ~52 | 1 | 330 / 130 |
| ai | 12 | 5 | 17 | 17 | 0 | 110 / 45 |
| menu | 17 | 0 | 17 | 17 | 0 | 110 / 45 |
| audio | 7 | 4 | 11 | 11 | 0 | 70 / 30 |
| tools (asset_import, market_ratios, ai_boundary cmake) | 15 | 1 | 16 | 16 | 0 | 100 / 40 |
| app (CMake) + src/CMakeLists | 4 | 0 | 4 | 4 | 0 | 25 / 10 |
| core | 2 | 0 | 2 | 2 | 0 | 12 / 5 |
| platform | 1 | 0 | 1 | 1 | 0 | 6 / 3 |
| **Total** | | | **~1597** | | | |

Heaviest files: tests/sim/world_save_test.cpp 79, src/sim/include/kr/sim/world.hpp 171, unit.hpp 77, command.hpp 27,
house.hpp 27, world_event.hpp 24, rng_domain.hpp 21, group_order.cpp 23, tests/sim/group_order_test.cpp 25,
src/content/include/kr/content/original_map.hpp 19, house_work.cpp 19, world.cpp 18.

## Representative examples

1. src/sim/include/kr/sim/world.hpp:54 - `// One entry of the field registry (ADR-0018 point 10, economy-g2-construction.md F7): tile index` (reason plus two pointers, strip).
2. src/sim/include/kr/sim/world.hpp:71 - `... applied at the end of the next tick, in enqueue order (ADR-0002, point 3)` (strip).
3. src/sim/include/kr/sim/unit.hpp:44 - `// movement.json \`animal\` (ADR-0009 pkt 9). The zero default (no data) leaves animals standing.` (strip, keep the words).
4. src/ai/include/kr/ai/classic_controller.hpp:57 - `// ADR-0030 S1b, in KaM Remake's order: frees the positions ...` (slice id as prefix, strip the prefix).
5. src/ai/include/kr/ai/classic_controller.hpp:24 - `// ADR-0030 "Distances": a tile is within ...` (pointer as subject, rewrite the lead-in).
6. src/content/include/kr/content/scenario_file.hpp:569 - `... every player's \`!CLEAR_UP\` of the whole map (ADR-0029 S7)` (slice id, strip).
7. src/data/include/kr/data/house_dat.hpp:17 - `// docs/research/kam-remake/sprites-houses.md §1.` (bare, recover reason or delete).
8. src/audio/include/kr/audio/spatial.hpp:25 - `// Remake's sound slots (docs/research/kam-remake/sound.md section 2).` (nearly bare; the table below carries the facts).
9. tests/sim/world_save_test.cpp:279 - `// movement mode, slot reservations, depart tick, lanes (ADR-0012)` (SaveVersion history table; see above).
10. tests/sim/world_save_test.cpp:128 - `// ADR-0025's import of a Remake ADD_LOST_GOAL: hand 0 survives ...` (ADR as subject, rewrite to "The import of ...").
11. src/content/src/match_assembly.cpp:100 - `// Only the local hand is human (ADR-0030 S1a): asked for by --hand ...` (slice id, strip).

## Recommended slices (one module or part of one; sonnet, 150k, ~40k fixed, ~110k for work)

Capacity: about 150-200 strip-only hits, fewer if bare pointers dominate. Order independent; each slice ends with the
build and quick suite plus a re-grep of the pattern over its files. Do the rewrite of CMake comments with the code.

| Slice | Scope | Hits | Note |
|---|---|---|---|
| C1 | sim headers: world.hpp, world_event.hpp, rng_domain.hpp | 216 | mostly strip; largest files, edit by block |
| C2 | all other src/sim/include headers (unit, house, command, fog, terrain, combat_policy, ...) | 245 | unit.hpp and command.hpp are repetitive |
| C3 | src/sim/src: build_*, citizen_home, deliver*, delivery_target, animal_steer, barracks, abandon_walk | 91 | |
| C4 | src/sim/src: the rest (group_order, house_work, world*, logistics*, projectile, school, unit_*, ...) | 183 | |
| C5 | tests/sim except world_save_test, plus tests/support | 181 | |
| C6 | tests/sim/world_save_test.cpp + core, platform, app/CMake, tools, tests/asset_import | ~105 | owner call on SaveVersion table wording first |
| C7 | content (src + tests) | 130 | original_map.hpp has the most |
| C8 | data (src + tests) | 142 | contains 7 bare pointers |
| C9 | game (src + tests) | 160 | |
| C10 | render + ui + menu (src + tests) | 123 | |
| C11 | ai + audio (src + tests) | 28 | small; can merge into C10 or C6 if sizes allow |

Comment-only changes cannot alter behaviour, so the risk is formatting: clang-format may re-wrap lines after strips, and
`-Werror` is unaffected. Run the formatter on touched files.

## Not verified

Exact bare-pointer count (estimated from patterns and sampling, not read line by line); the share of hits that are
history in meaning rather than only in form; references split across lines.
