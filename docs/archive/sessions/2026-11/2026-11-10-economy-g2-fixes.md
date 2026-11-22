# 2026-11-10: session 77, G2 in-game fixes (G2-20 to G2-26)

## Scope

The fix queue from [g2-ingame-fixes.md](../../recon/economy-recon/g2-ingame-fixes.md), plus two of the owner's findings
from this session: checkerboard shadows and a thin build cursor.

## Done

- **G2-20** (merged `fix/render-overlay-dirty`): `TerrainDirtyMask::Overlay`. A private `World::setTileOverlay`
  carries every play-time overlay write (field work, entrance road, `destroyHouse`) and marks the tile's vertex.
  `TerrainRenderer::update` refreshes overlays on the rect plus a 1-tile ring. The load mask adds Overlay. Tests are in
  `road_task_test.cpp` (dirty rect on Dig1/Dig2 ticks) and `terrain_gpu_test.cpp` (incremental equals full upload).
- **G2-21** (`fix/sim-builder-offer-walk`): Remake pairs a house-to-unit delivery on plain walk passability, from the
  tile below the offer's entrance to a tile within radius 1 of the unit (KM_HandLogistics.pas:1205-1226). Road is
  needed only house-to-house. `roadOffer` is gone. `build_road_store_no_road.json` lost `knownBug` and pins the same
  ticks as `build_road_work`. Research rows 121 and 126 of `economy-construction-road-field.md` are corrected.
- **G2-22, G2-23** (`fix/sim-dig-anim-hit-cycle`): site digging plays Work1. A hit is 5 + 6 = 11 ticks, the spot
  change is decided at the end of the swing, and arrival adds a 1-tick turn stay. `site_supply_test.cpp` pins the
  Remake numbers. There is no save version bump because the layout is unchanged. A version-43 save made mid-hit at
  `hitStage == 2` is refused on load (pre-release, no migration).
- **G2-24** (`fix/ui-build-tab-look`): `addFlatButton` paints a bevel with Remake's button alphas (edge 1.0,
  back 0.5), a 0x40 white hover and a 1 px outline when down, with no shift. The tab has a title beside Back (text 107,
  Metal, 138×36) and icons at native size. Rows B2-B4 are corrected. `Control::middle` adds vertical centring to
  labels.
- **G2-25** (`fix/game-cursor-x-tablet`): in plan modes every hovered tile gets OkQuad or Block. The plan tablet sits
  at entrance + (1, 1). Row W4 is corrected.
- **G2-26, thick cursor** (`fix/render-thick-tile-outlines`): cursor tile frames are screen-space quads
  `2 × texelScale` px wide with a 1 px soft edge, like Remake's `glLineWidth(Zoom * 2)` with GL_LINE_SMOOTH.
- **G2-26, soft shadows** (`fix/game-gui-soft-shadows`): the world layer and the UI load `GUI_a.rxx`. The checkerboard
  was on plan markup and fences only, and houses and units already used `*_a.rxx`. The evidence is in
  [sprite-soft-shadows.md](../../../research/kam-remake/sprite-soft-shadows.md).
- `main` builds without warnings and the quick suite passes 970/970.

## Decisions

- Thicker cursor frames and soft GUI shadows match Remake's defaults, so they are not deviations.
- `GUI_a.rxx` is used for the UI too, as in Remake. It differs from `GUI.rxx` only in the softened markup ids.
- Refusing old mid-hit saves counts as acceptable before the first release.

## Open

- The owner checks in game: roads, fields and digging now show, plus the dig animation, build tab look and title
  wrap, red X, tablet position, cursor frame width at several zooms, and soft fence shadows. Then G2's remaining look
  items, and close G2.
- Small leftovers are in the backlog ("G2 fix leftovers").
- Stale agent worktrees under `.claude/worktrees/` from this and earlier sessions are still registered.

## Owner's second in-game check (end of session, not diagnosed)

1. **Road digging still never ends.** The grass now turns to earth (G2-20 works), but the builder keeps digging
   forever. G2-21's scenario passes, so the in-game case differs from `build_road_store_no_road`. Reproduce the owner's
   layout first.
2. **Plan placement flicker.** Placing a house in Remake single player shows the plan at once, and the cursor
   frames vanish in the same frame. Ours always behaves like Remake multiplayer with a tiny delay: the cursor frames
   vanish, then the plan appears a moment later, which shows as a flash. Keep the cursor gizmo until the plan appears,
   or apply local commands in the same frame, keeping lockstep determinism.
3. **Site page scale.** The house panel's site page ("house under construction", wood and stone still needed) is
   drawn too large compared with Remake. Check the fonts and positions against Remake.
4. **House page.** The icons are still shifted up and left, and the house picture is stretched. The ware slots do not
   highlight and take no left or right clicks; in Remake these block a ware's delivery or order it taken out. Check
   whether the slot actions were left for G3+ in the backlog (G1 left the panel buttons for later) or belong to G2.

Next session: diagnose 1-4 (read-only slices, 1 by reproduction), then fix them, then the owner's look again and
close G2.

## State

- `main` is pushed and every session branch is merged.
- Not reviewed: `c45fb84..main`, now grown by about 250 lines in `src`.
