# G2 in-game fixes: diagnoses (session 76, main at `b7fb8b8`)

The owner's first in-game check of G2 found the problems below. Each was diagnosed by a read-only slice (the road bug
by a reproduction). "Remake" means KaM Remake r16397 read from `D:\Projekty\kam_remake_ref`. Paths and lines are as
of `b7fb8b8` and are not updated. Fix slices are queued in the roadmap (G2-20 onwards).

## 1. Road digging never finishes (sim and render)

Reproduction: `tests/data/scenarios/build_road_store_no_road.json` on branch `fix/sim-road-dig-diag` (`50a49e5`,
marked `knownBug`). It is `build_road_work` without the road at the store. The stone is never taken and the tile stays
at Dig2. The builder loops in phase 4 (Work1, 30-tick stays) forever. There are two independent causes.

**Cause A (sim, logistics).** `src/sim/src/logistics.cpp:169-171` pairs a builder demand only with an offer whose door
tile has `WalkRoad` (`roadOffer`, from `ab3dcff`, citing research RF §4 line 126). A store with no road at its door
never serves a road builder.
- Spec L4 (`economy-g2-construction.md:144`) asks only for a walkable tile within radius 1 of the builder in the
  offer's Walk area.
- Research row `economy-construction-road-field.md:121` says "road-walkable" and cites TER:4107-4152.
- To settle first: a targeted Remake check of the start-tile test in TER:4107-4152 (`RouteCanBeMade` with `tpWalk`).
  If Remake does not need the road, drop `roadOffer` and keep `walkArea(from) != kNoArea` plus `besideIn` (~3 lines,
  no save change). If Remake needs it, Remake waits forever too, and only cause B is a bug.

**Cause B (sim → render, dirty tracking).** The sim advances the overlay correctly (Dig1 at +11, Dig2 at +22, then
Dig3, Dig4, Road). But `build_field.cpp` (78-87, 123-136, 180-224) and `World::refreshFieldWork` (61-64) never write
to `m_tickDirty`. `TerrainRenderer::update` refreshes overlays only for `TerrainDirtyMask::Kind`
(`terrain_renderer.cpp:392-404` → `:267`), and `Kind` is set only by the tile-kind command (`world.cpp:1540`) and at
load (`:1758`). So no road, corn or wine overlay change made during play ever reaches the screen.
- Fix: add `TerrainDirtyMask::Overlay` (`terrain_dirty.hpp:8-13`), mark it on every field-work overlay write (a
  helper in `build_field.cpp`), and make `update` refresh overlays on the rect plus a 1-tile ring.
- `TerrainDirty` is not saved, so there is no save change. A non-empty rect also triggers passability and a logistics
  pass (`world.cpp:1474-1481`): redundant here, harmless.
- Check the same path for the house-site entrance road (`build_dig.cpp:79-90`).
- A scenario cannot see the renderer, so this needs a C++ test.

## 2. Builder shows no animation while digging a house site (sim)

`src/sim/src/build_dig.cpp:66` sets `StayAction{.ticksLeft = 0, .locked = true}`, which leaves `anim` at Walk and
`animate` false. Remake uses `SetActionLockedStay(11, uaWork1)` on dig phases 3-6 (KM_UnitTaskBuild.pas:727-740).
- Fix: `.anim = data::UnitAction::Work1, .animate = true` and reset `animStep` when a tile's dig starts, as
  `build_hit.cpp:178-180` does (~3 lines).
- `anim` is already saved, but the state hash changes, so regenerate pinned hashes. Check that `kDigTicks` totals 44
  per tile (4 phases × 11).
- Hits (`build_hit.cpp:174-177`) and road/field work (`build_field.cpp` `fieldStay`) already animate.

House-site digging does not change the grass texture in Remake. Only the fence, the flattening (shading) and the
entrance road show. Ours matches that, once cause 1B is fixed for the entrance road.

## 3. Hit cycle is 11 ticks, not 12 (sim)

The full trace is in [economy-construction-hit-ticks.md](../../../research/kam-remake/economy-construction-hit-ticks.md).
In r16397 a hit is 5 wind-up + 6 swing = 11 ticks. The 1-tick stay (phase 4) is dead code. A spot change adds L + 1
ticks (L walk ticks, 1 turn tick). Repair is the same.
- Ours: `build_hit.cpp:21` `kHitStageTicks {5,6,1}` = 12, and on arrival it skips the 1-tick turn stay (`:144-147`).
- Fix: stages {5,6}, decide the spot change at the end of the swing, and add a 1-tick stay after arrival.
- This replaces G2-14c's measurement: the scenario pins 11 ticks per hit and 12 + L per spot change.
- Rows 2.7, 3.7 and open question 2 in `economy-construction-house.md` carry the old 12.

## 4. Build tab look (ui, game)

Compared against the owner's Remake screenshot.
- **Grid and mode buttons are raised stone bevels.** Remake uses `TKMButtonFlat` (KM_GUIGameBuild.pas:22-26,
  66-69, 78; paint KM_ControlsBase.pas:781-812): a dark `WriteBevel` fill, centred icon, white 0x40 hover overlay and a
  1 px white outline when pressed, with no press shift. Ours: `UiTree::addButton` always draws the stone button
  (`widgets.cpp:156`, `drawButton` 310-373), used at `build_panel.cpp:93,100`. Fix: a `flat` control kind
  (`addFlatButton`) for the 4 mode buttons and 28 house buttons. The grey look of the locked `?` (sprite 41) follows
  from this.
- **No title next to Back.** Remake `Label_MenuTitle` (KM_InterfaceGamePlay.pas:1354-1356): at 54,4 (+45,0 from our
  tab box at x 9), 138×36, `fntMetal`, left, word wrap, vertically middle, text 107, visible with Back (:597, :627).
  Design note B11 asks for it but `PanelUi` never built it (`panel_ui.cpp:41-43, 63, 74`).
- **Selected icon and cost icons stretched and misplaced.** Remake: selected at 0,40 and wood/stone at 67,40 and
  122,40, each a 32×32 box with the sprite at native size, centred (KM_GUIGameBuild.pas:57-62). Ours: `kSelectedBox`
  is centred at x 74 (`build_panel.cpp:14`, from design note B2), and `addIcon` (80-84) anchors all sides, which
  stretches the sprite and covers the wood cost. Fix: `kSelectedBox{0,40,32,32}` and no anchors in `addIcon`.
- Correct design note rows B2, B3 and B4 (`economy-g2-build-ui.md:27-29`).
- Header boxes, mode texts and the Back button already match.
- The owner's screenshot of ours showing only the Store unlocked is not a bug: only the Store starts unlocked, and
  School and Inn unlock when a Store exists (Remake KM_HandLocks.pas:62,75; ours `world.cpp:170-175`).
- To check once fixed: whether the army panel should use flat buttons too, and how "Wybór budynków" wraps in 138 px.
- Estimate ~90-130 lines in `widgets.*`, `build_panel.cpp` and `panel_ui.*`.

## 5. Road/field cursor shows no red X (game)

`src/game/src/build_cursor.cpp:84-90` pushes a mark in plan modes only when `canPlanField` is true. Remake
(KM_RenderPool.pas:1680-1693) shows TC_BLOCK (GUI 479) on every tile that can't take the plan, and during an erase
drag on every hovered tile. It also shows it first on unrevealed tiles (:1662-1664).
- Fix: erase drag → Block, else OkQuad or Block by `canPlanField` (~5 lines). Add the fog rule if the world exposes
  revelation.
- `addCursorMarks` placement already matches Remake.

## 6. House plan tablet one tile off (game)

`GameSession::addPlanTablets` (`game_session.cpp:203-219`) uses the 0-based entrance tile directly. Remake's
`AddHouseTablet` (KM_RenderPool.pas:698-712) uses the 1-based plan position with no `-1`, so its tablet stands one
tile right and one tile down, in front of the door. Every house is off by the same +40, +40 px.
- Fix: `tx = entrance.x + 1`, `ty = entrance.y + 1` for the ground point (and so the sort key) and the sprite
  position (~6 lines).
- Correct row W4 (`economy-g2-build-ui.md:64`).
- Remake also draws allies' tablets (KM_Hand.pas:1870-1877); ours draws the local hand only (out of scope).
