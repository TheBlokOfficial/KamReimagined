# Camera and texture scaling

The rules behind deviation #7 in [deviations.md](deviations.md#d7). Remake research (the source of the numbers) is in [camera.md](../research/kam-remake/camera.md). Status: accepted and implemented; the 40 px tile is to be re-evaluated together with map object sprites.

**Filtering.** Terrain textures and sprites are drawn with nearest filtering: each texel is a block of screen pixels, with no edge smoothing. Sharp bilinear was rejected by the owner (session 8). At non-integer zoom the picture is not guaranteed to match an integer-scaled one, because there is no snapping to whole pixels.

**Scale.** A tile is 40 screen px at zoom 1: the 32-texel terrain texture is stretched 1.25x and sprites are 1:1. Start and reset zoom is 1; the range is 0.01 to 8, and the minimum follows the zoom-out rule under Bounds (Remake's `zbFull` mode). Shading is per texel (deviation #8).

**Zoom input.** All steps are multiplicative and instant, without animation. With S = 5 (Remake's default scroll speed, a future player setting):

- The mouse wheel multiplies zoom by 1 +/- sqrt((S+1)/11)/12 per notch, around the cursor, only over the view of the focused window. Zooming out is not the inverse of zooming in.
- PageDown (in) and PageUp (out) zoom continuously by 1 +/- (0.2 + S/20)*dt, dt in seconds, around the view centre. Backspace resets zoom.

**Scrolling.** Arrow keys and the window edge (4 px band) scroll at (0.5 + S/5)*10 tiles/s divided by zoom^0.8; the middle button drags. Movement is smooth and fractional.

**Bounds** (per axis). When the visible area on an axis is smaller than the map, the view edge stops at the map edge (last vertex), with no black beyond it. When the whole map fits on an axis, it is centred there with black bars on both sides. Zooming out stops when the whole map fits on screen on both axes (the axis that fits last fills the screen). TopPad, the margin at the top, is the highest elevation above the map's top edge (in tiles) plus 0.75 tile, as in Remake; on a flat map this leaves a 0.75-tile black strip above the map, the only exception to the no-black rule (owner decision).

Sources for Remake behaviour: `gui/KM_InterfaceGame.pas:583`, `gui/KM_Viewport.pas:120`. KaM (2000) had no zoom (1:1); Remake zooms continuously.
