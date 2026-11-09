# 2026-11-09: session 74, G2 implementation 9 (G2-14b to G2-16b)

## Scope

- In scope: G2-14b (scenario tile vocabulary and construction scenarios), G2-15 (build tab), G2-16 (cursor).
- Out of scope: G2-16c (cursor overlay render) onwards; the session stopped at the main-context notice point.

## Done

- **G2-14b-1** (`973943a`, merged `b8e3372`): scenario expectation subject `"tile": [x, y]` with `overlay`, `lock`,
  `field`, `fieldStage`, `object`, `plan`, and the state of the house covering the tile (`houseState`,
  `progressMin/Max`, `healthMin/Max`), since houses from plan orders have no scenario id. Data enums mirror the sim
  enums with `static_assert`s in `scenario_expect.cpp`.
- **G2-14b-2** (`68b9655`, merged `8d72300`): scenarios `build_road_work`, `build_corn_field`, `build_wine_field`,
  `build_road_over_corn`. All spec offsets of F1, F3, F4 hold; P15/F7 (road over corn erases the field) confirmed.
  Spec text clarified (`a7f5c06`): a phase writes its tile state when it starts, so the finished tile appears 5 ticks
  before the totals; the wine 219 is not a minimum, wood handed over in phase 4 ends it at once (F9).
- **G2-15a** (`34336c9`, merged `a507b84`): `assets_src/houses/build_menu.json` (28 houses, B6 order) with loader
  `data::readBuildMenu`; `ui::BuildPanel` page (title, image, cost line, mode buttons, house grid, locked icon 41) and
  `Control::down` for pressed buttons.
- **G2-15b** (`ad44dae`, merged `19f979c`): Build tab (index 0) in `PanelUi` with the Back button replacing the tabs;
  modes and house type in `GameInput`; Q W E R (off in `--terrain-editor`); Esc leaves the tab, else closes the game;
  `houseUnlocked` re-read every frame; left click in the map does not select while the tab is open.
- **G2-16b** (`4a9c070`, merged `fffe715`): `src/game/src/build_cursor.*` and `GameInput::updateBuildClick`: house
  placement on release (M8, M5 Shift), road/field/wine drag with the sent-tile set (M6), eraser (M9: own house →
  select and leave the tab, Ctrl+Shift → demolish; house plan; field plan; erase drag removes plans only).
  `cursorOverlay(world, hand, mode, houseType, tile, eraseDrag)` returns `CursorMark{tile, kind}` for G2-16c.
- **G2-16a** (`2528a54`, merged `910060f`): `sim::DemolishHouse` appended to `Command`; `World::demolishHouse` =
  `setRepair(false)` (owner and alive check) + the existing `destroyHouse`; scenario order `demolish` and
  `build_demolish.json`. Hooked to Ctrl+Shift erase (`316f6ad`).
- Quick suite: 961/961 on `main`.

## Decisions

- The tile subject carries house construction conditions instead of giving plan-made houses scenario ids.
- Esc leaves the build tab when open; otherwise it closes the game as before.
- Hint hotkey suffix reuses the army panel's format (`hintWithKey`, now duplicated in `army_panel.cpp` and
  `build_panel.cpp`).
- An erase click on an own house selects it and leaves the build tab (H4 confirmation comes in G2-19).
- G2-15 split into a (data, ui) and b (game); G2-16 into a (sim demolish), b (game input), c (render overlay).

## Open

- Owner checks in game: the build tab layout (title label sits inside the page below Back, B11 says beside it), the
  house hint `name + " " + text 313`, the hotkey suffix, and placing plans by click and drag.
- `HouseDestroyed.byHand` is the owner on a demolish; check for statistics later.
- Road phase 4 resumes on hand-over, not at the 30-tick loop end; §10 item 17 has no scenario (both in the backlog).
- M14 (replay and spectator ignore build modes): no such notion exists yet.
- Session 73's open items still stand.

## Next sessions

1. **G2-16c**: render the cursor overlay. Needs a render path the code lacks: a list of cyan wire quads following
   tile heights (only `TerrainRenderer::drawHighlight` with a fixed colour exists, called in `GameSession::draw`,
   `game_session.cpp:107-109`) and GUI sprites 479–482 in the map (they exist only in the screen-space UI atlas;
   either project tile positions to screen and draw through the UI list, or add a world archive). `GameInput` needs a
   getter for `m_dragErase`. Mapping slice first.
2. G2-17 to G2-19 (plan render, construction render, house panel site page with H4).
3. G2-14c needs a hit-tick measurement in the original (ask the owner).

## State

- Branch: `main` pushed; all session branches merged and pushed; worktree `KamReimagined-demolish` removed.
- Not reviewed: `c45fb84..main`, grown by this session's ~1,000 added lines in `src`.
