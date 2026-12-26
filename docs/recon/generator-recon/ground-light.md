# Why hand-made relief looked softer than in KaM Remake

## Cause

The terrain fragment shader mixed the light of all four corners of a tile (bilinear). Remake draws each tile as two
triangles split NW-SE and interpolates the light linearly inside each. Vertex light agrees; the middle of a tile does
not. A fold running NW-SE has dark (or lit) NW and SE corners, and the bilinear mix pulled its middle towards the other
two corners, so the fold broke into one blot per tile.

## Source

- Remake, triangles 0-1-2 and 0-3-2 of the quad TL, BL, BR, TR: `KM_RenderTerrain.pas:431-442`.
- Remake, one light value per vertex drawn over those triangles from a 1-D gradient: `KM_RenderTerrain.pas:905-934`
  (light), `977-1006` (shadow); gradient `143-150`, the same curve as our `lightCurve`.
- Remake, light of a vertex: `KM_Terrain.pas:4551-4575`, the same formula as our `lightAt`.
- Ours: `src/render/src/terrain_shaders.hpp`, `brightnessAt`.

## Check against the map

`MapsMP/Complication in Simplicity`, around tile 128,126:

- Vertex light, Remake's formula against ours: mean difference 0.0075, largest 0.024 (on the -1..1 scale; rounding of
  the imported heights).
- Middle of a tile, triangles against four corners: mean difference 0.11 against a mean light of 0.19, largest 0.94.
- Light predicted from the map heights, correlated (high-pass, log brightness) with each picture:

| Picture | triangles | four corners |
|---|---|---|
| ours before | 0.374 | 0.421 |
| ours after | 0.459 | 0.407 |
| owner's Remake screenshot | 0.366 | 0.327 |

The absolute values are low because textures and objects are in the pictures; the order is what counts.

## What rests on what

- Source: the cause, the diagonal, the per-triangle interpolation, the equal vertex light and curve.
- Screenshots (taken with HDR, so only positions and continuity of folds): c1, c2, c3 now show the folds where the
  owner's do and as continuous.
- Would need a Remake screenshot without HDR: whether brightness, contrast and fold strength are equal.

## Kept differences

- Light stays quantised per tile texel (deviation #8). Remake shades per screen pixel. Below 32 pixels per tile (the
  owner's screenshots are about 29) a texel is smaller than a pixel.
- The four corner tiles of the map keep the four-corner mix, so that all map corners darken alike (deviation #8).

## Effect elsewhere

All terrain light changes inside tiles: mountains, water, snow, sand, map border fade. Vertex light does not change.
Sprites, fog of war and the minimap do not use this function.

## Pictures

`screenshots/generator/relief/c1-fixed.png`, `c2-fixed.png`, `c3-fixed.png` in the main checkout: editor, `--camera
x,y,0.7421 --window-size 1920x1080`, cropped to the 1020x722 frame of the originals.

ADR-0006 lists the bilinear light against triangle corner alpha as an open point; it can be closed.
