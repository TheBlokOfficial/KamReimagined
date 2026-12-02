# Fog of war S2 (render): code and spec map

Pinned to `main` 0a71c4f. Our code and docs only. Line numbers verified at this commit unless marked.

## 1. Spec rows (verbatim)

`docs/design/fog-of-war.md`:

- L16-17: "**Classic.** As Remake single player: a tile once explored stays fully visible with everything on it, live; unexplored is black with a one-tile soft edge."
- L19-21: "**Dynamic, two layers.** *Explored* is permanent, as in classic. *Visible* is the tiles inside the current sight of the hand's units and buildings. Explored but not visible is drawn with a subtle grey (darkened and desaturated), never black."
- L48-51 (animation, S8 not S2): "Render-only. A newly explored tile and a tile changing between visible and grey each fade ... debug panel ... instant, fade 0.25 s, fade 0.5 s, fade 1 s, noise dissolve". S2 = instant only; phase channel may be written as 0 or left unused.
- L125: "In classic mode `viewers`, the source table and the memories are not kept: visible is defined as explored." So `isVisible` == `isExplored` in classic: classic needs no render special case.
- L161-166 (Render): "The game layer builds an RG8 texture of `(W+1)x(H+1)` vertices from the local hand's group: channel one 0 unexplored, a middle value grey, 255 visible; channel two the per-vertex animation phase. A vertex texture sampled bilinearly gives the soft edge exactly as Remake's per-vertex shading, with no vertex triangles. Terrain samples it per texel; sprites sample it at their ground tile. Whether that lights a whole house whose roof overlaps black ground, where Remake's screen-space multiply darkens it, is for the owner to judge once the first render is visible. `WorldDrawFilter::visibleTiles` (`game_session.cpp:174`) hides units; houses and objects outside visible tiles are ..." (line 166 continues; read L166-168 for the rest).
- L189 (S2 row): "Render, the first visible slice, merged right after S1: fog texture, terrain and sprite shading, black/grey, enemy units hidden outside visible".
- Left to later: S6 (L193) `seenHouses` ghosts; S8 (L195) animation variants + debug panel; S9 (L196) `seenTiles` last-seen objects/overlays/fields; S10/S11 player view of terrain, grey orders. So in S2 houses/objects in grey tiles are drawn live (or hidden), no memory.
- No numeric grey level in the spec ("a middle value"). Choose it in S2 (owner judges).

`docs/research/kam-remake/fog-of-war-player.md`:

- L19: Remake ramp: `round(i*1.0625-16)` clamped 0..255, nearest, 0 = pure black, 255 = untouched, ~15 and below = black. L18: multiply blend of the ramp, texcoord = vertex value/255, each tile quad shaded by the 4 corner values.
- L20: SP values are 0/255 only: one-tile gradient between black and revealed vertex; no fade on reveal in static mode.
- L21: unrevealed fully black, nothing behind shown. L22: Remake skips terrain tiles whose 4 corners are <= 80 and reveals radius+5 for render (no popping of large sprites). L23: sprites skipped when value <= 80 at sprite tile, else drawn full colour then darkened by overlay.

## 2. Code excerpts

**FogState API** (`src/sim/include/kr/sim/fog.hpp`):

- :17 `enum class FogMode : std::uint8_t { Classic, Dynamic };`
- :49 `FogMode mode() const noexcept`
- :50-51 `std::uint8_t groupOf(std::uint8_t hand) const noexcept;` (groupCount() for hand >= kMaxPlayers)
- :52 `std::size_t groupCount() const noexcept`
- :53-55 `bool isExplored(std::uint8_t hand, TilePos tile) const noexcept; bool isVisible(std::uint8_t hand, TilePos tile) const noexcept;` ("Both true for a hand >= kMaxPlayers; false off the map. Classic: visible means explored.")
- No raw plane accessor exists: planes are private (`m_explored` :92 bit per tile, `m_viewers` :96 uint16 per tile). The game layer must loop `isExplored/isVisible` per tile (a vertex (vx,vy) takes the OR/max over the up to 4 tiles around it, or the NW tile; choose). Reading: `World::fog()` at `src/sim/include/kr/sim/world.hpp:147` (`const FogState&`). Cost at 256x256: 65k calls x2 per rebuild; acceptable, rebuild only when needed (see 3).

**Per frame to render** (`src/game/src/match_screen.cpp:438-441`): `m_session.draw(m_map, m_input.camera().terrainCamera(), hover, selectedGroup, m_input.houseSelection(), marks, m_input.localHand(), pending);` So the local hand reaches `GameSession::draw(..., std::uint8_t hand, ...)` (`src/game/src/game_session.cpp:112-116`) directly; world is `m_world` (game_session.hpp:174), terrain renderer `m_terrainRenderer` (reference member :183), sprite layer `m_sprites` (:184, may be null).

**Draw order** (`game_session.cpp:117-135`): `glViewport`; `tick = m_world.tickCount()`; `m_terrainRenderer.draw(camera, map.size, tick)` :120; `drawGroundDecals` :122; `drawRallyLine` :123; `drawWorldSprites(...)` :124; cursor outlines :132; hover :134.

**Sprites filter** (`game_session.cpp:173-175`): `const WorldDrawFilter filter{.unitClip = unitClip(camera, view, terrain.width, terrain.height), .visibleTiles = {}};` (fed empty). Struct at `src/game/include/kr/game/unit_sprites.hpp:28-36`; `visibleTiles` is `std::span<const std::uint8_t>`, per tile `TerrainView::tileIndex`, non-zero = visible, empty = all. Helper `isVisible` `src/game/src/unit_sprites.cpp:100-109`; applied at :213 (units), :407, :450 (units/flags), :464 (bearer), :474 (house at `{house.x, house.y}`). So S2 hides enemy units and houses by filling a byte-per-tile buffer (own units/houses are always inside visible; other hands' allied units also).
Caveat: this hides ALL entities of any owner on non-visible tiles; own units stand on visible tiles by construction (sources), so fine. Map objects are drawn by `render/src/map_object_layer.cpp` via `m_sprites->beginFrame(terrain, camera, view, tick)` (`game_session.cpp:186`), not filtered.

**Terrain vertex/fragment** (`src/render/src/terrain_shaders.hpp`):
- :36-97 vertex: bindings `uHeights` 0 (:37), `uAppearance` 1 (:38), `uOverlays` 4 (:39); tile bindings: tileInfo 3 (:17), `uTiles` 2 (:103). Free texture unit: 5. Corners via `kCorners` and `ivec2 vertex = tile + corner` (:83-85); outputs `vLocal`, `vLight`, `vLook`, `vOverlay` (:48-51). `lightAt(vertex)` :69. A per-vertex fog value is fetched here with `texelFetch(uFog, vertex, 0).rg` (vertex texture (W+1)x(H+1) same size as heights) and passed as a `smooth out vec2 vFog` (interpolated across the triangle = soft edge, no texture filtering needed), or per-fragment with a sampler2D LINEAR at `(vertex_pos + 0.5)/size`, needing local-space position (`vLocal` / 32 + tile).
- :292-299 fragment end: `oColour = vec4(clamp(colour * brightnessAt(vLocal), 0.0, 1.0), 1.0);` is where the fog multiply/desaturate goes (`out vec4 oColour` :115).
- Uniform locations are cached in `Impl` (`impl.tickLocation` etc.), set in `TerrainRenderer::draw` `terrain_renderer.cpp:445-452`; textures bound :459-463 via `glBindTextureUnit(k...Unit, ...)`; `enum TextureUnit` at :73-79 (kHeightsUnit=0 ... kOverlaysUnit=4).

**Terrain renderer API** (`src/render/include/kr/render/terrain_renderer.hpp`): `setTerrain` :97, `update` :110, `heightsTexture()` :114, `draw(camera, viewport, tick) const` :118. Nothing about fog yet; add `setFog(width, height, std::span<const std::uint8_t> rg)` (non-const) and keep `draw` const reading the stored texture.

**Texture creation/update pattern to copy** (`src/render/src/terrain_renderer.cpp`):
- :81-92 `createDataTexture(GLenum internalFormat, w, h)`: `glCreateTextures`, `glTextureStorage2D`, NEAREST filters, CLAMP_TO_EDGE (comment: "Integer textures are incomplete with linear filtering"). For an RG8 normalized texture LINEAR is legal; make a variant or parameter.
- :95-105 `uploadRect(texture, format, type, data, rowLength, x0,y0,x1,y1)`: `glPixelStorei` ALIGNMENT 1, then `glTextureSubImage2D`, reset after. Use `GL_RG`, `GL_UNSIGNED_BYTE`; full upload each change is fine (257x257x2 = 132 KB).
- :382-386 creation in `setTerrain` incl. `glClearTexImage` since storage is undefined. Fog texture: create in `setTerrain` (size vertexWidth x vertexHeight), clear to 255,0 (everything visible, so a missing fog update shows no fog).

**Sprite shaders** (`src/render/src/sprite_renderer.cpp`): vertex :21-54, fragment :58-90 (`fragColour` premultiplied :88; `vReveal` from `uInstances[2*i+1].x` :40). `SpriteInstance` `src/render/include/kr/render/sprite_renderer.hpp:91-106`: x, y, sprite, sortKey, reveal, and `reserved0..2` ("Pads the second ivec4") - free words for a per-sprite fog value or ground tile. The sprite pass has no tile knowledge in the shader; `instance.xy` is the sprite top-left, not its foot. Tint options: (a) CPU: game passes ground tile in `reserved0`, sprite shader samples the fog texture (new binding for fog, uniform `uMapSizeVertices`); (b) no sprite tint in S2, only hide. Where sprites are added: `addWorldDrawList(m_drawList, *m_sprites, &m_frameSprites)` `game_session.cpp:188`; house list type `render/world_sprite_layer.hpp:27`.

**Allowed deps** (`docs/architecture/overview.md:48`): "`render` | OpenGL: atlasy, batching sprite'ów, teren, kolejność rysowania, interpolacja | core, platform, data, sim (tylko odczyt)". So render may include sim headers read-only (it already uses `sim::TerrainView`, `terrain_renderer.hpp:97`), but passing `FogState` would put fog semantics into render.

## 3. Design findings

1. **Texture built in `game`, render gets bytes.** Rule allows sim read in render, but spec L161 says game builds it. Add `render::TerrainRenderer::setFog(std::int32_t vertexW, vertexH, std::span<const std::uint8_t> rg)` and `clearFog()`; `game` owns a `std::vector<std::uint8_t> m_fogBytes` in `GameSession` (a new `fog_texture.{hpp,cpp}` free function `buildFogVertices(const sim::FogState&, hand, w, h, out)` is unit-testable without GL).
2. **Rebuild trigger.** Fog changes only at tick step 10a; rebuild when `m_world.tickCount()` changed since last build or the hand changed (not per frame). Visible plane is derived per tile; vertex value = max over the up to 4 tiles sharing the vertex for explored/visible (so a visible tile is fully lit at all 4 corners, black outside gives a one-tile ring); inference, owner may tune. Edge vertices (x=W or y=H) take the tiles that exist.
3. **Values.** channel 1: 0 unexplored, grey 128 (suggest ~ 0.55 brightness and 0.6 saturation, tune in shader via a `kFogGrey` constant), 255 visible. Shader maps `f` (0..1): `f < grey` interpolates black to grey, `f >= grey` interpolates grey to normal; use linear interpolation of the value then the piecewise map, not interpolation of colours. Channel 2 = 0 in S2.
4. **Classic.** `isVisible == isExplored` there, so the same code path; no `mode()` branch needed. In classic nothing is grey: texture contains only 0/255.
5. **Sprite hiding.** Fill `WorldDrawFilter::visibleTiles` from the same per-tile visible bytes (a second `std::vector<std::uint8_t>` of W*H, tile index `y*W+x`, matching `TerrainView::tileIndex`); keep it when mode is classic too (visible==explored). Units on grey tiles of the OWN hand are impossible (sources), enemies are hidden. Houses outside visible tiles vanish in S2, which hides explored-but-not-visible enemy houses: that is S6's ghost job; acceptable, or let houses through when `isExplored` (decision for the owner; recommend hide everything in S2 as the spec row says).
6. **Sprite tint.** Recommend: S2 tints terrain only plus hides; sprite tint via `reserved0` ground tile coordinates is an add-on if budget allows (instance builder needs the tile for each sprite; not mapped here, `addWorldDrawList`/`map_object_layer.cpp` not read). Map objects (trees) and decals/plans are not filtered: a tree on a black tile stays visible over black terrain unless the sprite shader darkens it: forced choice. Cheapest uniform solution: a final full-viewport multiply pass over the world (as Remake does, spec L164-165) is NOT what the spec chose; the spec chose per-sprite sampling. Resolve: object tint through the same `reserved0` mechanism, fallback = skip objects whose tile is unexplored in the object layer.
7. **Uniforms and null cases.** `m_sprites` can be null (`game_session.hpp:184`), terrain still needs fog. Without `setFog` called, texture stays 255/visible (no fog); the editor/terrain-only sessions are unaffected.
8. **`draw()` is const and per frame; resize.** Fog texture size follows `setTerrain` (recreated there); `game` must re-upload after `setTerrain`/size change.
9. **Test (critical only).** `buildFogVertices` on a hand-made `FogState` (or scenario) checks 0/grey/255 and the vertex-max rule; GL not tested.
