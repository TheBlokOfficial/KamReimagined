# UI scale (deviation #16): code map

Pinned to commit `539f357` (main HEAD at the start of the slice; the working tree had an uncommitted edit of deviations.md only).

## 1. Layout against the window

The UI's pixels are framebuffer pixels 1:1 everywhere; nothing is scaled today. No remnant of the removed auto scale (#15) exists in `src/`: grep for `scale`, `uiScale`, `S =` in game, ui, menu, render finds nothing. Only docs mention it: `docs/design/deviations.md:462` ("code change in session 25"), `docs/design/ui.md:35` (E2, withdrawn) and `ui.md:192,195` (slice table with "skala S", `--ui-scale`; stale).

Main menu (`src/menu/src/menu.cpp:64-81`), page never scaled, 1024x768 centred, height clipped:
```
MenuRequest Menu::update(const platform::Input& input, platform::FramebufferSize framebuffer) {
    ... m_tree.control(m_background).box = {startX, startY, framebuffer.width - startX, framebuffer.height - startY};
    // Never scaled: the page keeps its size and is centred, clipped to the window's height.
    const int height = std::min(framebuffer.height, kPageHeight);
    ui::placePage(m_tree, page, (framebuffer.width - kPageWidth) / 2, (framebuffer.height - height) / 2);
    const ui::UiUpdate update = m_tree.update(input);
```
Size source: `src/game/src/shell.cpp:389,390,412,416` (`m_window.framebufferSize()`, passed to `m_menu->update` and `m_ui->drawMenu`). Constants: `src/menu/include/kr/menu/main_page.hpp:26-27` (kPageWidth 1024, kPageHeight 768), `src/menu/src/single_map_page.cpp:12-13` (same again).

Minimum assumed: window min size 1024x768 (`src/data/include/kr/data/settings.hpp:17-18`, `src/game/src/application.cpp:30-31,129` `setMinimumSize`; comment: "the main menu's page size, the smallest window"). Settings reader clamps `windowWidth/Height` to >= 1024x768 (`src/data/src/settings.cpp:58-59`).

Match (`src/game/src/match_screen.cpp`):
- `47-48` `makeMapRect(framebuffer, hasUi)` = `mapRect(framebuffer, kPanelWidth)` (224); `368-377` `updateLayout()` per frame: `m_map = makeMapRect(...)`, `m_ui->panel().relayout(framebuffer.height)`.
- `src/game/src/map_view.hpp:15-24` `MapRect{x, size}`: world area = window right of panel; single definition for drawing and picking.
- `src/game/src/panel_ui.cpp:334-357` `relayout(windowHeight)`: swords visible by `panelShowsSwords(h)` (`panel_layout.hpp:27`, kSwordsMinHeight), page top `panelControlsTop(h)` = 368 or 190 (`panel_layout.hpp:33-34`), bottom sprite `{0, top, 224, h-top}`. Sidebar is fixed 224 wide: `panel_layout.hpp:15`.
- Popups/results/pause take window w,h as arguments, centred: `match_screen.cpp:176-200` (`showPause`, `showHold`, `showResults` with `size.width,size.height`), `panel_ui.cpp:312-332` (hold popup `{(w-kHoldSize)/2, (h-kHoldSize)/2}`), `panel_ui.cpp:220-223` results layout 1024x768 centred with `std::max((width - kResultsWidth)/2, 0)` (`panel_ui.hpp:116-117`; if window smaller it is clipped at 0), pause overlay `ui::placePauseOverlay(m_tree, m_pause, width, height, kPanelWidth)` (`panel_ui.cpp:330`).
- Hint bar: `src/ui/src/widgets.cpp:1337` `windowHeight - (size.height+2) - 2` (`UiTree::draw(list, windowHeight)` at `widgets.cpp:1311`).
- `GameUi::draw`/`drawMenu` (`src/game/src/game_ui.cpp:188-201,235-239`) pass `framebuffer.height` to layout/draw and `framebuffer` to the renderer; the group-march image is added in screen pixels at `game_ui.cpp:192-199` (`march->at`, must be divided by the scale too).

Window resize: no callback for the UI; each frame re-reads `framebufferSize()` (`match_screen.cpp:369`, `shell.cpp:389`); size 0 (minimised) skips drawing (`match_screen.cpp:370`, `415`). Pointer/framebuffer scaling by DPI is already handled in platform (`src/platform/src/window.cpp:140-148` `toFramebufferPixels`).

## 2. Rendering

- One UI pass: `UiRenderer::draw(list, framebuffer)` (`src/render/src/ui_renderer.cpp:467-523`): `glViewport(0,0,fb.w,fb.h)` (484), uniform `uViewportSize` = framebuffer size (489-490), vertex shader maps pixels to NDC (`ui_renderer.cpp:44`: `aPos.x / uViewportSize.x * 2.0 - 1.0, 1.0 - aPos.y / uViewportSize.y * 2.0`). No matrix; commands are in screen pixels (24-25 comment).
- Scissor: stack in batch (246-257), applied per run in framebuffer pixels with y flip (506-509):
```
glScissor(run.scissor->x, framebuffer.height - run.scissor->y - run.scissor->height, run.scissor->width, run.scissor->height);
```
  Callers: `widgets.cpp:652` (no-clip trick `pushScissor(x, -kNoClipY, clipWidth, 2*kNoClipY)`) and `widgets.cpp:1015` (`pushScissor(abs...)`). With the shader scaling only, the scissor must be multiplied by the scale on that line (or scale positions in `Batch::emit(UiPushScissor)` and in vertex emission).
- Sprites: `texelFetch` with `texel = ivec2(floor(vUv))`, clamped to the entry (72-76,82), so an integer-scaled quad gives pure nearest neighbour with no bleeding. Fonts: `texelFetch(uFont, texel, 0)` (91), font pages NEAREST (455-456). Atlas sampler uses texelFetch, filters set NEAREST (`src/render/src/sprite_atlas_gl.cpp:16-17`). Nothing to change for filtering.
- Vertex positions are floats from integer commands: `solid` (260-270), `textured` (316-327), `emit(UiQuad)` (199-207), line is "one pixel thick" (188-197: becomes `scale` thick if positions are scaled in the shader/emit, correct).
- `screenStone` (`src/ui/include/kr/ui/widgets.hpp:123`; set at `panel_ui.cpp:25,71`, `panel_kit.hpp:46`): `UiTree::setDrawOrigin` (`widgets.cpp:1222-1229`) makes the stone texel window follow the position in the window (origin 0,0) instead of the page; `drawButton` (`widgets.cpp:693-720`) samples sprite 402 from `(abs.x - origin)/2`. In logical (layout) pixels this is unchanged by the scale, since the tree lays out in logical coordinates and 402's top-to-bottom shade follows the logical y; the result is the same picture magnified. Under a window-size-dependent layout (logical height = H/s) the shade would match a window of height H/s, which is what the unscaled game shows for that window. No code change needed.

## 3. Mouse input

- `UiTree::update(const platform::Input&)` (`widgets.cpp:518-540`) reads `input.pointer()` (framebuffer pixels, float, `window.cpp:145-148`) and floors it for `hitTest` and drag/track bars (531-540). Comment at `widgets.hpp:372`: "The pointer is in framebuffer pixels, which are the UI's pixels".
- Callers: `Menu::update` -> `m_tree.update(input)` (`menu.cpp:82`); `PanelUi::update` -> `m_tree.update(input)` (`panel_ui.cpp:605-608`) and `result.captured = ... (input.pointerInside() && input.pointer().x < kPanelWidth)` (`panel_ui.cpp:623`, must become `kPanelWidth * scale`). Other UI/game panel reads of `pointer()`: none found in `src/ui`, `src/menu`.
- World picking: `GameInput::update(..., m_map, ...)` (`match_screen.cpp:204-206`), `pickUnderPointer(input.pointer(), terrain, map)` (`game_input.cpp:119,895`), `mapPoint` (`game_input.cpp:1032`), camera `viewPointer` subtracts `viewX` = map.x (`src/game/src/camera.cpp:23-24`), edge scroll uses the screen pointer (`match_screen.cpp:143-146`, ADR-0010 point 5, in `map_view.hpp:10-14`), `group_march.cpp:68-79` and `GameUi::draw` march image. All of these stay in framebuffer pixels; only `m_map.x` changes from 224 to 224*scale (via `makeMapRect(framebuffer, hasUi)`, `match_screen.cpp:47-48`), so the world stays unscaled and the visible world is the window minus the scaled sidebar. The world draw uses `glViewport(map.x, 0, map.size...)` (`game_session.cpp:117`).

## 4. Cursor

Hardware cursor via GLFW, sprite pixels at native size: `GameUi::buildCursors` (`game_ui.cpp:241-261`) builds `window.createCursor({width, height, rgba = cursorPixels(sprite), hotspotX = cursorHotspot(pivotX, spec.offsetX), ...})` (`window.cpp:728`); `showCursor` (263-277) sets/resets it; a missing sprite leaves the system arrow. Scaling the cursor = nearest-upscale `pixels`/width/height/hotspot by the scale in `buildCursors` and rebuild on change (`m_cursorsBuilt = false` pattern exists; `m_shownCursor.reset()` at 260). Caveat (unverified): very large hardware cursors may be limited by the OS (Windows handles up to 256x256 via GLFW; Remake cursors are small, x3 stays small).

## 5. Where uiScale would come from

- `data::DisplaySettings` (`src/data/include/kr/data/settings.hpp:24-39`; `Settings.display`, `operator==` defaulted); reader `src/data/src/settings.cpp:58-59` (`readInt(display, "windowWidth", min, max, ...)`).
- Menu Options page: `src/menu/src/options_page.cpp:32-35,61,142-153` (`m_display` copied; `m_vsync = graphics.checkbox(...)`; change handling `m_display.vsync = change.checked`), `Menu::display()` -> `Shell::applyDisplay(m_menu->display())` live (`shell.cpp:391`). Another slice maps settings.

## Design findings: see the return message
