# Fog of war S2b (render fixes): code map

Pinned to `main` 8377705 (S2 implementation is b1c81f8; HEAD changes only docs after it). Line numbers verified at this commit. Supersedes the stale parts of [s2-map](s2-map.md) (fog texture, `setFog`, `reserved0` now exist).

## Part A: terrain (items 1, 3, 4)

### A1. `fogShade` (src/render/src/fog_shading.hpp:9-23, whole function)

```cpp
inline std::string fogShadingGlsl() {
    return "const float kFogGrey = " + std::to_string(static_cast<int>(kFogGreyLevel)) + ".0 / 255.0;\n"
           "const float kFogGreyBrightness = 0.6;\n"
           "const float kFogGreySaturation = 0.5;\n"
           "vec3 fogShade(vec3 colour, float level) {\n"
           "    float luma = dot(colour, vec3(0.299, 0.587, 0.114));\n"
           "    vec3 grey = mix(vec3(luma), colour, kFogGreySaturation) * kFogGreyBrightness;\n"
           "    return level < kFogGrey ? grey * (level / kFogGrey)\n"
           "                            : mix(grey, colour, (level - kFogGrey) / (1.0 - kFogGrey));\n"
           "}\n";
}
```

`kFogGreyLevel = 128` is `terrain_renderer.hpp:33`. The two-tone edge (item 3) is the piecewise map: below 128 only brightness ramps (colour kept grey-green), above it saturation+brightness ramp.

**Callers (3, all GLSL, compiled from the same string):**
- terrain fragment `terrain_shaders.hpp:303` `oColour = vec4(fogShade(lit, vFog), 1.0);` (program built `terrain_renderer.cpp:325-328`, string order preamble, kTileInfo, fogShading, kTerrainFragment).
- sprite fragment `sprite_renderer.cpp:100` (program link `:376-378`, `{kVersion, fogShading.c_str(), kSpriteFragment}`).
- No other (decal fragment `sprite_renderer.cpp:184-197` has no fog).

### A2. Per-texel height light path (terrain_shaders.hpp)

Light is computed in the VERTEX stage per tile corner, passed `flat`, and interpolated per texel in the fragment stage:

```glsl
// :49-53 outputs
out vec2 vLocal;      // tile-local texel coordinate, 0..32, map orientation
flat out vec4 vLight; // corner lights: top-left, top-right, bottom-left, bottom-right
flat out uvec4 vLook; flat out uint vOverlay;
out float vFog;       // fog level, interpolated: the soft edge between levels
// :55-56 two triangles split along the NW-SE diagonal
const ivec2 kCorners[6] = ivec2[](ivec2(0,0), ivec2(1,0), ivec2(1,1), ivec2(0,0), ivec2(1,1), ivec2(0,1));
// :83-98 main (excerpt)
int tileIndex = gl_VertexID / 6;
ivec2 corner = kCorners[gl_VertexID % 6];
ivec2 tile = uFirstTile + ivec2(tileIndex % uRangeWidth, tileIndex / uRangeWidth);
ivec2 vertex = tile + corner;
vLocal = vec2(corner) * kTileTexels;
vLight = vec4(lightAt(tile), lightAt(tile + ivec2(1, 0)), lightAt(tile + ivec2(0, 1)), lightAt(tile + ivec2(1, 1)));
vLook = texelFetch(uAppearance, tile, 0);
vOverlay = texelFetch(uOverlays, tile, 0).r;
vFog = texelFetch(uFog, vertex, 0).r;          // :98 the current fog path
```

`lightAt(vertex)` (:71-81) reads `uHeights` (unit 0) at the vertex and its S and W neighbours; the four per-tile values are the SAME for all 6 vertices of the tile (flat), so the fragment gets all four corners.

Fragment (`:272-279`, `:296-304`):

```glsl
in vec2 vLocal;  flat in vec4 vLight;  in float vFog;          // :113-117
float brightnessAt(vec2 local) {                               // :275
    vec2 centre = texelCentre(local);   // :150: clamp(floor(local)+0.5, 0.5, 31.5)/32.0, texel centre in 0..1
    float light = mix(mix(vLight.x, vLight.y, centre.x), mix(vLight.z, vLight.w, centre.x), centre.y);
    return light >= 0.0 ? 1.0 + lightCurve(light) : 1.0 - lightCurve(-light);
}
void main() {                                                  // :296
    vec2 stepX = dFdx(vLocal);  vec2 stepY = dFdy(vLocal);
    uvec2 animation = animationSource(vLook.x & 0x3FFu, (vLook.x >> 10u) & 3u);
    vec3 colour = footprintAt(vLocal, stepX, stepY, animation);
    vec3 lit = clamp(colour * brightnessAt(vLocal), 0.0, 1.0);
    oColour = vec4(fogShade(lit, vFog), 1.0);                   // :303
}
```

So the per-texel scheme: bilinear of the 4 corner values at the TEXEL CENTRE (quantised to 32x32 per tile), independent of zoom and of the mesh split (the vertex shader's flat outputs ignore the diagonal). `vLocal` is the tile-local texel coordinate (0..32) already available in the fragment shader; the tile itself is NOT passed as a varying (only `vLook`/`vOverlay` flat per tile); `uMapSize` is a vertex-stage uniform (:42), `uFirstTile` too.

### A3. Fog binding and upload

- Unit: `terrain_renderer.cpp:80` `kFogUnit = 5`; bound `:490` `glBindTextureUnit(kFogUnit, impl.fog.get());` shader `terrain_shaders.hpp:40` `layout(binding = 5) uniform sampler2D uFog; // RG8, (W+1)x(H+1) vertices: R fog level` (declared in the VERTEX shader only; the fragment shader does not declare it yet).
- Created in `setTerrain` `:409-412`, GL_RG8, GL_LINEAR (the vertex shader uses `texelFetch`, so the filter is irrelevant for terrain; the sprite shader uses `texture()` on it, so LINEAR must stay for sprites):

```cpp
impl.fog = createDataTexture(GL_RG8, view.vertexWidth(), view.vertexHeight(), GL_LINEAR);
constexpr std::array<std::uint8_t, 2> kVisible{255, 0};
glClearTexImage(impl.fog.get(), 0, GL_RG, GL_UNSIGNED_BYTE, kVisible.data());
```

- `setFog` `:386-395`: ignores the call unless `vertexWidth == width+1`, `vertexHeight == height+1` and `rg.size() == vw*vh*2`; then `uploadRect(..., GL_RG, GL_UNSIGNED_BYTE, rg.data(), vertexWidth, 0, 0, vertexWidth, vertexHeight)`. `fogTexture()` `:382`.
- Layout (`src/game/src/fog_texture.cpp:9-40`, `fog_texture.hpp:11-17`): RG8 row by row, texel (vx,vy) at `(vy*(w+1)+vx)*2`; **R** = level 0 unexplored, `kFogGreyLevel` (128) explored not visible, 255 visible, computed per TILE first (`levels[]`), then each vertex = MAX of the up-to-4 tiles touching it (`:29-39`); **G** = 0 always (animation phase, S8). Also fills `visibleTiles` (1 byte/tile, `y*w+x`). Rebuilt in `GameSession::updateFog` (`game_session.cpp:139-150`) when tick or hand changed.

### A4. Deviations

- Per-texel light: **#8 "Cieniowanie per teksel"**, anchor `docs/design/deviations.md` `<a id="d8">` at L240, entry L241-245. It already says "to samo dla alfy rogów warstw przejść ... i proponowane dla mgły wojny" (proposed for the fog too), Status Przyjęte (sesja 3). Text: "światło i zaciemnienie krawędzi mapy kwantyzowane per teksel kafla (jasność w jego środku, interpolacja dwuliniowa z rogów), niezależnie od zoomu".
- **#12 Mgła wojny**, anchor `<a id="d12">` L97, entry L98-103; the "U nas" line (L101) is one long paragraph in Polish ending "... Projekt: [fog-of-war.md](fog-of-war.md)." It has no sentence on edge shape. Add the new sentence before "Odkrywanie animowane" or before "Projekt:". Status line L103 ends "... Implementacja w fazie 5." (Polish file: the added sentence must be Polish.) The #8 sentence "proponowane dla mgły" should become "zastosowane" for consistency (inference).

### A5. Design findings (item 4 and 3)

- **Where the per-quad adaptive diagonal fits.** In `main()` before `fogShade`: compute fog level from 4 corner fetches, not from the `vFog` varying. Needed in the fragment shader: `uFog` declaration (move/duplicate the `layout(binding = 5)` line into `kTerrainFragment`; unit 5 is bound for the whole draw), and the tile coordinate.
- **How the fragment knows its quad.** Add a `flat out ivec2 vTile` (= `tile`) from the vertex shader (cheap; or `flat out` of the 4 corner values `vFogCorners` fetched there with 4 `texelFetch`, which avoids declaring `uFog` in the fragment shader and keeps the lookup per tile). Position inside the quad: `vLocal` (0..32) quantised exactly like the light: `centre = texelCentre(vLocal)` (:150), gives (u,v) in 0..1 at texel centres, so the fog edge is per-texel quantised in the same way as the light (deviation #8).
- **Interpolation.** corners a=NW (u0,v0), b=NE, c=SW, d=SE (same order as `vLight`). Diagonal choice per quad: NW-SE diagonal pairs (a,d), NE-SW pairs (b,c); pick the pair whose two values differ least (`abs(a-d) <= abs(b-c)` choose NW-SE, tie rule to fix, e.g. NW-SE as the mesh). NW-SE split: u>=v -> triangle (a,b,d): `a + (b-a)*(u-v) + (d-b)*v`... (barycentric a*(1-u) + b*(u-v) + d*v) else triangle (a,c,d): a*(1-v) + c*(v-u) + d*u. NE-SW split: u+v<=1 -> (a,b,c): a*(1-u-v)+b*u+c*v else (b,c,d): b*(1-v)+c*(1-u)+d*(u+v-1). Values are 0..255 levels in R, normalised to 0..1, then ONE monotonic shade curve (item 3).
- **Item 3 (one curve).** `fogShade(colour, level)` must drive brightness and saturation from the same level, e.g. `t = smooth map of level`; saturation = mix(0.15 at grey .. 1 at visible) but at level < grey the saturation must not exceed the grey's (today below grey saturation is constant 0.5, above it mixes to 1, that is the two layers). Suggested structure: brightness(level) piecewise 0 -> 0.6 -> 1, saturation(level) piecewise 0.15 constant on [0,grey] -> 1 on [grey,255] stays; the greenish look at the black edge comes from the constant saturation, so with `kFogGreySaturation = 0.15` item 1 and 3 mostly resolve; if the owner still sees two layers, make saturation proportional to level below grey (0 at black). Pure decision of the implementer within the owner's text.
- **Shared file A/B:** `fog_shading.hpp` is also compiled into `sprite_renderer.cpp:100`; item 1/3 change to `fogShade` signature or constants affects sprites (Part B). Keep `fogShade(vec3, float)` signature stable so B needs no change. A quad-based `fogLevelAt` helper for terrain lives in the terrain shader only.
- **Sprite sampling stays bilinear** (`texture(uFog, (tile+1)/size)` at the 4-vertex mean). Item 4 does not need to change sprites, but a sprite on a tile with one lit corner of four gets level `(255+0+0+0)/4 = 64 (< grey)` darker than the terrain at the same tile (mismatch to keep in mind).
- **Risks:** (1) `vFog` and the `uFog` texelFetch can be dropped from the vertex stage, but the vertex stage's `vertex` coordinate for the right/bottom border corners is `W`/`H`; the fetch at `tile+corner` is always in range (texture is (W+1)x(H+1)). (2) Edge tiles' corners with level 0 at the map border. (3) fog texture is LINEAR but `texelFetch` ignores the filter. (4) `dFdx(vLocal)` footprint code unaffected.

## Part B: sprites and plans (items 2, 5, 6)

### B1. How fog darkening reaches sprites today

- `SpriteInstance.reserved0` (`sprite_renderer.hpp:90-93,108-109`): `fogTileCode(x,y) = (x+1) | (y+1)<<16`, 0 = not darkened.

```cpp
[[nodiscard]] constexpr std::uint32_t fogTileCode(std::int32_t x, std::int32_t y) noexcept {
    return static_cast<std::uint32_t>(x + 1) | (static_cast<std::uint32_t>(y + 1) << 16U);
}
```

- Shader (`sprite_renderer.cpp`): vertex `:36` `flat out int vFogTile;` `:44` `vFogTile = second.y;` fragment `:67-70` `layout(binding = 2) uniform sampler2D uFog;` `uniform bool uFogOn;` and

```glsl
vec3 colour = base.rgb * base.a * (1.0 - mask) + team * mask;          // :96
if (uFogOn && vFogTile != 0) {                                          // :97
    vec2 tile = vec2(vFogTile & 0xFFFF, vFogTile >> 16) - 1.0;
    colour = fogShade(colour, texture(uFog, (tile + 1.0) / vec2(textureSize(uFog, 0))).r);
}
fragColour = vec4(colour, 1.0 - (1.0 - base.a) * (1.0 - mask));          // :102
```

  The sample point `(tile+1)/size` is the midpoint between the texel centres of vertices `tile` and `tile+1`: the bilinear mean of the tile's 4 corners (a tile whose own level is 255 but neighbours 0 gets e.g. 255 only if all 4 corners are 255; corners are maxima of touching tiles so own tile >= any corner... a visible tile is 255 at all 4 corners). **No `discard` for level 0 exists.** Level 0 gives black (`grey * 0`), the black silhouette of item 2.
- Draw: `SpriteRenderer::draw(instances, camera, viewport, fogTexture)` `:452-490`, uniform `uFogOn` `:469`, `glBindTextureUnit(2, fogTexture)` `:482-484` (only when non-zero, else the sprite pass uses the stale unit 2). `WorldSpriteLayer::setFogTexture` (`world_sprite_layer.hpp:167-169`) set each frame at `game_session.cpp:200`; used at `world_sprite_layer.cpp:424` `m_renderer.draw(m_instances, ..., m_fogTexture)`.
- **Map objects** (`map_object_layer.cpp:49-64`): the only code that sets reserved0:

```cpp
// The anchor lies inside the object's own tile, whose fog darkens the sprite.
context.out.push_back({anchorX + current->pivotX, anchorY - lift + current->pivotY,
                       static_cast<std::uint32_t>(step), footY * kSortKeyScale, kRevealFull,
                       fogTileCode(anchorX / kTile, anchorY / kTile)});
```

  `addObject` (`:66-77`) calls it per sub-sprite from tile `(tileX, tileY)`; `collectMapObjects` `:143-160`. Falling trees go through the same `addSprite` (`:170-183`, `addSprite(context, element, tree.tileX * kTile, tree.tileY * kTile, frame)` at `:178`), so **falling trees ARE already darkened by ground tile** (via `fogTileCode`, the S2 note "not tinted" is out of date for the sprite path) but are NOT hidden by explored state and never filtered by hand (they are the local session's own `TreeFelled` events, `game_session.cpp:82-85`, all hands; felled tiles can be in unexplored area: they get level 0 = black, the same item-2 bug).
- **Houses** (`world_sprite_layer.cpp:106-112` `addLayer`): `out.push_back({..., place.sortKey, reveal})` with NO reserved0 -> **houses and site layers are never fog-darkened**, only hidden: `unit_sprites.cpp:474` `if (!isVisible(filter, context.view, {house.x, house.y})) return;` for every owner. `isVisible` (`unit_sprites.cpp:100-109`): empty list = all visible; off-map = hidden; else `visibleTiles[tileIndex] != 0`. Units (`:213`, `:407`, `:450`, `:464`) use the same filter, again no reserved0. `WorldDrawFilter` `unit_sprites.hpp:28-36`: `{ unitClip, visibleTiles }`, filled `game_session.cpp:188-189` with `m_fog.visibleTiles`.
- Fog per tile on the render/game side today: only (a) `m_fog.visibleTiles` (visible/not, game layer, byte per tile) and (b) the fog texture on the GPU (R level per vertex). There is **no per-tile explored byte** on the CPU; `FogBuffers` (`fog_texture.hpp:11-17`) would need an `exploredTiles` (or `levels`) vector (the `levels[]` local in `fog_texture.cpp:17` has exactly that; keep it in `FogBuffers`). `FogState::isExplored/isVisible(hand, tile)` `sim/fog.hpp:53-55` can be called from `game` per tile.

### B2. Where things are drawn and not filtered/tinted

| What | file:line | Hand known | Fog today | How to get fog for its tile |
|---|---|---|---|---|
| Falling trees | `game_session.cpp:202` `addFallingTrees(m_fallingTrees)`; `map_object_layer.cpp:178`; events `game_session.cpp:82-85` | no (all `TreeFelled`; local view) | darkened (reserved0) incl. black at level 0; not skipped | same as map objects: rule from item 2 (skip when no tile within 1 explored) |
| Map objects | `map_object_layer.cpp:61-63` (render, no fog access) | n/a | darkened, black at level 0 | render sees only the fog texture: needs a shader rule or a per-tile byte list passed in |
| Houses/sites (finished and site layers) | `world_sprite_layer.cpp:106-112`, `unit_sprites.cpp:468-507` | `house.owner` | not tinted, hidden if anchor `{house.x, house.y}` not visible | set reserved0 in `addLayer` (HousePlacement has anchor tile = `house.x,y` position tile) and relax `isVisible` for own? |
| Units | `unit_sprites.cpp:213,407,450,464` | `unit.owner` | hidden when not visible, not tinted | visible by construction for the local hand |
| House plan tablets | `game_session.cpp:234-280`, instance pushed `:265-268` `{.x,.y,.sprite,.sortKey}` (no reserved0) | `plan.hand != hand` returns at `:244`, so local hand only; plus `pending.addedHouses()` (queued, local) | full colour | entrance tile `entrance` (after `++entrance.x/.y`, `:251-252`) -> `fogTileCode(entrance.x, entrance.y)`; the grounded tile for the tablet, `groundX/Y/kTile` |
| House plan rope outlines | `ground_decals.cpp:90-120` `appendRope`, called `:155-173`, hand check `:156` `plan.hand != hand` | local only | decal fragment has no fog (`sprite_renderer.cpp:184-197`) | decal tile `(tileX, tileY)` is in the `GroundDecal` (x, y); decal pass binds `uHeights` on unit 1 only (`:517`), no fog texture bound |
| Field/road plan markup (X) | `ground_decals.cpp:138-153` | `plan.hand != hand` returns (`:141`), pending changes `change.hand == hand` (`:149`) | full colour | same as above |
| **Fences/field edges** | `ground_decals.cpp:32-88` `appendFences`, `fenceAt` `:38-49` (`world.fieldAt(...)`, tile lock Fenced/Digged) | **no hand filter: any owner's fields and fenced/dug tiles of every hand are drawn** | full colour, not filtered by explored | this is the "enemy field outline" of item 5 (plans proper are already local-hand only). Filter by explored (`FogState::isExplored(hand, tile)` per tile, or a `levels`/explored byte list); the `Fence` neighbour grid at `:60-66` is where a per-tile explored test fits |
| Rally flag / rally line | `game_session.cpp:286-313`, `317-341` (`house->owner`) | selected house, any owner | not tinted | optional: selected house is own/visible |
| Cursor marks (leave untouched) | `game_session.cpp:346-372` `addCursorMarks`, `sortKey = INT_MAX`; cyan quad `:127-133` `drawTileOutlines` | local cursor | full colour | do nothing (item 6: "the placement cursor stays full colour"). It shares `m_sprites->addSprites` with tablets |
| Hover highlight | `game_session.cpp:134-136` | local | none | leave |

### B3. Design findings and risks

- **Item 2 (sprites poking into explored ground).** The needed test, "any tile within 1 of the ground tile is explored", equals "max of the 4 corner vertex levels of the ground tile > 0" (the vertex R is the max over its touching tiles, and a tile's 4 corners together cover the 3x3 block around it; derived from `fog_texture.cpp:29-39`), so no CPU change is strictly needed for the *drawn-or-not* test: in the sprite fragment shader fetch the 4 corners with `texelFetch(uFog, ivec2(tile)+{0,1}x{0,1}, 0).r` and `discard` if the max is 0. But **the level to use for the surviving sprite** (grey when the own tile is unexplored, else the tile's own level) cannot come from the vertices (a corner max of 255 might come from a neighbouring visible tile while the own tile is unexplored). Options: (a) pass a per-tile level through `reserved0` (CPU `levels[]`, mapped in `fog_texture.cpp`), needing `render` to receive it (a CPU `std::vector<uint8_t>` per tile, a second small texture, or encoded into reserved0 high bits), or (b) shader-only: level = `max(minCorner, grey)` (min of the 4 corners is 0 on an unexplored tile with unexplored neighbours; wrong for a tile fully inside visible: min=255 fine). (b) is the simplest: `level = max(own-ish bilinear, grey)` when `maxCorner > 0`; tile visible/grey -> own bilinear >= grey automatically (corner max rule); unexplored tile with explored neighbour -> bilinear < grey -> clamp up to grey. That gives exactly the owner's rule without any CPU data: `if (maxCorner == 0) discard; level = max(bilinear, kFogGrey)`. Valid for map objects, falling trees, houses if they get reserved0. (inference, check against owner's view)
- **Houses/units are not covered by item 2's shader as is**: `addLayer` and unit instances never set reserved0 (houses: darken them with `fogTileCode(house.x, house.y)`; position tile vs the footprint, a roof overlapping black ground is the spec's open question L161-166 of fog-of-war.md). The filter `isVisible` at `unit_sprites.cpp:474` hides houses on grey tiles for every owner including the local hand's own (own houses are visible by construction). Changing it to explored is S6 territory; the fix slice only needs unexplored-never-black.
- **Item 5.** Plans (houses, field, road) are already local-hand only. What draws "enemy outlines in unexplored area" is `appendFences` (all hands, no fog check): this is the thing to filter, test `isExplored`/level per tile; no hand info is needed (fences have no owner: `fenceAt` reads `world.fieldAt` and terrain locks). Plan marks of the local hand on unexplored tiles: placement is rejected there (deviations #12 "tylko nieodkryte są odrzucane") but a plan can be left behind only in classic?; skip per decal anyway.
- **Item 6.** Plan decals (rope, markup, fences) are `GroundDecal{x, y, shape, slot}` (16-byte ivec4 buffer, no spare field; `static_assert(sizeof == 16)` `sprite_renderer.hpp:161`) and drawn by the decal program with `uHeights` only; tinting needs the fog texture bound in `drawDecals` (new binding, e.g. unit 2; the decal fragment has no varying for the tile: add `flat out ivec2 vTile` from `decal.xy`) and the same `fogShade` string compiled into the decal fragment shader (`:393-394` link list). Tablets: set `.reserved0 = render::fogTileCode(entrance.x, entrance.y)` in `addPlanTablets` (`:265-268`); the cursor marks stay without reserved0 (0 = not darkened).
- **Missing hand info:** none blocking. Plans carry `hand` and are filtered to the local hand already; falling trees and fences carry none but need none (they are world facts shown under the local fog). `GameSession::draw` has `hand` (`:112-116`) and `m_fog` for all helper functions.
- **Shared files between A and B:** `fog_shading.hpp` (shade curve used by terrain, sprite, and the new decal shader), `terrain_renderer.hpp:30-33` (`kFogGreyLevel`), `sprite_renderer.cpp` (sprite fragment :96-101 uses `fogShade`; part B edits the same function body and the decal shader at :184-197). Order: do A first (shade curve), B uses it.
- **Unverified:** `FieldKind`/Field owner fields (file not read); whether any code path other than classic/Dynamic leaves plans on unexplored tiles; the ordering of `drawDecals` vs fog texture availability (fog texture exists from `setTerrain`, `terrain_renderer.cpp:410`).
