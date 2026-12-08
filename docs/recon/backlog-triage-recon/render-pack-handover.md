# render-pack handover

Branch `fix/render-pack`: B-070 and B-078 committed and removed from `docs/backlog.md`; full quick suite green
(1332 tests); the GPU sprite tests (`render.gpu.*`, which link the sprite and decal shaders) pass too. B-072 is open.

## B-070 (done)

- Remake draws the WalkArm layer only for the types in `TKMUnitSpec.SupportsAction` (`KM_ResUnits.pas:283-319`,
  `KM_Units.pas:509-514`): serf, woodcutter, farmer, fisher, stonemason. The breeder's unit.dat WalkArm slot holds
  an axeman's frames.
- Fix: `units.json` `walkArm` flag (citizens only; parser `src/data/src/unit_types.cpp`, test in
  `tests/data/unit_types_test.cpp`); `sim::handLayerOf` takes the type definition and returns the empty hand only when
  `walkArm` holds. Field-work layers are unchanged (only walkArm types do field work).

## B-078 (done)

- Remake draws the fog after all sprites (`KM_RenderPool.pas:314-354`, `RenderFOW` last).
- Unit sprites (`src/game/src/unit_sprites.cpp` `push`) had `reserved0 = 0`, i.e. no fog at all; they now use
  `fogFootCode(Ground)` with the terrain lift, as houses and trees do. Projectiles take the fog of their ground track.
- Decals (fences, markup) took one tile-wide shade; they now get `vGround` from the vertex shader and use the
  shared `kFogAtGround` (`src/render/src/sprite_renderer.cpp`).

## B-072 (open, not reproduced from the data path)

Checked, and all of it looks right:
- Panel recruit cell: icon `141 + 13 = 154` (`src/game/src/house_panel.cpp:375`), the same as Remake's
  `GetGUIIcon` (`KM_ResUnits.pas:381-393`); position `(155, top + 50)`, 28x38, the same as Remake's
  `Button_BarracksRecruit` (`KM_GUIGameHouse.pas:494-498`); drawn in `src/ui/src/house_panel.cpp:473-483`.
- Worker icon at the top of the panel: the barracks has `worker: recruit`, so it shows icon 154, greyed because a
  barracks never has a worker (`citizen_home.cpp:257`). Remake does the same: `KM_Units.pas:471` skips `SetWorker`
  for the barracks, and `KM_GUIGameHouse.pas:1059` greys the button.
- Remake draws no recruit sprite in the world for a barracks.

Not yet checked: whether a down `addFlatButton` bevel (`tree.control(bevel).down = true`,
`ui/src/house_panel.cpp:258`) draws over its child icon; pressed arms cells would then lose their icons too. This
needs a look at the flat-button down rendering in the ui renderer.

Question for the owner: where exactly is the recruit missing: the barracks panel's recruit cell (right of the
arms grid, with the count), the greyed worker icon at the top of the panel, or something in the world? A screenshot
next to Remake's would settle it.
