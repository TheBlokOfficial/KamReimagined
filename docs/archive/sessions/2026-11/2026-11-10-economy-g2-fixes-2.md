# 2026-11-10: session 78, G2 in-game fixes, round 2 (G2-27 to G2-32)

## Scope

The four findings of the owner's second in-game check (session 77 note), plus the owner's findings made during this
session: the storehouse page, the endless road and vineyard work, and corn fields that keep their grass.

## Done

- **G2-27** (`fix/game-plan-flicker`): `GameInput` set the build mode to Road in the click frame, while the plan is
  created at phase 8 of the next tick, so the cursor frames vanished up to 100 ms before the plan showed. The switch
  now waits until `tickCount()` passes the enqueue tick (`m_roadSwitchTick`). House clicks are ignored while it is
  pending. Remake single player applies commands at once, so this moves toward Remake and is not a deviation.
- **G2-28** (`fix/ui-house-panel-images`, `fix/ui-store-page`): house panel images (logo, site wood and stone, ware
  rows, worker, store cells) are drawn at native size and centred like Remake's `WritePicture`. The site counts use the
  Grey font, and the worker box is 32×32 at (60,41). Store cells are flat buttons with Remake's bevel and hover.
- **G2-29** (`fix/game-mission-add-ware-to-last`): the store gets its starting wares from `ADD_WARE_TO_LAST`. Without
  them TSK01's store was empty and builders waited for stone forever. Tests on TSK01 and TSK20 are in
  `original_map_test.cpp`.
- **G2-30** (`fix/sim-builder-wait-thoughts`): road phase 4 and wine steps 4–5 hold Work1 frame 0 (`waitStay`), as
  Remake's stay-still does, so a waiting builder no longer looks like it is digging. Ticks are unchanged.
- **G2-31** (`fix/render-field-ground`, plus a commit on `main`): the renderer takes a built field's ground tile from
  the field registry and the stage tables, with rotation 0 and no layers. `GameSession` passes it in, and
  `TerrainDirtyMask::Field` is set by `setField`, by the house dig and by a road over a field. The sim still stores no
  tile ids. No field growth exists yet.
- **G2-32, occupancy assert** (`fix/sim-occupancy-divergence`): the debug game aborted on every map within about 50 ticks
  ("occupancy grid diverged from the units"). `World::leaveHouse` called `startStep`, which cleared the entrance in the
  grid even when a unit stepping in held it. The entrance's holder is now restored, so the two units pass in the
  doorway as in Remake's WalkOut. A regression test is in `world_save_test.cpp`, and TSK20 (owner's seed), TSK01,
  TSK10, TPR05 and TPR12 run 5000 ticks clean. Remake's `IsExchanging` visual offset for this pass is not set (visual
  only).
- `main` builds without warnings, and the quick suite passes 974/974.

## Decisions

- The owner's decisions: per-ware block and take-out on the store and barracks stay in G5. Ordinary house slots are
  inert in Remake, so ours stay inert. Thought bubbles are G4. The barracks ware grid is not wanted now (backlog).
- The field look is derived in the renderer (option A) rather than stored as tile ids in the sim.

## Open (next session, G2-33)

1. **Slow stone delivery on TSK20.** The owner sees road builders waiting endlessly beside idle serfs. A headless
   harness on TSK20 (hand 0, store at 45,147 with 3999 stone, 6 free serfs, 3 road plans 1–3 tiles from the door,
   16 variants) always delivers, but only after 1500–2000 ticks. Suspects from reading, untested:
   - the logistics pass runs only when something marks it dirty (`world.hpp:639`);
   - `chooseBest` gives exact costs to only the 5 best bids, and when none has a route `logistics.cpp:269-270` breaks
     out of every remaining pairing for the hand (`logistics_cost.hpp:82-101`);
   - the demand leg routes to the builder's exact tile, not within radius 1 (`unit_walk.cpp:196`).

   Check Remake on the first two. The scratch harness (`loadMapFile` + `buildWorld`, plans via `World::enqueue`) was
   in the session scratchpad and may be gone, so rebuild it if needed.
2. **Release build fails under -Werror.** In `walk_connect.cpp:34`, `tiles` is unused with NDEBUG. Under -O2 there is
   an array-bounds warning from `TerrainStyle::layeredLook`.

3. **Plan placement still flashes (G2-27 not enough).** The owner sees the house cursor frames vanish at once, then
   red X marks on every footprint tile, then a moment later the plan appears and the X marks go. Wanted: the plan and
   the cursor change in the same frame, as in Remake single player. A likely cause, unverified: the tick applies the
   plan inside `session.advance`, and that frame renders the cursor still in House mode over the now occupied
   footprint (Block marks). `GameInput` switches to Road only in the next frame's update, and the plan's ropes and
   tablets may reach the screen a frame later. Diagnose the frame order (`application.cpp` advance and render,
   `game_input.cpp` `m_roadSwitchTick`, `build_cursor.cpp`, plan decals) first.

4. **Ware row draw order in the house panel.** The overlapping ware icons of a row (e.g. "W zapasie: Złoto", five
   chests) are drawn so the rightmost lies on top. The owner wants it the other way round, as in Remake. Check the draw
   order in Remake's `TKMWaresRow` paint (`KM_ControlsWaresRow.pas`) and reverse ours (`src/ui/src/house_panel.cpp`,
   ware rows near the `addIcon` calls).

5. **Entrance road appears too early on a site.** Ours lays the road texture under the future entrance once the
   builder finishes the first dug tile. In Remake it appears only when the builder digs the entrance tile itself.
   Diagnose against Remake's house area task (`KM_UnitTaskBuild.pas`, `TKMTaskBuildHouseArea`) and our site digging
   (G2-7a "droga pod wejściem", `build_dig.cpp`).

Then the owner checks the game again, and G2 closes.

## State

- `main` is pushed, and every session branch is merged and pushed.
- Not reviewed: `c45fb84..main`, now about 450 lines in `src`.
- Stale agent worktrees under `.claude/worktrees/` are still registered.
