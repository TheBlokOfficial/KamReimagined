# F2 map: units fade out over grey fog

Commit: dbb06afe3a6b7716bd518007b48034ebe420b163 (main, from `.git/refs/heads/main`).
Goal (status.md:53): the part of a unit sprite over grey fog (explored, not visible) fades out smoothly, alpha from the
fog transition, instead of being greyed; houses and map objects stay greyed.

## 1. Remake behaviour (r16397, read-only)

- **Observable.** Every sprite (unit, house, tree) is greyed or blackened by one fog overlay drawn after all sprites:
  `fRenderList.Render;` then `fRenderTerrain.RenderFOW(gMySpectator.FogOfWar);` (`src/render/KM_RenderPool.pas:348-354`).
  Units on a border therefore look grey exactly like the ground; Remake has no per-unit fade. F2 is a deliberate
  deviation (needs a new line in deviations.md, Polish, owner's document).
- **Internal.** The overlay multiplies the framebuffer: `glBlendFunc(GL_ZERO, GL_SRC_COLOR)` with the grey texture and a
  per-vertex coordinate `fog/255` (`src/render/KM_RenderTerrain.pas:1052-1074`, per-tile fan `:1099-1111`).
- **Internal.** Sprite drawing says so itself: "FOW is rendered over the top so no need to make sprites black anymore"
  (`KM_RenderPool.pas:1212`, `:1328`); sprites are skipped whole only when the vertex at the rounded position is at or
  below `FOG_OF_WAR_MIN` (80): `RenderSprite`, `KM_RenderPool.pas:1203-1205`. Constants `FOG_OF_WAR_MIN/ACT/MAX/INC` =
  80/160/255/128 (`src/common/KM_Defaults.pas:531-534`).
- **Observable.** Projectiles are skipped in dynamic FOW at revelation <= 128 (`KM_RenderPool.pas:1008-1012`).
- No changelog entry after r16397 touches this (not searched beyond the files above; unverified).

## 2. Our code

### 2.1 Fog texture and shared shading
`TerrainRenderer::fogTexture()`: RG8 per map vertex, R explored, G visible, bilinear; steady values 0/1 (continuous
during the fog animation). `src/render/src/fog_shading.hpp:10-30` (`fogShade`):

```glsl
vec3 fogShade(vec3 colour, float explored, float visible) {
    float luma = dot(colour, vec3(0.299, 0.587, 0.114));
    vec3 grey = mix(vec3(luma), colour, kFogGreySaturation) * kFogGreyBrightness;
    float share = explored > 0.0 ? clamp(visible / explored, 0.0, 1.0) : 0.0;
    return explored * mix(grey, colour, share);
}
```
Grey look: brightness 0.6, saturation 0.5 (`src/render/include/kr/render/terrain_shading.hpp:24-25`). `fogAtPoint`
(`fog_shading.hpp:36-48`) interpolates (explored, visible) over the triangle of a tile; `kFogAtGround`
(`sprite_renderer.cpp:21-37`) wraps it: `vec2 fogAtGround(sampler2D fogTexture, vec2 ground)` returns (explored, visible)
for a ground point in sprite pixels, quantised per tileset texel like the terrain.

### 2.2 Sprite fragment shader (what greys units now)
`src/render/src/sprite_renderer.cpp:105-145`:

```glsl
vec2 fogPerPixel() {
    return fogAtGround(uFog, vGround);
}
...
    vec3 colour = base.rgb * base.a * (1.0 - mask) + team * mask;
    if (uFogOn && vFogTile < 0) {
        vec2 fog = fogPerPixel();
        colour = fogShade(colour, fog.x, fog.y);
    } else if (uFogOn && vFogTile != 0) {
        ... (tile-based path, used only by plan tablets, game_session.cpp:351)
    }
    fragColour = vec4(colour, 1.0 - (1.0 - base.a) * (1.0 - mask));
```
Output is premultiplied; blend is `glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA)` (`sprite_renderer.cpp:538-539`), one
`glDrawArrays` for all instances, one program (`:552`). So a fade needs both colour and alpha scaled by the same factor.
The vertex stage passes `vFogTile = second.y` (reserved0) flat and `vGround` (`:54-72`).

### 2.3 Instance code (selector between unit and house/object)
`src/render/include/kr/render/sprite_renderer.hpp:95-109`:

```cpp
enum class FogFoot : std::uint32_t {
    Ground = 0,
};
[[nodiscard]] constexpr std::uint32_t fogFootCode(FogFoot mode, std::int32_t footRow) noexcept {
    return 0x80000000U | (static_cast<std::uint32_t>(mode) << 29U) |
           (static_cast<std::uint32_t>(footRow) & 0xFFFFU);
}
```
Bits 29-30 carry the mode and are unused by the shader (it tests only the sign bit). A second enumerator (e.g.
`Fade = 1`) is the selector with no change to the 32-byte `SpriteInstance` layout (`:112-132`).

### 2.4 Who sets which mode
- Units: all through one function, `src/game/src/unit_sprites.cpp:218-229`:
  ```cpp
  void push(const Context& context, std::int32_t x, std::int32_t y, std::int16_t step,
            std::uint8_t team, std::int32_t sortKey, sim::EntityId<sim::Unit> unit, std::int32_t lift) {
      context.out.sprites.push_back(
          {x, y, render::spriteWithTeam(context.archive.archiveBase + static_cast<std::uint32_t>(step), team),
           sortKey, render::kRevealFull, render::fogFootCode(render::FogFoot::Ground, 0), 0,
           static_cast<std::uint32_t>(lift)});
  ```
  Callers (`unit_sprites.cpp:253,299,323,341,355,393,482`): thought bubble, inn eaters, body, carried ware, hand
  item, flag, shot/arrow. The comment above `push` (`:218-220`) says "as KaM Remake lays its fog over all sprites"; it
  must be reworded. Units are drawn only when their tile is visible (`isVisible`, `unit_sprites.cpp:100-108`, uses at
  `:271,472,518,532`), so a unit on the border is a unit on a visible tile whose sprite reaches into non-visible ground.
  Own units: not examined whether `visibleTiles` is empty for the own hand (it is the fog filter; `empty()` = no fog).
- Houses: `world_sprite_layer.cpp:246-251` (`fogFootCode(FogFoot::Ground, house.y)`, lift in reserved2) through
  `addLayer`/`addSupply` (`:104-135`). Stays greyed, untouched.
- Map objects: `src/render/src/map_object_layer.cpp:51-78,182` (`FogFoot::Ground`). Stays greyed, untouched.
- Plan tablets: `game_session.cpp:351` `fogTileCode` (tile path). Untouched.
- Decals: own fragment shader, `sprite_renderer.cpp:248-252`. Untouched.

## 3. What must change (spec rows)

| # | Row | Where |
|---|-----|-------|
| 1 | Add `FogFoot::Fade = 1` (doc: pixel faded by visible coverage, not greyed) | `sprite_renderer.hpp:95-99` |
| 2 | `push` uses `FogFoot::Fade`; fix its comment | `unit_sprites.cpp:218-227` |
| 3 | Fragment shader: for mode Fade (`(vFogTile >> 29) & 3 == 1`, arithmetic shift of a negative int, mask it) take `fog = fogPerPixel()`, `a = clamp(fog.y, 0, 1)`; output `vec4(colour * a, alpha * a)` with no `fogShade` greying. Modes Ground (0) unchanged | `sprite_renderer.cpp:126-144` |
| 4 | New deviation line in deviations.md (Polish): units fade out over grey fog instead of being greyed (Remake greys all) | docs/design/deviations.md, #12 or a new number, owner's file |
| 5 | fog-of-war.md Render section and ADR-0029 Render paragraph say "pure overlay (no per-object rule)" (`0029-fog-of-war.md:76-77`); the ADR is frozen, so the new rule goes into fog-of-war.md and the deviation | docs |

Blending of overlapping unit sprites: each fades by its own pixel's alpha, so a unit body and its carried ware fade
together; no depth or sorting changes.

## 4. Tests

- Existing tests that pin the code: `tests/render/world_sprite_layer_test.cpp:150,247,280` and
  `tests/render/map_object_layer_test.cpp` compare houses/objects with `fogFootCode(FogFoot::Ground, ...)`; they
  stay valid (Ground unchanged). `tests/game/unit_sprites_test.cpp` does not compare `reserved0` (grep for
  `fogFootCode|reserved0` finds only the two render tests), so it is unaffected.
- Per CLAUDE.md: no pixel test of the fade (a visual choice, before the owner accepts it). Optional one cheap test in
  `unit_sprites_test.cpp`: unit instances carry `FogFoot::Fade` code while house instances keep Ground (a regression
  guard that houses are not faded by mistake). Recommend adding just that, at most ~25 lines.
- Shader compile is covered when any render test creates the program (not verified that the quick suite builds it
  headless; the owner check is in game).

## 5. Size and fit

Read beyond excerpts: `unit_sprites.cpp` ~150 lines (callers, only to confirm), `unit_sprites_test.cpp` ~60 for the
guard test, `fog-of-war.md` Render section ~40 and deviations.md line 10 area ~10: about 260. Write: shader ~12,
header ~8, `push` ~6, test ~25, docs (fog-of-war.md, deviations.md) ~12: about 65. Size `260/65`.
Fit: ~88k fixed + ~40k build/test + ~15k reads/writes = ~145k against 150k; tight but one subsystem and one
seam. If the guard test or the doc edits are cut to the orchestrator, it is ~135k. Split not needed; if the budget is
a worry, move the two doc edits to the orchestrator.
Model: sonnet (render only, no sim or save).

## 6. Open questions (recommendation, Remake-consistent default where one exists)

1. **Fade curve.** Alpha = visible coverage linearly (recommended: simplest, follows the fog transition the terrain
   shows, "alpha from the fog transition"), versus a smoothstep. Remake has none.
2. **Fade by `visible` or by `visible / explored`.** Visible always lies in explored (`fog_shading.hpp:12-13`), so
   plain `visible` (recommended) also covers unexplored.
3. **Unit sub-sprites** (thought bubble, flag, shot, eaters): fade with the unit (recommended: all go through `push`;
   a bubble standing over grey ground fades too; otherwise a floating bubble over grey ground would look odd).
4. **Allied/own units on grey ground** (visible = 0 but drawn if the filter lets them through, e.g. no fog filter or
   allied-shared vision): with visible = 0 the unit would vanish entirely. Not verified whether such units are drawn
   outside `visibleTiles`; recommend checking in the implementation at `unit_sprites.cpp:100-108` and keeping the
   rule "drawn only on visible tiles" (Remake-consistent: Remake hides units off the revealed area).
5. **Deviation record:** a new line in deviations.md (owner's Polish file), since Remake greys units. Recommend yes.
