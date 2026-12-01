# Side pages: Goals and Statistics layout

Design for two in-game side pages, built only from existing elements (labels, buttons, bevels, the darkened sunken panels of the Statistics page). Page frame: `kSidePageWidth` 180, `kSidePageHeight` 332, content from `kSidePageTop` 20 (`src/ui/include/kr/ui/panel_kit.hpp:17-19`), so 312 px of height. Row text height `kSidePageLabelHeight` 16, `kSidePageGap` 6.

## 1. Goals page (G8)

**Current state.** `describeGoals` (`src/game/src/goal_text.cpp:64`) returns one string per goal and prints "..." for any tree with more than one node (line 72); five wrapped 56 px labels (`panel_ui.hpp:206-208`). The default fighting or building mission gives one victory goal per enemy hand, so four players give three dot rows plus the own survive goal.

**Model.** Replace the string list with rows: `GoalRow{ text, progress, depth, group, met }`. `describeGoals` keeps its inputs (world, hand, texts) and returns rows; the panel owns pixels. Inputs are public getters only: `World::goals(hand)` (`Goal{kind, nodes}`, pre-order with `ConditionNode::size`), `handOutcome`, `handStats(hand).houses[t].quantity / units[t].quantity`, `alliance(hand, other)` (`Ally`/`Enemy`), tick count for `Time`.

**Groups.** Two groups in this order, each drawn only when it has rows: Victory (goals of kind Victory, heading `kGoalVictoryText` 330) and Defeat (kind Survive, heading `kGoalDefeatText` 333; these are the Remake result words, the strings are not readable from the repo, so check the wording in game). Inside a group rows are ordered own hand, allies, enemies; the owner is part of the row text, no extra sub-headings.

**Reading a tree.**
- `All[...]` at a goal's root: its children become separate rows (the "and" is implicit).
- `Any[...]`: a sub-heading row "One of:" (no bevel, 16 px) and its children as rows indented 8 px. Nesting deeper than two levels is flattened into one row reading "...".
- Leaves that differ only in `hand` (same kind, op, value, sets) merge into one row. The owner reads "You" for the local hand, "Allies" or "Enemies" when every merged hand has that alliance, else the single hand name (`handOwnerName`). So the three enemy goals become one row.

**Phrases.** Subject comes from the existing `subjectOf` ("Main buildings (Store, School)", unit name, "Troops"). Row text is "<owner> <subject> <verb>" using the Remake words `kGoalDestroyedText` 1522 / `kGoalSavedText` 1523 for the common cases:

| Leaf | Row text | Progress column |
|---|---|---|
| Count `== 0` | Enemies' main buildings destroyed | `N left` (sum over merged hands) |
| Count `>= n`, n > 0 | You: Main buildings saved / Have n <subject> | `m/n` |
| Count `<= n` | Keep <subject> at most n | `m now` |
| Count `== n`, n > 0 | Have exactly n <subject> | `m/n` |
| Outcome Won | <owner> wins | none |
| Outcome Lost | <owner> defeated | `N left` when merged |
| Time `>= t` | Time `formatGameTime(t)` | `mm:ss left` |

A satisfied leaf shows `done` in the progress column. The decided banner (existing Victory/Defeat line) stays on top, in the title row. Fallback for an unknown shape: "...".

**Layout (180 x 312).**
```
y 20   [ Goals                        ]  title, Outline, centered, h 16
y 42   Victory                           heading, Outline, left, h 16
y 60   +----------------------------+   row: bevel 180 x 34, step 36
       | Enemies' main buildings    |   text x 4, w 124, Grey, up to 2 lines
       | destroyed            9 left|   progress x 128, w 48, right-aligned
       +----------------------------+
y 96   | You: Time 60:00   12:30 left|
y ...  Defeat                            heading (16 + 2)
       | Your main buildings saved  |
       +----------------------------+
```
Budget: title 16 + 6 gap, two headings 18 each, rows 36 each, so 7 rows fit with both groups (22 + 36 + 252 = 310) and 8 with one group. More rows: the last visible row is replaced by "+N more" (hint lists them). Every row has the full text as hint. Slots: 8 row controls (bevel, text label, progress label) and 2 headings, assigned in `update` only when changed, as now.

**Strings.** Only "N left", "done", "One of:" and "m/n" are code strings (as "left" is today); the rest are Remake keys already declared in `goal_text.hpp`.

## 2. Statistics page redesign

**Facts that decide the design.**
- Page 180 x 312, tile 30 x 30 (`kStatsTileWidth`, `kStatsBlockHeight`), pad 4, so at most 5 tiles in a row (150 + gaps up to 166; 6 tiles are 180 and leave no gap).
- At pitch 34 the page holds 9 rows (`kStatsLines`, `stats_panel.hpp:60`).
- The page needs 40 tiles in 13 blocks plus the summary row. Block widths (tiles): 2 x3, 3 x7, 4 x2, 1 x5 (the houseless services as singles). Two 3-blocks do not share a row (184 px), so at 30 px the chain order needs 12 rows = 404 px. Even with free reordering the minimum is 10 rows = 336 px. **The page does not fit at 30 px.** The current code already overflows: `packStatsBlocks` puts the army row on line 9, off the page; `tests/ui/stats_panel_test.cpp:15` still uses old 26 px widths and hides this.

**Houses and workers by section** (houses `[ ]`, workers `( )`; block = houses of one worker plus the worker, in `houses.json` `statsSlot` order).

| Section | Blocks (tiles) |
|---|---|
| Summary | serf (double), builder (double), statistics button |
| Building materials | quarry + stonemason (2); woodcutter house + woodcutter (2); sawmill + weapon workshop + armor workshop + carpenter (4) |
| Food | fisherman + fisher (2); farm + vineyard + farmer (3); mill + bakery + baker (3); swine farm + stables + animal breeder (3); butchers + tannery + butcher (3) |
| Iron and weapons | coal mine + iron mine + gold mine + miner (4); metallurgist house + iron smithy + metallurgist (3); armor smithy + weapon smithy + smith (3) |
| Army and services | barracks + watch tower + recruit (3); town hall (1); store, school, inn, marketplace (4, houseless, one flush run) |

Not on the page: siege workshop (no `statsSlot`), wolves and other animals, warriors. The carpenter is one block in Materials though weapon and armor workshops belong to the army chain; the animal breeder is in Food though the stables make horses.

**Grid rules (all mockups).** A column is one tile wide; tiles of a block touch; between two blocks of a row sits one gap of 4 px; a row may end early. Block starts: x = tile width times the columns before it plus 4 per earlier block of the row. The summary row is the reference: serf double on columns 1-2, builder double on columns 3-4, the 30 px button on column 5; blocks of two tiles below start at the same x. Double-tile fix: the current code (`stats_panel.cpp:149`) starts the "idle/total" label at `x + iconWidth`, in the second tile; it must be a left-aligned label starting at the tile's own x (where a normal tile's number sits under its icon) running to the right edge of the second tile, and a double tile is exactly two columns (2 x tile width flush), with the 4 px gap to the next block as for any block (`tilesOf` already adds it).

**Option A: 30 px tiles, strict sections, 12 rows (404 px, overflows by 92 px).** Needs a taller page or scrolling, neither exists.
```
(Serf 3/12 ) (Bldr 1/5  ) [Res ]       summary
[Qry ](Mas ) [Wdc ](Wdc )              materials
[Saw ][WWk ][AWk ](Car )
[Fis ](Fsh ) [Frm ][Vin ](Frm )        food
[Mil ][Bak ](Bkr )
[Swn ][Stb ](Brd )
[Btc ][Tan ](Btc )
[CoM ][IrM ][GoM ](Min )               iron, weapons
[Met ][ISm ](Mtl )
[ASm ][WSm ](Smi )
[Bar ][WTw ](Rec ) [TH  ]              army, services
[Sto ][Sch ][Inn ][Mkt ]
```

**Option B: 26 px tiles, six columns, strict sections, 10 rows (300 px, fits).** Six tiles and up to five gaps fit 180 px (156 + 20). Summary row keeps the 30 px button and is 30 px high; the other nine rows are 26 px, pad 4: 30 + 9 x 26 + 9 x 4 = 300. The 12 px left over become 3 px extra above each of the four section starts. Double tiles 52 px wide on columns 1-2 and 3-4, button on column 5. Icons must be checked for 26 px (the GUI logo sprite size was not verified).
```
(Serf3/12) (Bldr1/5 ) [Res]            summary
[Qry](Mas) [Wdc](Wdc)                  materials
[Saw][WWk][AWk](Car)
[Fis](Fsh) [Frm][Vin](Frm)             food
[Mil][Bak](Bkr) [Swn][Stb](Brd)
[Btc][Tan](Btc)
[CoM][IrM][GoM](Min)                   iron, weapons
[Met][ISm](Mtl) [ASm][WSm](Smi)
[Bar][WTw](Rec) [TH ]                  army, services
[Sto][Sch][Inn][Mkt]
```

**Option C: 30 px, services moved out.** Not offered: dropping the five houseless houses and the summary-less flow still gives 10 rows (336 px), so it does not fit either.

**Recommendation.** Option B: the only one of the three that fits the page at the required block structure, and it keeps every house, worker and section order. Runner-up: Option A, if the owner prefers the 30 px tile and accepts a taller page. Because B shrinks the tile it is a visible change and needs a `deviations.md` entry (in Polish) before implementation. Update `kStatsTileWidth`, `kStatsBlockHeight`, `kStatsLines` and the stale packer test; `packStatsBlocks` gets the section breaks (each section starts a new row, plus the 3 px) and the column rule above in place of the greedy fill.
