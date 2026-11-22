# 2026-11-09: session 75, G2 implementation 10 (G2-16c to G2-18a)

## Scope

- In scope: G2-16c (cursor overlay render), G2-17 (plans and fences), G2-18 (construction render).
- Out of scope: G2-18b onwards; the session stopped at the main-context notice point.

## Done

- **G2-16c** (`0ec803b`, merged `15a769b`): GUI.rxx is the fourth world sprite archive (`WorldArchive::Gui`, parsed a
  second time in `application.cpp`, the UI keeps its own copy). `TerrainRenderer::drawTileOutlines` draws the cyan
  quads after the sprite pass; `GameSession::addCursorMarks` adds GUI 479–482 at the top sort key. `Application::render`
  builds the marks with `cursorOverlay` and the new `GameInput::dragErase()`.
- **G2-17a** (`a8d4729`, merged `e2312b2`): ground decals. `SpriteRenderer::drawDecals` (through `WorldSpriteLayer`)
  draws `render::GroundDecal{x, y, DecalShape, slot}` instanced from the sprite atlas, with heights from
  `TerrainRenderer::heightsTexture()`; shapes Markup (two diagonal strips), N/S edge and W/E edge with the texture
  crop. Drawn between terrain and sprites. Geometry from the new
  [plan-markup-geometry.md](../../../research/kam-remake/plan-markup-geometry.md) (`335060e`).
- **G2-17b** (`bdb8571`, merged `1271bab`): `src/game/src/ground_decals.*` builds the decal list (field plan markups,
  house plan rope 105/117 on the build-area outline) for the local hand, culled to `visibleTiles`. Plan tablets
  (`guiIcon - 50`) sort with objects by their ground point, culled by the widened unit clip. Cursor marks now use the
  original's bottom-edge placement (`RenderSpriteOnTile`).
- **G2-17c** (`c4e1343`, merged `7a54f1f`): wood fences round Fenced/Digged regions and corn/wine field fences, for
  every hand, appended before the plans. Mission fields reach `world.fields()`, so they get fences too.
- **G2-18a** (`9b9f7f5`, merged `36fb546`): `RxxSprite::teamMask` → `mask` (`hasMask`); `render::houseBuildSteps`
  (C2, 0..65535, header `house_build_steps.hpp`) with tests; real-data test
  `house_body_mask_kam_remake_test.cpp`: all 29 house bodies (wood and stone, `Houses_a.rxx`) hold mask values
  `255 - round(v / Steps × 255)` with round-half-to-even, as Delphi rounds. No body above 400 is contaminated.
- Quick suite: 964/964 on `main`.

## Decisions

- World-space GUI sprites go through the world sprite layer (pivot, zoom, lift and sorting already solved there),
  not through the UI list.
- Plans and fences are flat GUI-textured quads following terrain heights, one instanced program in `SpriteRenderer`
  (it owns the atlas), so `TerrainRenderer` and `SpriteRenderer` stay unaware of each other.
- Cursor quads and marks lie over the sprites; fences lie under plans.
- houses.dat picture ids are 0-based slots here, so Remake's `woodPic + 1` is slot `woodPic`; the supply sprites
  Remake numbers `260 + n - 1` and `267 + n - 1` (1-based) are slots `259 + n - 1` and `266 + n - 1`.

## Open

- Owner checks in game: cursor marks and tablet placement, rope/markup/fence texture orientation (UVs inferred from
  the original's code), the vertical fence crop (the implementer cropped from the sprite bottom where the research
  formula looked inverted), and session 74's build tab items.
- Fog order of plans versus the original, and C8 (no house selection outline exists): recorded in the design note §7.
- Session 74's open items still stand.

## Next sessions

1. **G2-18b**: in `collectHouses` (`src/render/src/world_sprite_layer.cpp:143-192`) draw a Wood/Stone site as the wood
   body (slot `woodPic`) then the stone body (slot `stonePic`), each with its reveal step from `houseBuildSteps`, and
   the supply sprites at `buildSupply[0|1][n-1]` (Remake: `cornerX = aLoc.X + MoveX/40 - 1`, bottom
   `cornerY = aLoc.Y + (MoveY + SizeY)/40 - 1 - height(node Y+1, X)`, convert as the ware piles already do). The
   reveal needs a per-instance value: `SpriteInstance` is a 16-byte ivec4 with no spare field (`.w` sortKey is
   CPU-only); the mapping recommended a 32-byte instance. Shader discard when `mask ≤ (1 - step)`; bodies drawn with
   team 0. `HouseDrawItem` gains build fields at the end (positional init in tests); `addHouses` in
   `unit_sprites.cpp:390-404` stops filtering to Done; `houseSpriteReach` must cover `woodPic` and the supplies.
   Fresh mapping slice first (code moved this session).
2. G2-19 house panel site page, repair toggle and H4 demolish confirmation.
3. G2-14c needs a hit-tick measurement in the original (ask the owner).

## State

- Branch: `main` pushed; all session branches merged.
- Not reviewed: `c45fb84..main`, grown by this session's ~800 added lines in `src`.
