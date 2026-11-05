# G1-10d / G1-10e code map (pinned to commit 414e12e, not updated)

Research sources: `gui-selection-orders.md` (SO), `economy-house-panel-layout.md` (HP), `combat-ui-hp-owner.md` (CH), `gui-unit-panel.md` (UP), `gui-widgets.md` (GW).

## G1-10d: magnifier over an own house

**Where the cursor is chosen.** `src/game/src/application.cpp:571-589`, `cursorKind()`: Drag while the camera drags, then an edge-scroll arrow, then `Attack` if `m_input.overEnemy()`, then `return m_input.overOwnUnit() ? CursorKind::Info : CursorKind::Default;` (line 588). `CursorKind::Info` exists already (`panel_layout.hpp:63`, sprite table `panel_layout.cpp:5`), so no asset work.

**Where the flag is set.** `GameInput::updateWorld` (`game_input.cpp:151-166`) clears `m_overOwnUnit`/`m_overEnemy` (154-155); `updateSelection` (`game_input.cpp:170-196`) sets `m_overOwnUnit = isOwnUnit(world, localHand, unit)` (179) where `unit = session.unitAt(at)` (178, sprite pick). Accessor `game_input.hpp:91`, field `:134`. `isOwnUnit` is declared in `kr/game/unit_pick.hpp:110`.

**House hit-test for the click.** Same function, `game_input.cpp:184-195`: on left release, if no unit was selected and `unit.empty()`, `world.houseAt(marchTargetTile(m_hover, at, terrain.width, terrain.height))` (188-189; `World::houseAt(TilePos)` `sim/world.hpp:139`), accepted only if `owner == m_options.localHand` (191), then `selectHouse(house)`. The tile comes from `marchTargetTile`, so the house is hit per tile, as in SO:36.

**What must change.** In `updateSelection`, right after line 179, add a `bool m_overOwnHouse` (new field next to `game_input.hpp:134`, accessor next to `:91`, reset next to `game_input.cpp:154`), set when `unit.empty()` and `houses().get(houseAt(tile))` is non-null with `owner == localHand`. Compute the tile once and share it with the `m_overEnemy` call (181-182) and the click (188-189). Then `application.cpp:588` becomes `(overOwnUnit() || overOwnHouse()) ? Info : Default`, and the comment at 571-573 is updated. `Attack` keeps priority (line 585), as in SO rule 8 (the enemy does not meet rule 7). Note `updateSelection` is skipped under mouse capture and the editor (`game_input.cpp:156-162`), so the house flag stays false there, same as the unit flag.

**Remake rule (SO).**
- SO:33: `HitTestCursor`: "jednostka o tym UID ...; jeśli brak, **dom na kaflu pod kursorem** (`HousesHitTest(Cell)`, zburzony → `nil`). **Jednostka ma pierwszeństwo przed domem**" (SP:196-210). So a unit on an own house tile that is not own (enemy) gives no magnifier, matching `unit.empty()`.
- SO:158 (rule 7): "Najechanie (poza cinematic) na obiekt własny, albo sojusznika z `AllowAllyToSelect`, albo (replay) dowolny; obiekt = `HitTestCursor` (jednostka, potem dom; niewojownik i wojownik jednakowo)" -> `kmcInfo` (`IGP:3839-3851`). GW:146 repeats it: "nad własną (lub sojuszniczą dozwoloną) jednostką/budynkiem; w powtórce i trybie obserwatora nad dowolną".
- SO:156: no magnifier while a build/road/delete cursor mode is active (`gCursor.Mode <> cmNone`). Not checked in our `cursorKind` for units either (inherited, same for houses).
- SO:165-166: the magnifier does not depend on a selected group; it shows even where a click would select nothing.

**Not in the research.** Houses under construction: the rule says "dom", with no construction condition, and `HousesHitTest` ignores completion as far as SO says, so the magnifier shows on own sites (verified for the rule, not for `HousesHitTest` internals). Fog over the house tile for the hover: SO:36 says it was not checked. Allies and observers: our click accepts own houses only (191), so own only is consistent; allied selection is outside the current game.

## G1-10e: house panel layout discrepancies

Our panel: `src/ui/src/house_panel.cpp` (constants 9-34, ctor 52-91, `applyLine` 139-154), placed at (9, controlsTop+44) by `panel_ui.cpp:57` (`kGroupPageX=9`, `kGroupPageOffsetY=44`, `panel_ui.hpp:35-36`), so page coordinates equal `Panel_House` coordinates (HP header). Model: `src/game/src/house_panel.cpp:43-95`.

| Element | Ours | Research | Fix |
|---|---|---|---|
| Store grid (cause of the overlap) | cells at `{2+36c, 19+42r, 32, 36}` page-relative (`house_panel.cpp:32,82`) | cell Y is relative to `Panel_HouseStore` at (0,76): `dY = 19 + ...`, so page Y = 76+19+42r (HP §2, `GH:341-345`; last row 229 -> 305..341) | `kCellsTop = kCommonTop + 19` (95). This alone removes the cells over the name, flag and bar: today row 1 (y 19-55) and row 2 (61-97) cover the bar (120,50 55x15) in columns 4-5 (x 110-178) |
| Health bar | `{120,50,55,15}` (`:14`) | (120,50) 55x15 (HP §1 table, CH §2) | position matches; the overlap seen is the store grid. In a ware house with a logo (90,41 32x32, x to 122) the bar starts at 120, which is the original's own 2 px overlap |
| Title (name) | label `{0,0,180,17}` (`:12`), centred, `Outline` | `(0,14)` width 180, `fntOutline`, centred (HP §1, `GH:186`); height not in research (the unit panel uses 30, UP row 16 at (0,16) 180x30) | `kNameBox{0,14,180,30}`. Add the shift rule: text width `w` > 140 -> Left = 20 (flag width), also the max(180-w,0) branch for > 160 (HP §1 row says it; UP:22 gives the exact form: w<=140 Left 0; <=160 Left 20; else max(180-w,0)). Ours has no shift, so long names run under the flag |
| Flag | `{0,17,20,13}` (`:13`) | (0,17) 20x13, rxHouses 1159 + anim (HP §1) | matches. Nit: the comment at `:9` cites combat-ui-hp-owner.md 2-3 for it |
| Worker icon | `{60,42,30,30}` image, hidden for the store (`:17,115`) | (60,42) 30x30 button, grey when no worker; hungry worker: disabled + Inn icon; hidden if `CanHasWorker` false; under construction the icon is at (60,41) (HP §1, §3) | position matches. Missing: hungry state, closed-for-worker red triangle 49 at (78,42) 12x12, construction state |
| Missing header elements | none present | delivery-mode button (0,42) 30x30 rxGui 37; repair (30,42) 30x30 rxGui 40/39; house logo (90,41) 32x32, `GUIIcon` default 338 (HP §1) | these are the "icons placed differently / missing"; add images (or buttons when commands exist). Sprite ids from HP; no new graphics |
| Needs/Delivers captions | row panel y = 76+2+25*i, label `{0,6,180,15}` Grey centred (`:140,148`) -> 84, 134 | Needs 84, Delivers 134 after one input (HP §1) | matches |
| Ware rows | bevel `{0,0,180,21}`, name `{4,3,172,15}` Game `0xFFE0E0E0`, icons 14x14 at x=162-14i, y=3 (`:21-25,73-74,148`) | 180x21; name (4,3) w172; icons x=Width-18-14*I, y+3 (HP §1 wares row) | matches (first row 103, output row 153) |
| Row count limits | `kHouseLineSlots=10` (header:37) | up to 4 input slots + 1 output | ok |
| Store counter | label `{0,22,32,14}` Game, centred (`:34,88`) | y = AbsTop+Height/2+4 = +22, `fntGame`, centred, white (HP §2, `CB:805-806`) | matches by position; colour white not set explicitly (default label colour, unverified) |
| Store icon | image `{0,-6,32,36}` (`:33,87`) | 32x36, 6 up when there is a caption (HP §2) | matches. Remake lifts it only "gdy jest podpis" (a caption, i.e. a counter; for count 0 the caption is `-`, so always) |
| Store flag images | none | 12x12 rxGui 49 at (dX+20,dY), 676 at (dX,dY) (HP §2) | out of G1, list only |
| Store worker/rows | hidden for store (`:115,120`) | store has no worker row (HP §2: no header label, no fixed captions) | ok |
| Woodcutter extras | none | `Panel_HouseWoodcutter` 32x32 button (0,64) sprite 51, radio (38,64) 142x48 (HP §1) | out of scope unless asked |
| Under construction / demolish | none (the model returns nothing special) | construction texts, icons 655/654 at (40,170),(100,170) 40x40, labels at (60,210),(120,210); demolish Yes (0,185) 180x30, No (0,220) (HP §3) | not implemented; needs a model state |
| Delivery-state hint | n/a | n/a | n/a |

Missing from the research: height of the house name label (guess 30 like the unit panel); text colour of the store counter beyond "white"; exact sprite size handling for the logo (GW §1.x not read); whether the name shift thresholds use the untrimmed text width (taken from UP:22).

## Suggested slices
- G1-10d: 3 files (`game_input.hpp/.cpp`, `application.cpp`), ~15 lines; a unit test of the flag is hard (it needs `platform::Input`), so verify in the game.
- G1-10e: `house_panel.cpp` constants (`kCellsTop`, `kNameBox`, name shift) plus optional logo/delivery/repair images (needs model fields in `ui/house_panel.hpp`).
