# Inn eaters drawn displaced: diagnosis

Read-only diagnosis from code; nothing built or run, so the cause is inferred from the code, not seen on screen.

## Cause

Our eater anchor is the walking-unit anchor (tile centre) plus the slot offset. Remake's eater anchor is the entrance tile's
top-left corner plus the slot offset. So our eaters are shifted by (+0.5 tile, +0.6 tile) from Remake's: half a tile
right and 0.6 tile down.

Remake (Observable, the pixel position):

- `D:\Projekty\kam_remake_ref\src\houses\KM_HouseInn.pas:156-157`
  `offX: array [0..2] of Single = ( -0.5, 0, 0.5);` and `offY: array [0..2] of Single = (-0.05, 0, 0.05);`
- `KM_HouseInn.pas:171-173` `gRenderPool.AddHouseEater(fPosition, fEater[I].UnitType, uaEat, AnimDir(I), animStep, offX[I mod 3], offY[I mod 3], ...)`
- `D:\Projekty\kam_remake_ref\src\render\KM_RenderPool.pas:1084-1086`
  ```
  cornerX := aLoc.X + aOffX + R.Pivot[id].X / CELL_SIZE_PX - 1;
  cornerY := aLoc.Y + aOffY + (R.Pivot[id].Y + R.Size[id].Y) / CELL_SIZE_PX - 1
                   - gTerrain.LandExt^[aLoc.Y + 1, aLoc.X].RenderHeight / CELL_HEIGHT_DIV;
  ```
  The foot is at (X-1+off, Y-1+off) in 0-based tile units. With the 1-based X, Y this is the top-left corner of the
  tile, with no centre term.
- A walking unit differs: `D:\Projekty\kam_remake_ref\src\res\KM_ResUnits.pas:188-189` `UNIT_OFF_X = -0.5; UNIT_OFF_Y = -0.4;`
  and `src\units\KM_Units.pas:503-504` `xPaintPos := V.PositionF.X + UNIT_OFF_X + ...`. The foot is at the 0-based tile
  centre (+0.5, +0.6). `AddHouseEater` does not use these constants. It subtracts a plain `- 1`.

Ours:

- `src/game/src/unit_sprites.cpp:27-28` `kFootX5 = kTileFifths / 2; kFootY5 = kTileFifths * 3 / 5;` (this is Remake's walking offset, 0.5 and 0.6)
- `src/game/src/unit_sprites.cpp:293-296`
  ```
  const auto column = static_cast<std::int32_t>(slot % 3) - 1;
  const std::int32_t footX5 = tile.x * kTileFifths + kFootX5 + column * kTileFifths / 2;
  const std::int32_t offsetY5 = column * kTileFifths / 20;
  const std::int32_t footY5 = tile.y * kTileFifths + kFootY5 + offsetY5;
  ```
  `kFootX5` and `kFootY5` are added here. Remake's eaters have neither.
- The sprite pivot is handled correctly: `unit_sprites.cpp:297-298` adds `sprite->pivotX` and `sprite->pivotY` (the same as Remake's `R.Pivot`). The slot table is correct: -0.5/0/+0.5 and -0.05/0/+0.05, `slot % 3`. The facing is correct: `eaterFacing[input] + slot / 3`, from `2k-1+idx div 3`. The eater is the Eat animation of the unit's own record. None of these is the cause.

Not verified: that `data::entranceTile(type, house.x, house.y)` (`unit_sprites.cpp:269`) is the same tile as Remake's `fPosition`.
My grep of `KM_House.pas` for `fPosition :=` found nothing. If the tile were wrong, the displacement would be a whole
tile, not half a tile. This is the first thing to check if the owner still sees a displacement after the fix.

The design text `docs/design/economy-g4-people.md:138` (I11) gives only the offsets, not the base. The implementer then
took the unit anchor as the base.

## Remake values to pin

| Item | Value | Source |
|---|---|---|
| Base | entrance tile (0-based x0, y0); foot x = x0 + offX, foot y = y0 + offY (tile top-left, not centre) | RenderPool.pas:1084-1085 |
| offX by slot mod 3 | -0.5, 0, +0.5 tile | HouseInn.pas:156 |
| offY by slot mod 3 | -0.05, 0, +0.05 tile | HouseInn.pas:157 |
| Height lift | one vertex: `LandExt[Y+1, X].RenderHeight / 33.333` (CELL_HEIGHT_DIV, `KM_Defaults.pas:14`). In 0-based terms the bottom-left vertex (x0, y0+1) of the entrance tile, for every slot, not interpolated at the foot | RenderPool.pas:1086 |
| Facing | wine 1, bread 3, sausage 5, fish 7, plus slot div 3 | HouseInn.pas:147-150 |

## Minimal fix

In `addEaters` (`src/game/src/unit_sprites.cpp:293-296`) drop the foot constants:
`footX5 = tile.x * kTileFifths + column * kTileFifths / 2` and `footY5 = tile.y * kTileFifths + offsetY5`.
The final y is then `liftedPixelY(view, footX5, footY5) + sprite->pivotY`. Optional exactness: Remake takes the lift at one
vertex, the bottom-left vertex of the entrance tile, not bilinear at the foot. The bilinear lift at the shifted foot
differs by a pixel or two on slopes. Pinning the vertex needs a small helper next to `liftedPixelY` (~10 lines). I
recommend doing it only if slopes look wrong.

The sort key (`unit_sprites.cpp:300`, `(tile.y + 1) * kTileFifths + offsetY5 + slot`) is independent of the foot and
stays as it is. Check by eye that the eaters still draw over the inn after the move up and left.

No test is needed: this is a pixel position choice (CLAUDE.md Tests: not tested before the owner accepts it).

## Files and size

| File | Size (read/write) |
|---|---|
| `src/game/src/unit_sprites.cpp` (`addEaters`, lines 257-303, `liftedPixelY` 662-684) | 100/4 (about 30 if the vertex lift helper is added) |

Fits one small fix; fold it into an existing `game` fix slice (contract Slice cuts).
