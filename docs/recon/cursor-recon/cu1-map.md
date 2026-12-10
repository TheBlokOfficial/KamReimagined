# CU1 map: cursors scale like the base cursor

Goal (owner 2026-12-10): unchanged up to x1.75, larger only from x2, for every cursor. Verified from code; nothing run.

## Where cursors live

There are two separate paths.

1. OS cursors (hardware, via GLFW): the base hand (`CursorKind::Default`), the 8 edge-scroll arrows, Drag, Info,
   Attack, JoinYes, JoinNo. Built in `GameUi::buildCursors`, chosen per frame in `MatchScreen::cursorKind`
   (`src/game/src/match_screen.cpp:694-710`) and set by `GameUi::showCursor`. Specs (GUI.rxx sprite + hotspot offset):
   `src/game/src/panel_layout.cpp:5-23`. Window side: `src/platform/src/window.cpp:768-799` (`glfwCreateCursor`).
2. The directional army cursor (the direction image drawn while the right button is held to choose the march
   facing): not an OS cursor. `GroupMarch` hides the OS cursor (`group_march.cpp:168-172`, `setCursorVisible`) and
   `GameUi::draw` draws GUI.rxx sprites 511..519 (`group_march.hpp:30-32`) as an ordinary UI sprite
   (`MatchScreen` passes `m_input.march().image()`, `match_screen.cpp:755`). There is no software path for the
   other cursors.

## Why they differ (plain words)

Both get the UI scale from `GameUi::m_scale` (set by `frameScale`, `game_ui.cpp:273-280`; values 100..200 in steps
of 25, `src/ui/include/kr/ui/ui_scale.hpp`). The OS cursors take only its whole part: `m_scale / 100` as an integer
factor, so 100..175 gives 1x and 200 gives 2x (`game_ui.cpp:348-349`). The direction image is drawn into the UI
draw list in logical pixels and the whole list is then scaled by the UI scale
(`UiRenderer::draw`, `ui_renderer.cpp:584-593`; a non-multiple of 100, such as 125, goes through an offscreen
texture and a sharp-bilinear upscale). So it grows at 1.25, 1.5, 1.75 as well.

## Code to change

`src/game/src/game_ui.cpp:226-242` (the only place that draws the direction image; the only caller is
`match_screen.cpp:755`):

```cpp
    void GameUi::draw(render::Viewport framebuffer, const std::optional<MarchImage>& march) {
        m_list.clear();
        const std::int32_t height = framebuffer.height * 100 / m_scale; // logical, the UI's pixels
        m_panel.relayout(height);
        m_panel.draw(m_list, height);
        if (march) {
            const auto& pivot = m_marchPivots[static_cast<std::size_t>(march->sprite - kMarchFirstSprite)];
            render::UiSprite image;
            image.sprite = m_renderer.atlas().gui(march->sprite);
            // `at` is a framebuffer position; the sprite and its pivot are logical pixels.
            const auto factor = static_cast<float>(m_scale) / 100.0F;
            image.x = static_cast<std::int32_t>(std::lround(march->at.x / factor)) + pivot[0];
            image.y = static_cast<std::int32_t>(std::lround(march->at.y / factor)) + pivot[1];
            m_list.sprite(image);
        }
        m_renderer.draw(m_list, framebuffer, m_scale);
    }
```

Reference for the intended rule, `game_ui.cpp:348-349` (and `buildCursors` 338-364, `showCursor` 366-380, unchanged):

```cpp
            // The whole part of the scale: at 150 the cursor stays 1x, a 2x cursor would be too big.
            const int cursorScale = m_scale / 100;
```

`UiRenderer::draw(list, framebuffer, percent)` (`ui_renderer.cpp:567`) is callable twice per frame: it does not
clear the target, draws a multiple of 100 straight into the framebuffer anchored top-left (`:590-595`), and
returns early on an empty list. So a second call with `percent = cursorScale * 100` and a one-sprite list scales
the image by the integer factor with hard texels, as the OS cursors do.

## Proposed change

In `GameUi::draw`, take the march sprite out of `m_list`. Put it in a second reused list (new member
`render::UiDrawList m_cursorList`, near `m_list` at `game_ui.hpp:158`), positioned in logical pixels of the integer
cursor scale (`x = at.x / cursorScale + pivot[0]`, with `cursorScale = m_scale / 100`), and draw it after the
panel with `m_renderer.draw(m_cursorList, framebuffer, cursorScale * 100)`. Share the factor with `buildCursors`
through one small helper (for example `int cursorScale() const { return m_scale / 100; }` in `game_ui.hpp`) so the
rule lives in one place. Pivots stay in sprite pixels, so the image keeps the same anchor point as the OS cursors
(the pivot is multiplied by the factor by the renderer through the logical-to-framebuffer scale). Rounding: the press
point is divided by an integer, so at x2 the image can sit up to 1 framebuffer px off; acceptable for a cursor.

Not in scope, mention to the owner: the march thresholds (20, 32, 34 framebuffer px, `group_march.hpp:23-27`) stay
in framebuffer pixels and do not grow at x2; recommendation: leave them (behaviour of the choice, not the look).

## Size and fit

| Item | Lines |
|---|---|
| Read beyond the excerpts | ~130 (`game_ui.hpp` ~60 around 90-180; `ui_draw_list.hpp` sprite/`sprite()` ~30; `ui_renderer.hpp` draw doc ~20; `UiSprite` w/h semantics ~20) |
| Write | ~25 (about 15 changed in `draw`, 1 member, 1 helper, `buildCursors` uses the helper) |

Size `read/write`: **~170/25** counting the excerpts above. It fits one sonnet agent at 150k (fixed ~88k + ~40k
build and test + well under 10k of lines). No split. Files: `src/game/src/game_ui.cpp`, `src/game/src/game_ui.hpp`.
Check by hand (owner): marching a group with the right button at UI scales x1, x1.5, x1.75 (image the size of the
hand cursor) and x2 (twice as large), compared with the hand cursor at each.

## Tests

None critical per CLAUDE.md: a visual choice (pixel size of a cursor), no parser, save, determinism or data
transformation; no existing test touches `GameUi::draw` or the cursors (grep of `tests/`). Not written.
