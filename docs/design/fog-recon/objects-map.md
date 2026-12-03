# Fog shading of map objects: code map

Pinned to commit `ac5b8e05fd642e0fe91fd9e7b03076b2a5e10e78` (main, clean). Remake paths are in `D:\Projekty\kam_remake_ref` (checkout c24539f, behaviour r16397).

## A. Remake: which fog value an object uses

**Observable.** FOW is one overlay drawn AFTER all sprites, multiplying whatever is on screen (`GL_ZERO, GL_SRC_COLOR`) with the per-vertex Revelation texture (interpolated over the terrain mesh). So trees, houses and units are shaded per pixel by the fog of the ground point under that pixel (screen position, lifted by terrain height), tall crowns included. Sprites are drawn white: "FOW is rendered over the top so no need to make sprites black".

`src/render/KM_RenderPool.pas:336-354`
```
    fRenderList.Clear;
    CollectTerrainObjects(clipRect, gTerrain.AnimStep);
    ...
    gHands.Paint(clipRect, aTickLag); // Units and houses
    gProjectiles.Paint(aTickLag);
    ...
    fRenderList.SortRenderList;
    fRenderList.Render;
    ...
    fRenderTerrain.RenderFOW(gMySpectator.FogOfWar);
```
`src/render/KM_RenderTerrain.pas:1062-1076` (blend mode of the overlay)
```
  glColor4f(1, 1, 1, 1);
  if aUseContrast then begin glColor4f(0, 0, 0, 1); TKMRender.BindTexture(fTextB); end
  else begin glBlendFunc(GL_ZERO, GL_SRC_COLOR); TKMRender.BindTexture(fTextG); end;
  fog := @TKMFogOfWar(aFOW).Revelation;
```
`src/render/KM_RenderPool.pas:1210-1213` (sprites carry no fog shade)
```
  with gGFXData[aRX, aId] do
  begin
    // FOW is rendered over the top so no need to make sprites black anymore
    glColor4ub(255, 255, 255, 255);
```

**Internal (cut-off, not shading).** An object is skipped entirely when the revelation of its own VERTEX (X, Y), the vertex the object stands on, is at or below FOG_OF_WAR_MIN (RenderRevelation, the array that reaches 5 tiles further than Revelation). Same test for all sprites (`RenderSprite` rounds the foot position to a vertex).

`src/render/KM_RenderPool.pas:570-578`
```
procedure TKMRenderPool.RenderMapElement(aIndex: Word; aAnimStep,pX,pY: Integer; ...);
begin
  if (gMySpectator.FogOfWar.CheckVerticeRenderRev(pX,pY) <= FOG_OF_WAR_MIN) then Exit;// Do not render tiles fully covered by FOW
```
`src/render/KM_RenderPool.pas:1201-1205`
```
  tX := EnsureRange(Round(aX), 1, gTerrain.MapX);
  tY := EnsureRange(Round(aY), 1, gTerrain.MapY);
  //Do not render if sprite is under FOW
  if not aForced and (gMySpectator.FogOfWar.CheckVerticeRenderRev(tX, tY) <= FOG_OF_WAR_MIN) then
```
`src/game/KM_FogOfWar.pas:382-398` (vertex value, static fog: 255 or 0)
```
function TKMFogOfWar.CheckVerticeRev(aRevArray: PKMByte2Array; const X,Y: Word): Byte;
  F := aRevArray^[Y,X];
  if fDynamicFOW then
    if (F >= FOG_OF_WAR_ACT) then Result := 255 else Result := (F shl 8) div FOG_OF_WAR_ACT
  else
    if (F >= FOG_OF_WAR_MIN) then Result := 255 else Result := 0;
```
**Internal (animation only).** A tree stops animating when the max of its tile's four corners (CheckTileRevelation) is <= 128 (dynamic FOW only):

`src/render/KM_RenderPool.pas:606-610`; `src/game/KM_FogOfWar.pas:457-474` (max of vertices (X-1,Y-1), (X,Y-1), (X,Y), (X-1,Y)).

**Object position.** Remake object tile (X, Y) (1-based) is drawn with foot at `gX = pX + (pivot.X + size.X/2)/CELL_SIZE_PX`, `gY = pY + (pivot.Y + size.Y)/CELL_SIZE_PX`, pX = X-1, so the foot is near vertex (X-1, Y-1) 0-based, the tile's top-left corner:

`src/render/KM_RenderPool.pas:616-621`
```
    pX := aLocX - 1;
    pY := aLocY - 1;
    gX := pX + (rxData.Pivot[Id0].X + rxData.Size[Id0].X/2) / CELL_SIZE_PX;
    gY := pY + (rxData.Pivot[Id0].Y + rxData.Size[Id0].Y) / CELL_SIZE_PX;
    cornerX := pX + rxData.Pivot[Id].X / CELL_SIZE_PX;
    cornerY := pY - gTerrain.RenderHeightAt(gX, gY) + (rxData.Pivot[Id].Y + rxData.Size[Id].Y) / CELL_SIZE_PX;
```

## B. Our code

**Fog texture.** One RG8 texel per map VERTEX; R = 0 unexplored, 128 (`kFogGreyLevel`) explored not visible, 255 visible; each vertex = max of the up to 4 tiles around it (already dilated). Bilinear, bound at unit 2 in both the sprite and decal passes.

`src/game/src/fog_texture.cpp:17-41` (tile levels, then vertex = max of its tiles)
```
        // Tile levels first, then each vertex takes the maximum of its tiles.
        ...
        for (std::size_t vy = 0; vy <= h; ++vy) { for (std::size_t vx = 0; vx <= w; ++vx) {
                std::uint8_t level = 0;
                for (ty = vy == 0 ? 0 : vy - 1; ty <= vy && ty < h; ++ty)
                    for (tx = vx == 0 ? 0 : vx - 1; tx <= vx && tx < w; ++tx)
                        level = std::max(level, levels[ty * w + tx]);
                out.vertices[(vy * vertexW + vx) * 2] = level;
```
`src/render/include/kr/render/terrain_renderer.hpp:121-129` documents the layout; `fogTexture()` is public.

**Terrain per texel.** Vertex shader fetches the 4 corner levels per tile (`flat out vec4 vFog`), the fragment shader interpolates them linearly over the triangle the texel centre falls in, diagonal chosen adaptively (joins the two corners that differ least, tie = NW-SE). Explored (level>0) and visible (level>=0.999) are interpolated as separate coverages, then `fogShade`.

`src/render/src/terrain_shaders.hpp:98-99` (vertex: `vFog = vec4(texelFetch(uFog, tile, 0).r, ...(tile+(1,0)) ... (tile+(0,1)) ... (tile+(1,1))`)
`src/render/src/terrain_shaders.hpp:282-300`
```
vec2 fogAt(vec2 local) {
    vec2 centre = texelCentre(local);
    float u = centre.x;  float v = centre.y;
    vec4 w;
    if (abs(vFog.x - vFog.w) <= abs(vFog.y - vFog.z)) {
        w = u >= v ? vec4(1.0 - u, u - v, 0.0, v) : vec4(1.0 - v, 0.0, v - u, u);
    } else {
        w = u + v <= 1.0 ? vec4(1.0 - u - v, u, v, 0.0) : vec4(0.0, 1.0 - v, 1.0 - u, u + v - 1.0);
    }
    vec4 explored = vec4(greaterThan(vFog, vec4(0.0)));
    vec4 visible = vec4(greaterThanEqual(vFog, vec4(0.999)));
    return vec2(dot(w, explored), dot(w, visible));
}
```
`src/render/src/terrain_shaders.hpp:324-325`: `vec2 fog = fogAt(vLocal); oColour = vec4(fogShade(lit, fog.x, fog.y), 1.0);`

**Shared GLSL.** `src/render/src/fog_shading.hpp:15-29`: `fogShade(colour, explored, visible)` and `fogShadeLevel(colour, level)` (grey = luma mix 0.5 sat, x0.6 brightness), concatenated into the terrain, sprite and decal fragment shaders.

**Object shade today (the bug).** One shade per sprite, flat varying `vFogTile` (tile x+1 | (y+1)<<16), computed per instance on the CPU in `map_object_layer.cpp`:

`src/render/src/map_object_layer.cpp:60-63`
```
            // The anchor lies inside the object's own tile, whose fog darkens the sprite.
            context.out.push_back({anchorX + current->pivotX, anchorY - lift + current->pivotY,
                                   static_cast<std::uint32_t>(step), footY * kSortKeyScale, kRevealFull,
                                   fogTileCode(anchorX / kTile, anchorY / kTile)});
```
Anchor for a plain object is `tileX * kTile + 0` (`:75`, `kSingleSprite{{0,0,0}}` at `:31`), i.e. the TOP-LEFT CORNER of the tile = the vertex (tileX, tileY) the object stands on; `kTile` = 40 sprite px. The code then names the tile (tileX, tileY) and samples it (below), so the effective sample is tile-centre-ish and a 4-corner max, not the object's vertex. Grape/corn sub-sprites (`:29-30`) have anchors 10..30 px inside the tile, so they do lie inside it.

`src/render/src/sprite_renderer.cpp:97-110` (fragment shader, per-sprite)
```
    if (uFogOn && vFogTile != 0) {
        ivec2 tile = ivec2(vFogTile & 0xFFFF, vFogTile >> 16) - 1;
        float nearest = max(max(texelFetch(uFog, tile, 0).r, texelFetch(uFog, tile + ivec2(1, 0), 0).r),
                            max(texelFetch(uFog, tile + ivec2(0, 1), 0).r, texelFetch(uFog, tile + ivec2(1, 1), 0).r));
        if (nearest == 0.0) { discard; }
        float level = texture(uFog, (vec2(tile) + 1.0) / vec2(textureSize(uFog, 0))).r;
        colour = fogShadeLevel(colour, max(level, kFogGrey));
    }
```
`texture(uFog, (tile+1)/size)` samples at normalized (tile+1), i.e. texel-space (tile+1, tile+1) = the vertex (tile+1) texel CORNER between texels, hence the bilinear average of the 4 tile corners (the tile centre). `max(level, kFogGrey)` forces at least grey wherever any corner is explored, so a tree on a visible vertex next to a grey tile averages to a level between 128 and 255 and `fogShadeLevel` renders it between grey and plain; a tree on a visible vertex with a black neighbour becomes `level` ~ 64 clamped up to grey. Both match the owner's two reports.

**Instance plumbing.** `SpriteInstance` is two ivec4 (std430), `reserved0` = fogTileCode, `reserved1/2` unused (free).
`src/render/include/kr/render/sprite_renderer.hpp:96-111` (fields x, y [lift already subtracted], sprite, sortKey, reveal, reserved0..2).
Vertex shader pulls 6 vertices per instance from an SSBO by `gl_VertexID` (`sprite_renderer.cpp:22-57`): `vFogTile = second.y`; `screen = uOrigin + (instance.xy + corner)*uPixelScale`. No ground coordinate is passed.

**Batching.** One list (objects, houses, units, flags), stable-sorted once by `sortKey`, drawn with ONE `glDrawArrays` and one program (`sprite_renderer.cpp:474-512`; `game_session.cpp:181-209` `drawWorldSprites`: `setFogTexture` then `beginFrame`, `addFallingTrees`, `addWorldDrawList`). `uFog` is already bound at unit 2 in this pass (`sprite_renderer.cpp:504-506`; `layout(binding = 2) uniform sampler2D uFog` at `:67`) and `uFogOn` is set (`:491`). The heights texture is NOT bound in the sprite pass (only in decals), but the lift is constant per sprite and already known on the CPU.

**Who else uses it.**
- Map objects (trees, stones, mushrooms etc., incl. falling trees via `addFallingTrees`; fields' corn/wine standing sprites are map objects through `addObject`): `reserved0 = fogTileCode`.
- House sprites, own houses only, all layers + supply sprites: `world_sprite_layer.cpp:99-135` (`HousePlacement::fogTile`), set at `:245-247` as `fogTileCode(house.x, house.y)`, the position tile.
- Plan tablets: `game_session.cpp:278` `.reserved0 = render::fogTileCode(entrance.x, entrance.y)`.
- Units, flags, cursor marks, rally flag: `reserved0` stays 0, no shading (units are hidden by the `visibleTiles` filter in the CPU list build, `game_session.cpp:189-191`).
- Ground decals use a separate shader (`sprite_renderer.cpp:118-215`) with the same one-tile-per-decal shade: `texture(uFog, (vTile+1)/size)` then `fogShadeLevel`. Field ground, roads and tile overlays are terrain and use `fogAt`.

## C. Design findings

**Smallest change for the planned approach.** Sprite-only, no new bindings, no new buffers:
1. `SpriteInstance`: use `reserved1` for the sprite's foot ground point (map sprite px, no lift: foot x half-px `footHalfX/2` or x, foot y `footY`, both already computed in `addSprite`, `map_object_layer.cpp:57-58`) and `reserved2` for the lift (`lift`, already known). `reserved0` stays as the "fog on" flag (nonzero) or becomes the tile code only for the clamp. Houses get the same via `HousePlacement` (anchor, lift, and the foot y = bottom of the position tile row, matching the object rule for the clamp).
2. Vertex shader: pass `flat vec2 vFoot` (foot point) and `vLift`, and a per-fragment varying for the pixel's sprite-space position (`vTexel - atlas` plus the instance origin; or a `smooth out vec2 vGround` computed in the vertex stage as `instance.xy + corner + vec2(0, lift)`, the ground-plane position the pixel would have without terrain lift).
3. Fragment shader: `ground = vec2(vGround.x, min(vGround.y, vFoot.y))` (pixels above the foot row use the foot's y, so crowns never go black; pixels below the foot and left/right keep their own point). Divide by 40 to get vertex coordinates, fetch the 4 surrounding vertices with `texelFetch` and apply the SAME triangle weights and adaptive diagonal as `fogAt` (a shared `fogAtPoint(vec4 corners, vec2 uv)` moved into `fog_shading.hpp`), then `fogShade(colour, explored, visible)` replaces `fogShadeLevel(..., max(level, kFogGrey))`. Drop the `nearest == 0` discard: per pixel coverage already gives black where unexplored. Estimated ~60 lines (2 shaders, `map_object_layer.cpp`, `world_sprite_layer.cpp`, `fog_shading.hpp`, one test of the pure GLSL-twin not needed).
4. Bug 1 alone (foot on a visible vertex shaded grey) is fixed by step 3 for objects (sample point = the foot, which sits on the vertex), because the foot's vertex has weight 1 and level 255 there; and for the black edge, the foot row sample gives exactly what the terrain under the foot shows.

**Risks.**
- Heights: the terrain lifts vertices, so the ground under a pixel is not exactly `vGround` on a slope. Using the unlifted sprite coordinates (add the constant lift back) is exact only at the foot; for pixels far from the foot on a slope the error is bounded by the height difference (a few px) and only matters where the fog gradient lies. Cheap alternative: no correction at all (error is the same magnitude).
- Match with the terrain edge: if the weights differ even slightly from `fogAt` (e.g. plain bilinear `texture()` instead of the adaptive diagonal), an object on a gradient is visibly lighter or darker than the ground beside it. Reuse the same function; `texelCentre` quantisation (deviations #8, #12) applies to terrain texels, sprites sample continuously, so an object's gradient is smoother than the terrain's 32-px steps. Check what the owner prefers.
- Tall sprites: crowns clamp to the foot row, so a tree on a visible vertex next to black is bright to the top (intended). A tree whose foot is in black but crown over visible ground is black all over; fine (Remake would show the crown over visible ground, but the object is hidden by the vertex cut-off anyway, `KM_RenderPool.pas:572`). The `max(level, kFogGrey)` floor must be dropped or a tree on an unexplored vertex would be grey instead of black.
- Multi-tile / wide sprites: stones and large objects have a foot span of several px but one foot row, so the clamp row is the foot's y with each pixel's own x (not the foot x), so a wide sprite across the visible/black edge is still cut at the gradient like terrain, as the owner wants. Houses are 3x3-ish: foot row = bottom of the position tile; houses behind a gradient would darken per pixel horizontally but not vertically (roof stays lit).
- Falling trees and animated frames: the foot of the FIRST frame is used for lift; keep using it for the clamp (no jitter).
- Batching: unchanged (one draw, one program). No new texture binds. The only additions are two ints per instance (existing reserved fields, no layout change, but the sprite hash/equality tests compare these fields).
- Remake parity (Observable): per-pixel shading by the same terrain fog also reaches Remake's behaviour (overlay over everything) except Remake does not clamp crowns to the foot row, so there the crown of a tree standing at a black edge is partially black. The plan is a deviation toward legibility, not Remake; per CLAUDE.md a player-visible change goes to `docs/design/deviations.md` first.

**Open for the owner.** Whether pixels BELOW/beside the foot (stone width, house wall) get their own ground point (planned) or the foot's point entirely (simpler: shading per sprite at the foot vertex with bilinear; that alone fixes bug 1 and keeps bug 2 only for wide stones).
