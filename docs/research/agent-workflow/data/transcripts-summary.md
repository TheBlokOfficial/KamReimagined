# Agent usage summary

Sessions 61, agents 515, counted requests 13543. Total cost $562.87 at the prices in pricing.json.

## Cost by token kind

| kind | cost $ | share |
|---|---|---|
| fresh | 0.09 | 0.0% |
| cache_write | 184.03 | 32.7% |
| cache_read | 202.16 | 35.9% |
| output | 176.59 | 31.4% |

Input side (carried context) 68.6%, output (work) 31.4%.

## Sum check

Measured input-side cost $386.28, attributed by the block model $384.98, discrepancy -0.34% (the difference is booked as `cache_miss_residual`).

Largest per-agent discrepancies (agents above $0.05 input cost):

| rel | session | agent | type | measured $ | attributed $ |
|---|---|---|---|---|---|
| 29.4% | acac754a | a61d181a61 | stack:doc-writer | 3.13 | 2.21 |
| 21.4% | 69455c91 | abe0a1452a | stack:researcher | 0.46 | 0.36 |
| 20.6% | 3fe3b434 | ae7ea936c0 | stack:implementer | 0.77 | 0.61 |
| 0.7% | c9b4bed8 | main | main | 1.68 | 1.67 |
| 0.5% | 6de94ffa | main | main | 2.37 | 2.36 |

## Cost by category (input side attributed, plus output)

| category | tokens introduced | cost $ | share of total |
|---|---|---|---|
| start_overhead | 8,472,599 | 78.27 | 13.9% |
| read_docs | 4,544,961 | 42.80 | 7.6% |
| assistant_text_thinking | 5,657,739 | 41.76 | 7.4% |
| grep_glob | 5,252,927 | 37.21 | 6.6% |
| read_src_other | 3,820,590 | 29.77 | 5.3% |
| read_claude_cfg | 3,018,375 | 29.33 | 5.2% |
| assistant_tool_use_input | 2,254,667 | 19.66 | 3.5% |
| read_src_headers | 2,415,164 | 19.62 | 3.5% |
| assistant_edit_write_input | 2,924,396 | 18.31 | 3.3% |
| read_tests | 1,718,909 | 13.22 | 2.3% |
| subagent_return | 857,632 | 11.98 | 2.1% |
| system_reminders_hooks | 1,249,856 | 11.41 | 2.0% |
| shell_git | 1,224,752 | 10.54 | 1.9% |
| read_remake_ref | 1,474,717 | 8.51 | 1.5% |
| shell_build_test | 557,222 | 3.01 | 0.5% |
| edit_write_result | 322,391 | 2.27 | 0.4% |
| shell_other | 314,645 | 2.26 | 0.4% |
| read_other | 268,115 | 1.69 | 0.3% |
| inherited_history | 388,517 | 1.66 | 0.3% |
| cache_miss_residual | 0 | 1.30 | 0.2% |
| skill_load | 79,893 | 0.87 | 0.2% |
| user_message | 41,886 | 0.51 | 0.1% |
| tool_other | 29,887 | 0.31 | 0.1% |
| read_game_install | 3,899 | 0.02 | 0.0% |
| output (work) |  | 176.59 | 31.4% |

## Cost by agent type

| type | agents | requests | cost $ | share | output share |
|---|---|---|---|---|---|
| main | 61 | 2856 | 173.97 | 30.9% | 25.1% |
| stack:implementer | 131 | 4262 | 161.76 | 28.7% | 33.4% |
| heliotrop:implementer | 98 | 2880 | 98.22 | 17.5% | 34.4% |
| stack:researcher | 72 | 1253 | 44.19 | 7.9% | 33.6% |
| stack:reviewer | 38 | 757 | 35.33 | 6.3% | 37.9% |
| heliotrop:researcher | 53 | 660 | 19.07 | 3.4% | 30.2% |
| stack:test-writer | 15 | 265 | 8.79 | 1.6% | 34.6% |
| unknown | 8 | 239 | 8.14 | 1.4% | 34.8% |
| stack:doc-writer | 6 | 118 | 7.76 | 1.4% | 36.3% |
| heliotrop:reviewer | 3 | 47 | 2.75 | 0.5% | 40.6% |
| heliotrop:doc-writer | 17 | 124 | 1.77 | 0.3% | 41.6% |
| general-purpose | 1 | 2 | 0.73 | 0.1% | 56.1% |
| stack:verifier | 11 | 77 | 0.39 | 0.1% | 21.1% |
| claude-code-guide | 1 | 3 | 0.01 | 0.0% | 34.9% |

## Cost by model

| model | requests | cost $ | share | output share |
|---|---|---|---|---|
| claude-opus-5-5 | 8652 | 416.80 | 74.0% | 31.2% |
| claude-sonnet-5-5 | 4659 | 145.56 | 25.9% | 31.8% |
| claude-haiku-5-5 | 232 | 0.50 | 0.1% | 48.5% |

## Duplicate reads

|  | tokens | attributed cost $ | share of Read cost |
|---|---|---|---|
| all Read results | 17,264,731 | 144.95 | 100.0% |
| re-read, same agent | 2,917,211 | 20.71 | 14.3% |
| re-read, path read earlier by another agent | 7,582,623 | 61.67 | 42.5% |
| of which exact repeat (same offset/limit, same agent) | 127,578 | 1.16 | 0.8% |

Duplicate reads (either kind) are 56.8% of Read cost and 14.6% of total cost.

## Share of cost before the first Edit/Write

| agent type (with edits) | agents | cost share before first edit | avg requests before |
|---|---|---|---|
| main | 59 | 28.7% | 12.2 |
| stack:implementer | 122 | 42.3% | 14.3 |
| heliotrop:implementer | 84 | 43.4% | 14.6 |
| stack:researcher | 59 | 70.2% | 15.6 |
| heliotrop:researcher | 32 | 75.8% | 12.0 |
| stack:test-writer | 15 | 48.2% | 8.1 |
| stack:reviewer | 6 | 80.0% | 15.7 |
| unknown | 7 | 51.9% | 17.0 |
| stack:doc-writer | 6 | 48.1% | 14.2 |
| heliotrop:reviewer | 3 | 70.5% | 13.7 |
| heliotrop:doc-writer | 17 | 37.9% | 3.6 |
| general-purpose | 1 | 0.0% | 0.0 |

All agents with edits: 42.0%. Subagents only: 48.8%.

## Top files by attributed read cost

| path | reads | agents | sessions | tokens | cost $ |
|---|---|---|---|---|---|
| d:/projekty/kamreimagined/.claude/project.md | 312 | 309 | 39 | 2,239,947 | 19.61 |
| d:/projekty/kamreimagined/src/sim/include/kr/sim/world.hpp | 226 | 136 | 45 | 505,371 | 4.58 |
| d:/projekty/kamreimagined/src/sim/src/world.cpp | 333 | 126 | 32 | 478,856 | 3.93 |
| d:/projekty/kamreimagined/src/sim/include/kr/sim/unit.hpp | 194 | 127 | 40 | 442,725 | 3.87 |
| d:/projekty/kamreimagined/docs/roadmap.md | 88 | 73 | 56 | 330,663 | 3.86 |
| d:/projekty/kamreimagined/src/sim/src/group_order.cpp | 205 | 77 | 22 | 402,858 | 3.12 |
| d:/projekty/kamreimagined/src/sim/src/unit_walk.cpp | 169 | 118 | 35 | 337,449 | 2.92 |
| d:/projekty/kamreimagined/.claude/heliotrop/contract.md | 81 | 81 | 14 | 295,685 | 2.85 |
| d:/projekty/kamreimagined/src/sim/src/unit_interaction.cpp | 130 | 62 | 22 | 298,028 | 2.51 |
| d:/projekty/kamreimagined/tests/sim/world_save_test.cpp | 143 | 76 | 25 | 296,840 | 2.43 |
| d:/projekty/kamreimagined/docs/design/combat.md | 97 | 64 | 15 | 217,581 | 1.85 |
| d:/projekty/kamreimagined/src/game/src/application.cpp | 116 | 61 | 26 | 254,977 | 1.84 |
| d:/projekty/kamreimagined/docs/decisions/0011-combat.md | 103 | 65 | 18 | 200,146 | 1.78 |
| d:/projekty/kamreimagined/docs/research/kam-remake/unit-walk.md | 38 | 26 | 7 | 149,641 | 1.50 |
| d:/projekty/kamreimagined/docs/decisions/0010-in-game-ui.md | 38 | 35 | 7 | 147,683 | 1.48 |
| d:/projekty/kamreimagined/docs/archive/reviews/movement.md | 53 | 30 | 7 | 106,685 | 1.22 |
| d:/projekty/kamreimagined/tests/sim/group_order_test.cpp | 64 | 35 | 20 | 140,610 | 1.16 |
| d:/projekty/kamreimagined/tests/data/scenarios/readme.md | 22 | 18 | 8 | 139,973 | 1.15 |
| d:/projekty/kamreimagined/docs/research/kam-remake/gui-selection-orders.md | 21 | 13 | 6 | 91,352 | 0.97 |
| d:/projekty/kamreimagined/src/game/src/mission_terrain.cpp | 40 | 24 | 14 | 117,431 | 0.90 |

## Per-session trend

| date | session | title | agents | requests | cost $ | output | start overhead | reads | dup reads |
|---|---|---|---|---|---|---|---|---|---|
| 2026-10-21 | a4c6a201 | Sesja 16 | 11 | 346 | 14.71 | 27.7% | 11.7% | 26.2% | 15.6% |
| 2026-10-21 | a6fa7b22 | Sesja 17 — mniejszy wycinek | 5 | 123 | 5.15 | 29.5% | 17.3% | 25.5% | 11.8% |
| 2026-10-22 | 7fcaaf2b | Sesja 18 | 13 | 405 | 18.97 | 30.9% | 11.6% | 28.2% | 19.4% |
| 2026-10-22 | 2f2004b4 | Sesja 19 | 10 | 275 | 12.47 | 28.7% | 12.5% | 32.4% | 23.0% |
| 2026-10-22 | a97e7991 | Sesja 20 | 12 | 272 | 10.18 | 31.0% | 15.1% | 23.3% | 12.6% |
| 2026-10-22 | f6e4d928 | Sesja 20 | 1 | 0 | 0.00 | - | - | - | - |
| 2026-10-22 | 378d5d1f | Sesja 20: Wersjonowanie zapisu świata | 9 | 184 | 7.04 | 30.1% | 18.3% | 22.6% | 8.6% |
| 2026-10-22 | 7528b750 | Sesja 22 | 10 | 277 | 15.39 | 29.1% | 9.1% | 35.3% | 16.7% |
| 2026-10-22 | 3fe3b434 | Sesja 23 | 14 | 375 | 16.38 | 32.2% | 11.9% | 23.8% | 9.5% |
| 2026-10-22 | e43f37ed | Sesja 24. Ruszaj | 12 | 400 | 16.26 | 29.1% | 11.7% | 27.5% | 15.1% |
| 2026-10-23 | f89c6c7f | Sesja 25. Ruszaj | 3 | 45 | 1.83 | 22.5% | 26.7% | 26.1% | 5.7% |
| 2026-10-23 | 7eaaf42e | Sesja 25. Ruszaj | 1 | 2 | 0.07 | 11.4% | 0.0% | 0.0% | 0.0% |
| 2026-10-23 | 9fd2b5bd | Sesja 25. Ruszaj | 12 | 389 | 15.69 | 26.6% | 6.3% | 25.0% | 18.6% |
| 2026-10-23 | 47055298 | Sesja 26 roadmapa | 3 | 104 | 4.66 | 28.7% | 16.1% | 28.0% | 4.7% |
| 2026-10-23 | ec160e03 | Sesja 27. Ruszaj | 8 | 228 | 9.67 | 27.9% | 17.7% | 21.5% | 9.8% |
| 2026-10-24 | acac754a | Plan sektora walki | 10 | 253 | 19.16 | 37.8% | 7.6% | 27.6% | 14.1% |
| 2026-10-24 | 532edfd2 | Implementacja walki | 13 | 276 | 10.91 | 27.7% | 13.2% | 31.3% | 13.9% |
| 2026-10-24 | 91ce93fb | Flow sector estimation | 16 | 540 | 25.80 | 36.1% | 12.2% | 18.0% | 12.3% |
| 2026-10-25 | c9b4bed8 | Walka, część 2 | 1 | 31 | 2.09 | 19.8% | 24.3% | 35.8% | 2.1% |
| 2026-10-25 | 9b8492de | Walka, część 2 | 9 | 283 | 12.31 | 33.0% | 12.3% | 28.4% | 19.2% |
| 2026-10-25 | f6060e66 | Walka, część 3 | 7 | 227 | 9.24 | 30.6% | 12.9% | 31.7% | 21.0% |
| 2026-10-25 | 85dece70 | Walka, część 4 | 5 | 135 | 5.62 | 29.0% | 13.2% | 37.6% | 21.3% |
| 2026-10-27 | 6b87e4ae | Walka, część 5 | 5 | 227 | 10.99 | 29.7% | 11.9% | 28.1% | 15.8% |
| 2026-10-27 | b4f6305e | Walka, część 6 | 12 | 324 | 11.52 | 32.4% | 13.4% | 27.1% | 18.6% |
| 2026-10-27 | de1e3eed | Przegląd 3900 linii kodu | 9 | 208 | 8.96 | 36.1% | 13.1% | 16.8% | 9.1% |
| 2026-10-28 | 94226f02 | Walka, część 7 | 9 | 257 | 9.72 | 32.9% | 13.7% | 26.9% | 18.6% |
| 2026-10-28 | 701c15d1 | Walka, część 8 | 11 | 369 | 14.07 | 32.5% | 12.8% | 27.3% | 20.3% |
| 2026-10-29 | 159118c9 | Walka, część 9 | 9 | 299 | 11.50 | 32.2% | 13.2% | 29.6% | 20.5% |
| 2026-10-29 | b77b75a8 | Walka, część 10 | 4 | 85 | 2.55 | 27.3% | 23.2% | 27.9% | 11.2% |
| 2026-10-29 | ca6fe5eb | Walka, część 11 | 9 | 210 | 5.96 | 27.2% | 17.9% | 30.3% | 19.0% |
| 2026-10-29 | 6de94ffa | System ruchu standard dwa | 12 | 306 | 11.68 | 31.3% | 13.6% | 27.7% | 16.3% |
| 2026-10-29 | db69f336 | Sesja 52: Pozycja pocisków kusznicy | 12 | 372 | 14.10 | 33.4% | 13.2% | 25.3% | 15.6% |
| 2026-10-29 | 7036d06d | Sesja 53 - Poruszanie jednostek i omijan | 8 | 161 | 6.51 | 27.7% | 15.7% | 30.6% | 17.2% |
| 2026-10-30 | 69455c91 | Kształt trasy A* jak w Remake'u | 4 | 139 | 7.66 | 36.7% | 16.2% | 18.6% | 7.7% |
| 2026-10-30 | 52db24d0 | Faza 3 - Gospodarka | 17 | 328 | 11.91 | 33.8% | 10.8% | 26.9% | 16.5% |
| 2026-10-30 | 6deb3f72 | Notatki projektowe G1 i design review | 4 | 87 | 7.41 | 32.1% | 11.5% | 33.0% | 8.5% |
| 2026-10-30 | 75afbcd7 | Harness testów — przegląd i alternatywy | 2 | 55 | 2.16 | 27.4% | 26.8% | 17.1% | 7.5% |
| 2026-10-30 | 5a704cb9 | Reinicjalizacja projektu Heliotrop | 15 | 145 | 2.91 | 31.1% | 23.9% | 7.4% | 2.2% |
| 2026-10-30 | c138c499 | Czyszczenie roadmapy | 1 | 11 | 1.11 | 40.0% | 20.8% | 21.2% | 0.0% |
| 2026-10-30 | aa468d64 | Heliotropa szybki catch-up | 1 | 8 | 1.15 | 24.8% | 48.2% | 15.8% | 0.0% |
| 2026-10-30 | 068925de | Heliotrop init catch-up | 3 | 48 | 1.65 | 37.0% | 26.2% | 8.9% | 7.2% |
| 2026-11-01 | 2bb6a131 | Testy scenariuszowe z przyspieszeniem cz | 6 | 145 | 7.18 | 30.4% | 19.0% | 25.7% | 11.5% |
| 2026-11-01 | fd6b2847 | Testy scenariuszowe | 12 | 310 | 9.98 | 28.9% | 18.2% | 22.0% | 10.9% |
| 2026-11-01 | 351592e4 | Testy scenariuszowe w grze | 1 | 20 | 1.46 | 31.1% | 25.1% | 21.4% | 0.0% |
| 2026-11-01 | 4a5bca65 | Testy scenariuszowe | 11 | 325 | 11.09 | 29.7% | 15.7% | 23.4% | 13.6% |
| 2026-11-03 | 121b456d | Heliotrop engine upgrade do 4.1.1 | 4 | 59 | 3.14 | 36.3% | 26.3% | 9.5% | 4.1% |
| 2026-11-03 | 7f5a6cce | Wycinek G1 gospodarki | 9 | 255 | 9.90 | 29.1% | 14.4% | 28.7% | 13.7% |
| 2026-11-03 | 5a1186e2 | Roadmap gospodarka kontynuacja | 10 | 473 | 17.21 | 32.4% | 13.7% | 24.5% | 15.1% |
| 2026-11-03 | c32d89c2 | Gospodarka z roadmap.md | 12 | 430 | 15.54 | 32.3% | 14.6% | 23.6% | 14.9% |
| 2026-11-04 | ae4c3e3a | Gospodarka z roadmap.md | 12 | 321 | 12.80 | 32.6% | 16.3% | 21.1% | 13.8% |
| 2026-11-04 | 45de5d1f | Gospodarka z roadmap.md | 13 | 402 | 15.31 | 31.8% | 15.5% | 24.7% | 18.5% |
| 2026-11-05 | ee4cdbb9 | Side chat | 9 | 289 | 10.79 | 31.7% | 15.7% | 24.2% | 12.3% |
| 2026-11-05 | 59b65032 | Gospodarka z roadmap.md | 9 | 5 | 0.31 | 37.9% | 0.0% | 0.0% | 0.0% |
| 2026-11-05 | da6c27d4 | G1 dopracowanie i uzupełnienie | 8 | 200 | 6.64 | 27.2% | 19.9% | 24.8% | 10.0% |
| 2026-11-05 | e540c79f | Gospodarka G2 roadmap | 9 | 145 | 6.37 | 26.0% | 15.8% | 31.3% | 10.6% |
| 2026-11-05 | c06ad375 | Gospodarka z roadmap.md (G2) | 12 | 139 | 7.41 | 31.6% | 15.7% | 29.5% | 12.5% |
| 2026-11-05 | d0659425 | Gospodarka z roadmap.md (G2) | 10 | 243 | 9.21 | 28.6% | 16.5% | 24.5% | 13.9% |
| 2026-11-05 | 4f5b59fe | Gospodarka z roadmap.md (G2) | 7 | 206 | 8.45 | 33.1% | 13.9% | 26.8% | 13.7% |
| 2026-11-07 | 55be10cb | Gospodarka z roadmap.md (G2) | 12 | 304 | 12.19 | 32.1% | 15.4% | 26.0% | 17.1% |
| 2026-11-07 | bc71febc | Gospodarka z roadmap.md (G2) | 13 | 402 | 16.82 | 34.4% | 13.1% | 24.5% | 16.3% |
| 2026-11-08 | 01ff5838 | Analiza kontekstu w sesjach implementacy | 4 | 61 | 3.93 | 36.5% | 16.7% | 10.2% | 4.1% |

## Approximations

- Dedup: one API response is split over several lines sharing message.id with the same usage; the last line's usage is
  used. A message.id already seen in an earlier-started file (resumed/forked sessions replay history) is not priced
  again and is dropped from that agent's request chain; the first counted request of such an agent is then labelled
  `inherited_history` instead of `start_overhead`.
- Context of a request = input + cache_creation + cache_read tokens. Growth between consecutive counted requests is
  split over the blocks added in between (assistant blocks of the previous request, tool results, user text,
  attachments/reminders) proportionally to character length. Redacted thinking blocks (empty text) are weighed by
  thinking_tokens * 3.5 chars. Images weigh 4000 chars. Zero-weight gaps go to `unattributed`.
- Block input cost = tokens * cache-write price once (effective 5m/1h mix of the request that wrote it) + tokens *
  cache-read price for every later request of the same agent. The first request is priced as measured. When the
  context shrinks (compaction, dropped thinking) no block is added and all live blocks are scaled by the ratio.
- Cache misses/TTL expiries make the measured input-side cost differ from this model; the difference is reported per
  agent as category `cache_miss_residual` (measured minus attributed) so category tables add up to the measured cost.
- Block sizes are estimates from characters, not tokenizer counts; tool results are measured by the text sent to the
  model (toolUseResult, a UI duplicate, is ignored).
- Duplicate reads are path-level (offset/limit ignored; `exact` columns also match offset and limit). Order across
  agents of one session is by line timestamp.
