# Assessment: code-quality program in content, game and the data flags (pinned to 27eb9d6)

**Verdict.** Cleanliness: modest gain. The keyword tables removed real duplication and cut the edit places per scenario
keyword roughly in half, but the game-side splits only moved code and the largest copy-paste (house panels) is untouched.
Modularity: modest gain. `content` is a real module with clean DEPS and `GameSession` no longer holds scenario types, but
`game` still names six content scenario symbols through an adapter that duplicates content's own runner.

**Baseline and method.** Baseline a0b8d52 (the session-116 audit notes). Program commits: `git log --no-merges
a0b8d52..27eb9d6 -- src/game src/content src/data` (14 commits). Lines below are from `git show --numstat`, production
only. Non-blank lines in game + content + data: 22,264 then, 22,341 now (+77). With blanks: +298.

**Modularity.** The boundaries are clearer on paper and in CMake. `content` links `core data sim`
(`src/content/CMakeLists.txt:2`), and its includes match: only `kr/data` and `kr/sim`. `data` no longer holds
the scenario parser (−1,859 lines). One file of scenario vocabulary stays in `data`, `scenario_palette`, which
`application.cpp:22,225` reads. `game_session.hpp` no longer includes content: it holds a `unique_ptr<ScenarioDriver>`
(`game_session.hpp:115`). The coupling moved rather than went away, though. `ContentScenarioDriver` sits in `game`
(`content_scenario_driver.hpp:20-38`) and names `ScenarioOrder`, `ScenarioIds`, `ScenarioExpect`, `ScenarioEvaluator`,
`issueDueOrders` and `firstDueOrder`. It repeats the cursor-and-issue loop of `content::ScenarioRun`
(`scenario_run.cpp:44-53`), so two runners exist. The virtual interface has one implementation. The stdout verdict
printing (`content_scenario_driver.cpp:43-48`) is shell work, but it lives in an adapter. `game` still reaches
`content::kMaxPlayers` (`command_line.cpp:211`, `application.cpp:164,256`), which is only an alias of
`sim::kMaxPlayers` (`original_map.hpp:33`). The sim surface the evaluator reads (`house_cells`, `placement`,
`snapshot`) moved with it (`scenario_expect.cpp`, `scenario_expect_table.cpp`). The program did not narrow it. The
`content` row in overview.md:50 still says "w wydzielaniu z `game`" (still being carved out of `game`).

**Cleanliness of the splits.** The `scenario.cpp` split (+1,167/−1,107) is mostly by job, with one exception:
`resolveOrders` lives in `scenario_orders.cpp:12-98` and not in `scenario_resolve.cpp`, and it keeps a six-branch
per-kind if-ladder outside the table. The parser split (+1,874/−1,866) has a shared core,
`scenario_parse_internal.hpp`, of 216 lines. It is mostly the `Parser` class with inline helpers: acceptable for a
private header, not a bloat signal. `scenario_internal.hpp` (75 lines) is small. `scenario_expect_table.cpp` is 977
lines with 73 rows and about 48 check functions. It holds one vocabulary, but it is now the largest scenario file. The
recon's per-subject evaluator split was not done.

**S3/S4 worth it?** S4 yes: +1,173/−1,220. The seven subject arrays and the 66-entry `kAllConditions` are gone, and
key lists and the wrong-subject error come from the table (`scenario_parse_expect.cpp:197-273`). S3 mostly yes:
+581/−541. The double 27-key list and `kFirstHandKind` are gone, and `withHouse` replaces the repeated guard. It cost
encapsulation, though. `Parser` has public `m_error`, `m_file` and `m_ids` (`scenario_parse_internal.hpp:211-213`),
written as `p.m_error` from free functions (`scenario_order_table.cpp:35,49,59,85,113`). SetMarketWares escapes the
table in two places: the `noCommand` row (`scenario_order_table.cpp:397,482`) and a special case in
`scenario_run.cpp:15-18`.

**Change cost: scenario keyword.** A new order now touches the enum and the `ScenarioOrder` field
(`scenario_file.hpp`), then a parse function, a command function and a row (`scenario_order_table.cpp`). If it names
a ware or a type, it also needs a branch in the resolve ladder (`scenario_orders.cpp`). That is 4-5 places in 3 files
of one module, against 6-7 places in 3 files of two modules at baseline. A new expectation touches the field, a row
(often a template instantiation) and a check function, plus resolve or track state only if needed. That is 3-4
places, against 6-7. This is the clearest gain of the program.

**Change cost: house panel page.** Unchanged since baseline. `ui/src/house_panel.cpp` (826 lines) and
`ui/include/kr/ui/house_panel.hpp` saw no commits. A page still needs:

- a page struct in the ui header;
- a member in `HousePanelModel`;
- an apply branch in ui;
- a fill in `game/src/house_panel.cpp`;
- a click branch in `game_input.cpp`.

That is 5-6 places in 4 files across 2 modules. Duplication counts:

- 22 role-specific `if`s in the ui panel and 17 in `game_input.cpp`;
- `StoreCell` and `BarracksWare` are near-identical (`house_panel.hpp:33-39` vs `:91-99`);
- the school and barracks choosers repeat the same fields (`SchoolPage` `:76-79` vs `BarracksPage` `:109+`).

The brief's −330 is the whole of ADR-0023 (+755/−1,090, ADR line 72). Slices 8-10 alone are planned at
+410/−640 = −230. Judged by this program's record, −230 is optimistic. The three data-flag slices were estimated at
−10 net and came out at +49 (scarceOffer −3, beastAnimSet +19, statsSlot +33). S5 came out at +88, S3 at +40 and the
`application.cpp` split at +56. Only S4 shrank. A realistic expectation for 8-10 is 0 to −100 net (uncertain: the ui
page code was not measured line by line).

**Net.** About +298 lines added in these modules (+77 non-blank). Real duplication removed:

- the doubled order key list;
- the subject condition arrays and `kAllConditions`;
- the repeated house-lookup guard;
- the `kStatsPlan` table in `game_input.cpp` (−48);
- the iron smithy scan in sim (−17).

That is roughly 400-500 lines of genuinely duplicated text, offset by new descriptors, headers and adapters. Most of
the 4,000 moved lines (mission import, parser, `application.cpp` to `command_line`/`startup_assets`) are relocation:
useful for ownership, neutral for size and change cost.

**What is going wrong.** Success is measured in file sizes and moves, not in edit places or net lines. "Refactor"
slices land net-positive without a stated duplication target. Seams are added for a future second user (the virtual
`ScenarioDriver`, `stats_slot.hpp` at 35 lines for 13 rows) while the copy-paste the session-116 recon ranked highest
in this scope (the house panels) waits until last. The tables stopped one step short (resolve ladder, market special
case), so the "one row per keyword" promise is only partly kept.

**Best-value changes.**

1. Do ADR-0023 slices 8-10 next, and re-estimate them against the measured record. This is the only large remaining
   duplication in this scope. Cost: 3 slices, about 400 lines changed. Accept only if the net is negative.
2. Finish the order table. Add a `resolve` function pointer to `OrderDescriptor` and let `command` yield up to two
   commands. This removes the ladder at `scenario_orders.cpp:28-95`, the `noCommand` row and the
   `scenario_run.cpp:15-18` special case, and it brings `resolveOrders` into `scenario_resolve.cpp`. Give `Parser` a
   private `m_error` behind `error()`. Cost: one small slice, about +40/−90.
3. Merge `ContentScenarioDriver` and `ScenarioRun` into one concrete content class, and move the verdict printing to
   `application.cpp`. Drop the virtual interface until a second driver exists, or keep it in content if `GameSession`
   must stay content-free. Use `sim::kMaxPlayers` in `game`. Fix overview.md:50. Cost: one slice, about −40 net.
