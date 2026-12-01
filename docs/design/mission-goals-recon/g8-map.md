# G8 mapping: goals and progress in game (#57, game + ui)

Pinned to main HEAD `fa2be12`. Tags: O = Observable, I = Internal. Remake paths are under `D:\Projekty\kam_remake_ref` (read-only).

## Spec rows (verbatim)

[deviations.md](../deviations.md#d57) entry #57 (Polish, accepted session 131): "**U nas:** lista celów z postępem (np. „Zniszcz koszary: 3 z 5”) dostępna w trakcie gry, w menu pauzy lub na panelu; sam tekst w istniejących elementach, bez nowej grafiki. Cele są ogólnymi warunkami (liczba rzeczy z zestawu u gracza porównana z N, wynik innego gracza, czas; łączone przez „wszystkie” i „dowolny”) ..."

ADR-0025 slice row: `| G8 | Goals and progress in game (#57) | game, ui | ~150 | no |`.

[mission-goals-end.md](../mission-goals-end.md) line 17: "Showing the goals and their progress while playing (#57, accepted) is a later slice after the end screen, text only in existing widgets." Line 19 lists "which goal was met" as not kept (results screen only).

[ingame-menu.md](../ingame-menu.md) lines 116-118: goals "may live in this menu, in the free area under the map row or a separate page"; review item 14 asks for exactly that sentence.

## Remake (one question: does it show goals in play?)

| # | Fact | Tag | Source |
|---|---|---|---|
| R1 | No in-game goals list: no `Goal` hit in `src/gui/KM_InterfaceGame.pas`, `KM_Game*.pas`, `KM_GUIGame*.pas`. Goals appear only on the SP map page and in the map editor. | O | grep of `src/gui`; `docs/research/kam-remake/mission-goals.md:91-93` |
| R2 | SP map page: rows "Win condition:" (TX 289) and "Defeat condition:" (TX 290), one icon per goal, hover hint = description text. | O | `KM_GUIMenuSingleMap.pas:711,725`; `menu-single-map.md:42-43` |
| R3 | The description (wording to reuse): pattern TX 1519 `For player %0:s to %1:s player's %2:s %3:s must be %4:s` with words win 1520 / survive 1521, destroyed 1522 / saved 1523; condition word: buildings = TX 1524 `main buildings ( %s )` with the house names joined by ", "; else TX 437 Troops, 435 Military assets, 434 Serfs and schools, 433 Economy buildings, 439 Time. | O | `src/mission/KM_MapUtilsExt.pas:33-86`; `KM_TextIDs.inc:1647-1652, 582-590` |

Remake keys the wording on the condition number; ours has trees without a number (goal_sets.json sets are keyed by it only at load), so the text is composed from the tree.

## Our code: what exists

Goal data, `src/sim/include/kr/sim/goal.hpp:25-45` (no text, no initial count, no progress field):
```cpp
struct ConditionNode { ConditionKind kind; CompareOp op; std::uint8_t hand; HandOutcome outcome;
    std::uint32_t value; std::uint64_t houses; /* bit per house type id */ std::uint64_t units; std::uint16_t size; };
struct Goal { GoalKind kind /* Victory | Survive */; std::vector<ConditionNode> nodes; /* pre-order, [0] root */ };
```
Getters, `world.hpp:189,199,270`: `std::span<const Goal> goals(hand)`, `handOutcome(hand)`, `const HandStats& handStats(hand)` (`houses[type].quantity` completed, `units[type].quantity` alive), `houseTypes()`; tick: `tickCount()` (used `match_screen.cpp:162`).
The count a Count node compares is computed privately, `src/sim/src/goal.cpp:98-107`:
```cpp
for (bits = node.houses; bits != 0; bits &= bits - 1U) total += stats.houses[countr_zero(bits)].quantity;
for (bits = node.units;  bits != 0; bits &= bits - 1U) total += stats.units[countr_zero(bits)].quantity;
return compare(node.op, total, node.value);
```
`conditionHolds` is private (`world.hpp:964`), so the game recomputes the count from `handStats` or `sim` gains a public `conditionCount(node)` getter (open question 2). Data masks: any_warrior = every warrior unit type bit, any_serf = serf bit (`assets_src/missions/goal_sets.json`, `data::GoalSets`).

Names available in `game`: houses `panel.texts().text(houseTypes[type].scriptId)` (`game_input.cpp:600,634`); units `texts.text(kUnitNameFirstText + unitTypes[type].datRecord)` (`game_input.cpp:646`); `LocalizedTexts::text(id, arg)` fills one `%s` (`localized_texts.hpp:32-35`; the 5-argument pattern 1519 needs own substitution).

Menu tab page (IG2), `src/game/src/panel_ui.cpp:50-92`: `m_menuRoot`/`m_quitRoot` panels, sub-panel 180 wide at the group page origin, lambdas `addButton(parent, y, text, enabled)` and `addLine(parent, y, font, text)`:
```cpp
addButton(m_menuRoot, kMenuLoadY, kMenuLoadText, false);        // y 20, 60, 100 (Settings); Quit y 160
m_menuQuit = addButton(m_menuRoot, kMenuQuitY, kMenuQuitText, true);
addLine(m_menuRoot, kMenuTimeLabelY, ui::FontId::Outline, ...); // 198/218 time, 240/260 map, 285-345 music
```
Layout constants `panel_ui.hpp:144-174`; the page box is `{kGroupPageX, top + kGroupPageOffsetY, 180, kMenuTrackY + kMenuTrackHeight}` (`panel_ui.cpp:237-240`), so it already ends at `top + 44 + 345`. `top` = 368 with the swords (window >= 750) and 190 without (`panel_layout.hpp:33-35`): the area under the music player is the bottom sprite, not free. The only gap on the page is y 130-160 between Settings and Quit (30 px).
Pages: `enum class MenuPage { None, Menu, Quit }` (`panel_ui.hpp:180`); `openMenuPage`/`applyChrome` (`panel_ui.cpp:243-266`) show one root at a time and the chrome (Back button, title text 110) for any page; click routing `:381-399` (`m_menuQuit` opens Quit, `m_quitBack` returns to Menu). The Menu page text (time, map) is refreshed on open from `setMatchInfo` (`panel_ui.hpp:252`, called every frame `match_screen.cpp:162`). Statistics lives on the Stats tab (`m_stats.showButton()`, `panel_ui.cpp:393`); nothing of it is touched here.

## Design findings

1. **Placement.** A separate `MenuPage::Goals` under the Menu tab, entered from a "Goals" button on the Menu page; it does not touch the Stats tab or tab layout, so `feat/ui-stats-layout` does not conflict (only `panel_ui.*` merge-adjacent lines, in the Menu page code). The page is a sub-panel in the same 180 x ~345 box as `m_menuRoot`, with the existing chrome (Back, title). The area under the music row is not free (see above), and the page is too long for the Menu page itself (several goals, wrapped text).
2. **Entry button.** One `addButton` in the 30 px gap at `y = 130` is exactly full (abuts Settings and Quit); prefer shifting the Quit/time rows is out of scope, so use y 130 with height 30 or a smaller height (open question 1). Label: TX 447 "Goals" (Remake map editor text; present in our texts if the library is the full set, verify id 447 in `LocalizedTexts`), else TX 289 "Win condition:".
3. **Page content, text only.** Two `addLabel` blocks (wrapped, `ui::FontId::Outline` headings TX 289 / TX 290, `FontId::Grey` goal lines, as the Menu page) with a fixed pool of ~8 label slots (`kMaxGoalsPerHand = 255` is far above any mission; hide extra, show "..." on overflow). Rebuild the strings when the page opens and then each second tick-batch while visible (progress changes in play), only assigning text when it changes (as `setTrackTitle`, `panel_ui.cpp:270`).
4. **Data source.** `PanelUi` gets `setGoalLines(std::vector<GoalLine>)`; `MatchScreen` builds the lines from `world.goals(localHand)`, `handStats`, `handOutcome`, `tickCount` each frame the page is shown (a `game` formatter `describeGoals(world, hand, texts)` in a new `goal_text.cpp`, pure function of `const World&` + texts, unit-testable). Menu page stays window- and GL-free like `PanelUi` today.
5. **Text of a goal** from the tree (no condition number): Count with `op ==, value 0` on hand H = "destroy / keep alive": reuse Remake's pattern TX 1519 with words 1520-1523 and condition word = house names joined (TX 1524 `main buildings ( %s )`) plus "Troops" (TX 437) for the any-warrior bit, serf unit name for any-serf; other Count: `<set>: <current> <op> <n>`; Outcome: "Hand H wins/loses" (TX 1520 / 606-style, fallback English-free: show hand name); Time: formatted with `formatGameTime(value)` (`game_speed.hpp:57`); All/Any: lines joined with "all of"/"any of" headers and indented children (only needed once data uses them; the first slice may print a single "..." line for nested trees).
6. **Progress** = current count from `handStats` (finished houses plus alive units, same as `goal.cpp:98-107`) shown as `current` for Equal-0 goals ("3 left") and `current / n` for others; goals already holding get a mark. The example "3 z 5" needs the start count, which `sim` does not keep (open question 3).
7. **Decided hands.** After `handOutcome != Playing` the page still lists goals; a Won/Lost line is added on top (TX 330 / 333 text).
8. **Tests (critical only):** the formatter on a built `sim::World` (Equal-0 houses goal, warrior goal, Time goal); no scenario test (no sim state).

## Split recommendation

No split: ~150 lines (formatter ~70, `PanelUi` page, button, wiring ~60, one test file). If over, split formatter (pure function plus test) from the page.

## Open questions (recommendation each)

1. Entry button size and spot: y 130, h 30 (fills the gap; Quit keeps its y)? Recommend: yes, a plain `addButton` with TX 447.
2. Public count getter in `sim` (`World::conditionCount(node)`, no state) or recompute in `game`? Recommend: recompute in `game` (keeps G8 free of `sim`, no save bump); revisit when `sim` gets a second user.
3. "3 of 5" start count: `sim` does not keep it; adding it is a save bump. Recommend: show remaining only ("3 left") and mark the deviation text as "e.g."; no new sim state.
4. Nested All/Any display: Recommend: only "all of / any of" with indented lines when a mission has one; nothing in current data uses it, so flat list now.
5. Page also reachable by a hotkey or from the hold popup? Recommend: no, the Menu tab only.
6. Show AI hands' goals? Recommend: no, local hand only (`localHand()`), as the results screen.
