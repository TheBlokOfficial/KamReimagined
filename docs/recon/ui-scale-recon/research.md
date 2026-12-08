# UI scale: current state, blur cause, proposal fit

Read-only recon, 2026-12-09. Nothing was built or run, so the blur is diagnosed from code, not from a screenshot.

## 1. How UI scale works today

Fact: the sharp-bilinear idea is already implemented, in a form that still blurs (see 2).

- Setting: `DisplaySettings::uiScale` is a percent: `kUiScaleAuto = 0`, `kUiScale100`, `kUiScale150`
  (`src/data/include/kr/data/settings.hpp:21-24`, `:40-42`). Parsed in `src/data/src/settings.cpp:73-76` (anything
  other than 100 or 150 becomes Auto) and written at `:133`. The Options page offers a 3-entry dropdown "Auto / x1 /
  x1.5" (`src/menu/src/options_page.cpp:27-28`, `:75-77`, `:203-204`). Deviation #16 (`docs/design/deviations.md:12`)
  says "x1 or x1.5, default Auto per the Windows scale". B-011 (`docs/backlog.md:32`) is only a link to #16.
- Policy: `src/ui/include/kr/ui/ui_scale.hpp:14-28`. Auto = 150 when the system content scale is 1.5 or more, else 100
  (`:14-16`). `effectiveUiScale` falls back to 100 when `framebuffer * 100 / 150` is under 1024x768 (`:25-27`,
  constants `settings.hpp:18-19`). Tests: `tests/ui/ui_scale_test.cpp:9-28`.
- Where it is applied. There is no projection matrix scale and no per-widget scale. The whole UI tree is laid out in
  logical pixels (`framebuffer * 100 / percent`):
  - Match: `GameUi::frameScale` (`src/game/src/game_ui.cpp:263-271`) is called from `MatchScreen::updateLayout`
    (`match_screen.cpp:595-606`). The panel gets `setScale` and `relayout(height * 100 / scale)`; popups use the
    logical size (`:335-339`).
  - Menu and results: `Shell::menuFrame` (`shell.cpp:476-481`) and `game_ui.cpp:307-315` lay out in logical pixels.
  - `GameUi::draw` (`game_ui.cpp:224-253`) fills a `UiDrawList` in logical pixels, then calls
    `UiRenderer::draw(list, framebuffer, percent)`.
- Render path (`src/render/src/ui_renderer.cpp:548-648`, doc `ui_renderer.hpp:53-70`):
  - percent 100: the list is drawn straight into the framebuffer, one logical pixel per framebuffer pixel.
  - percent above 100: the viewport is `logical * 2` (`:571-573`, `:598`). The list is drawn into an RGBA8 offscreen
    texture (`:575-597`, GL_LINEAR, clamp-to-edge). The vertex shader maps logical pixels through
    `uViewportSize = logical` (`:603`, `:63`). Scissors are multiplied by 2 (`:623-625`). A fullscreen triangle then
    composites the texture with `texture(uImage, vUv)` and ONE / ONE_MINUS_SRC_ALPHA (`:34-41`, `:635-643`).
  - `rasterFactor(percent) = percent > 100 ? 2 : 1` (`ui_renderer.hpp:55-57`). It sizes the minimap image
    (`game_ui.hpp:100-101`, 352 px at 150) and its viewport edges (`game_ui.cpp:233-238`).
- Texture filtering. All UI content is sampled with `texelFetch` (nearest by construction): atlas and masks
  (`ui_renderer.cpp:102,106`), minimap image (`:111`), glyphs (`:114`). Atlas textures are GL_NEAREST (`:513-514`,
  `:538-539`). The only GL_LINEAR is the offscreen texture (`:580-581`). World sprite atlas and terrain are GL_NEAREST
  (`sprite_atlas_gl.cpp:16-17`, `terrain_renderer.cpp:216-217`); only the fog data texture is linear
  (`terrain_renderer.cpp:416`).
- Pixel snapping: positions are integer logical pixels (draw list ints, `ScreenRect` int32 at `:152-159`). Vertices
  are floats but fall on whole logical pixels. In the offscreen pass each logical pixel is exactly 2x2 texels.
- Text: bitmap fonts (FNTX atlases, `setFontPages` in `game_ui.cpp:273-281`) drawn in the same pass as sprites, so text
  scales exactly like sprites. There is no vector text.
- Mouse: `UiTree::update` divides the pointer by the percent with integer math,
  `floor(pointer) * 100 / m_pointerScale` (`src/ui/src/widgets.cpp:536-537`, `widgets.hpp:395-397`, `:495`). The
  panel sets it through `PanelUi::setScale` (`panel_ui.hpp:331-333`); the menu does it at `menu.cpp:102`. Non-UI hit
  tests multiply logical boxes by `percent / 100.0` as float (`panel_ui.cpp:797-818`).
- Panel width on the map: `kPanelWidth * scale / 100` framebuffer pixels (`match_screen.cpp:49-51`).
- The game world view is not scaled by the UI scale. Only the map rectangle shrinks by the panel width; world zoom is
  its own nearest multiplier (deviation #7, `deviations.md:112`).
- Cursors: hardware cursors repeat each texel `percent / 100` times, an integer (`game_ui.cpp:328-340`). At 150 the
  cursor stays 1x.

## 2. Cause of the blur at 1.5x

- Verified cause: the composite shader. At 150 the UI is rasterised at 2x (`ui_renderer.cpp:571`) and then
  downscaled to 0.75 of that by a plain GL_LINEAR `texture()` call (`:39`, filter `:580-581`).
  - Each logical pixel is 2 texels wide in the offscreen texture and 1.5 framebuffer pixels wide on screen.
  - A fixed 0.75 ratio bilinear downscale gives most output pixels a mix of two or three source texels. Edges of
    pixel art are smeared across the whole image, not only at the seams.
  - The comment at `:565-567` and `ui_renderer.hpp:67-69` calls it "sharp bilinear". It is not: real sharp bilinear
    upscales and limits the blend zone to about 1 output pixel at texel borders. Here the 2x pass does nothing
    useful, because the final step is a downscale.
- Secondary (small): the offscreen size is `floor(framebuffer * 100 / 150) * 2` (`:568-573`) but the triangle's UV
  covers the full framebuffer (`:29`). When the framebuffer is not divisible by 3 (for example 1366x768 gives 910
  logical), the image is stretched by up to 1 logical pixel over the width and the seams drift. At 3840x2160 the
  division is exact (2560x1440), so this is not the 4K cause.
- Pixel-art source: GUI and glyph art is the original 2000 art, so 1.5x can never look as crisp as 1x or 2x. But the
  blur is not an inherent property of the art; it is the filter. 2x with nearest is crisp (this is how the integer
  case 200 would work). Inference: the owner's "blur" is the 0.75 bilinear downscale. I could not check this against
  a screenshot.
- Not a cause: atlas filters (all nearest or `texelFetch`), no mipmaps, no GL_LINEAR on sprites, no projection
  scaling.

## 3. What the proposal needs

Proposal: Auto = clamp(round_to_0.25(windowHeight / 1440), min 1); presets 1, 1.25, 1.5, 1.75, 2; crisp non-integer.

### 3.1 Policy (cheap, no render change)
- Percent stays an int; the new values are 125, 150, 175, 200. Constants and parser in `settings.hpp:21-24`,
  `settings.cpp:73-76` (currently every other value becomes Auto, so 125/175/200 must be added; clamping to a range is
  simpler). Old files with 100/150/0 stay valid, so no format version change.
- `autoUiScale(contentScale)` becomes `autoUiScale(framebufferHeight)`: `max(100, round(h * 100 / 1440 / 25) * 25)`, in
  integer math. `contentScale` is then unused by Auto (the `Window::contentScale` API and its two call sites stay or
  go). Examples: 1080 gives 100 (0.75 clamps to 1), 1440 gives 100, 1600 gives 100 (1.11), 1800 gives 125, 2160 gives
  150, 2880 gives 200.
- The fit check in `effectiveUiScale` generalises to `framebuffer * 100 / chosen >= 1024x768`. Today it is hardcoded
  to 150 (`ui_scale.hpp:25-27`): a 200 request needs 2048x1536; 1.25 needs 1280x960; 1.5 needs 1536x1152. Note
  Auto at 1080p is 100, so that clamp rarely bites.
- Options dropdown: 6 entries (Auto, x1, x1.25, x1.5, x1.75, x2); `options_page.cpp:27-32,75-77,203-204` (the index is
  clamped to `0..2` now).
- Cursor: `m_scale / 100` stays correct (1x for 125-175, 2x at 200). `cursorScale` gets the integer part, so 175 gives
  1x; a floor-or-round rule is an owner look decision (low risk, cosmetic).
- Panel width `kPanelWidth * scale / 100` is already integer math, so it is exact for 125 and 175 only when
  `224 * pct` is divisible by 100 (224 * 125 / 100 = 280, 224 * 175 / 100 = 392, both exact).

### 3.2 Render path (the real change), in `ui_renderer.cpp` plus doc in `ui_renderer.hpp`
Options compared in section 4. Recommended path:
- Percent 100 and any exact integer (200): draw straight into the framebuffer with the viewport scaled by the
  integer (`logical * k`); no offscreen target. Nearest and crisp, and cheaper than now. (Needs the vertex stage to
  multiply positions, or the viewport size uniform set to `logical`, which already gives it: the NDC mapping stretches
  logical to the viewport. Only scissors need `* k`, as at `:623-625`.)
- Non-integer (125, 150, 175): rasterise at 1 logical pixel per texel into an offscreen texture of exactly
  `logicalWidth x logicalHeight`, then composite with a real sharp-bilinear fragment shader: in `kCompositeFragment`,
  `p = vUv * texSize`; `s = floor(p)`; `f = fract(p)`; `blend = clamp((f - (0.5 - 0.5 / t)) * t, 0, 1)` with
  `t = percent / 100` framebuffer pixels per texel; `uv = (s + blend) / texSize`; the texture stays GL_LINEAR. New
  uniform `t`. Blending stays ONE / ONE_MINUS_SRC_ALPHA.
- Fix the logical-size mismatch: the framebuffer rarely divides exactly, so the composite UV should map the logical
  size to `logical * t` pixels, not to the whole framebuffer (the tail strip is unused or filled by the world).
- Minimap: the dynamic image is 2x at 150 today (`game_ui.hpp:100-101`, `game_ui.cpp:233-238`). With a 1x offscreen it
  would be sampled at 1x (176 px), losing the extra minimap detail. Options: (a) accept 176 px at non-integer scales
  (simple, consistent with 100); (b) draw the minimap as a separate direct pass at the framebuffer (more code, touches
  `minimap.cpp` fit sizes). Recommend (a) first, with `rasterFactor` reduced to 1 at every non-integer scale and
  `percent / 100` at integer ones; the owner can ask for (b) later.
- Text: glyphs are bitmap and go through the same pass, so text gets the same sharp-bilinear and is as crisp as the
  sprites; no separate text path is needed. Scissors in the offscreen pass are plain logical pixels (no `* 2`).
- Mouse hit-testing: unchanged. `floor(pointer) * 100 / percent` already maps by the exact ratio, so 125 and 175 work
  with `m_pointerScale` as an integer percent. A pixel boundary under the sharp blend zone is up to 1 framebuffer
  pixel off from the hit boundary (cosmetic, not a bug).
- Settings storage: the existing `display.uiScale` int; no new key, no save format change.

### 3.3 Files
- `src/ui/include/kr/ui/ui_scale.hpp`, `tests/ui/ui_scale_test.cpp` (rewrite the Auto test)
- `src/data/include/kr/data/settings.hpp`, `src/data/src/settings.cpp`, `tests/data/settings_test.cpp` (new values,
  a round trip)
- `src/menu/src/options_page.cpp` (dropdown entries, index clamp, `own_texts` only if labels are texts: they are
  literals "x1" and "x1.5", `:76`)
- `src/render/src/ui_renderer.cpp`, `src/render/include/kr/render/ui_renderer.hpp` (draw path, `rasterFactor`)
- `src/game/src/game_ui.cpp` and `game_ui.hpp` (`minimapImageSize`, minimap viewport edges `:233-238`, cursor scale
  `:328-330`), `src/game/src/application.cpp:218,243` and `shell.cpp:478` (Auto call if its signature changes)
- `docs/design/deviations.md` #16 (Polish; owner decides the wording), `docs/design/ui.md` pointer if needed.

### 3.4 Size (`read/write`, lines) and slices
The estimates count the ranges to read, not whole files. Fixed ~40k build and test cost is on top, per contract.

| Slice | Content | Read | Write | Fits 150k |
|---|---|---|---|---|
| S1 policy | `ui_scale.hpp`, test, settings (hpp, cpp, test), options page, application/shell call sites; Auto by height, 5 presets, generalised fit check | ~700 | ~120 | yes |
| S2 render | `ui_renderer.cpp:410-650` + shaders `:20-130`, `.hpp`, `game_ui.cpp:224-253,318-344`, `game_ui.hpp:85-105`; direct integer path, 1x offscreen + sharp-bilinear composite, minimap factor, scissors | ~900 | ~150 | yes |

Total about 1600 read and 270 write. One slice might fit, but the contract wants one topic per slice and S2 needs an
owner look-check. Recommend S2 first (it fixes the visible bug using today's 150 and does not depend on S1), then S1.
There is no automated render test; a GL test would be a pixel test of a visual choice, which CLAUDE.md excludes, so the
owner checks it on the 4K monitor. Settings parsing is a critical test (S1).

## 4. Risks and alternatives

| Option | Crispness at 1.25 / 1.5 / 1.75 | Cost | Risks |
|---|---|---|---|
| A. Current (2x raster, plain bilinear down) | blurry at all three | exists | the bug |
| B. Proposal as worded (nearest up to the next integer, bilinear down) | still a downscale: at 1.5 the ratio is 0.75, same as A; only the 1.25 and 1.75 ratios differ (0.625, 0.875), so also blurry | a pass | does not fix the owner's case; it is what A already is |
| C. Real sharp bilinear (1x raster, upscale shader, blend zone about 1 px) | sharp interiors; texel borders about 1 framebuffer pixel soft, with uneven 1 or 2 pixel texel widths at 1.5 | one offscreen target (1x) plus a 10-line shader | the soft seams are the price of non-integers; text with 1 px strokes can look uneven; minimap at 1x |
| D. Integer-only snapping (nearest, 1x or 2x) | perfect | smallest, no offscreen | too coarse: 4K gets 2x, whose logical size is 1920x1080, bigger than the owner wants; no 1.5 |
| E. Per-sprite nearest with pixel-snapped positions at fractional scale | uniform scale cannot be pixel-exact: sprites become 1 or 2 pixels wider unevenly, which looks worse than C; borders of tiled backgrounds and bevels crack | per-widget layout rework in `ui`, `menu`, `game` | large, touches every widget; rejected |
| F. Layout in logical pixels and render each frame at the real size from vectors | n/a | no | the art is bitmap; not applicable |

Other risks:
- Hardware cursor stays an integer multiple, so at 1.5 and 1.75 the cursor is smaller relative to the UI. The cursor is
  sprite-based, so a larger one needs a bitmap scale (nearest 2x at 175 may be too big: owner decides).
- Auto now ignores the OS DPI. The proposal is by height only. On a 4K 100% Windows desktop Auto gives 1.5, which is the
  owner's wish; on a laptop at 1440p with Windows 150% Auto gives 1.0.
- Window height, not framebuffer height: in a window smaller than the monitor, Auto changes while resizing and the
  layout re-flows each frame (this is already per-frame at `match_screen.cpp:595-606`); the minimap image is
  reallocated when its size changes (`game_ui.cpp:255-261`), so a resize through the 125 to 150 boundary rebuilds it
  once, and the cursors rebuild (`:266-268`). Hysteresis would avoid flicker at a boundary; the owner can decide.
- The minimum-window check silently lowers the scale (`ui_scale.hpp:27`); the dropdown shows the choice, not the
  effective value. Existing behaviour, unchanged.
- Alpha: the offscreen texture is premultiplied RGBA8 and sharp bilinear interpolates premultiplied values, which is
  correct for the ONE / ONE_MINUS_SRC_ALPHA composite (as today, `:638`).
- Bevel run (`GL_DST_COLOR, ONE`, `:614-615`) multiplies against the destination: in an offscreen target it multiplies
  against the cleared transparent texture, as it already does at 150 today. Not new, but untested by me; the owner
  should look at bevelled controls at 125 and 175.
- Unverified: whether the blur disappears is expected from the filter math and not seen on screen.

## Recommendation
- Do C: real sharp bilinear with a 1x offscreen target at non-integer scales, direct nearest at integer scales, and the
  five presets with Auto by window height. Pure policy (S1) is cheap and independent.
- Runner-up: D, integer-only (1x and 2x) if the owner prefers perfectly even pixels over finer sizes.
- Deciding reason: the proposal's wording (B) equals today's behaviour and would still blur at 1.5. Only the
  composite shader (upscale from a 1x target, soft zone limited to about 1 pixel) removes the blur for the sizes the
  owner wants, at a cost of one shader and no widget changes.
- Owner decisions: the exact Auto formula and hysteresis, cursor size at 175, minimap detail (176 px vs 2x), and the
  wording of deviation #16.
