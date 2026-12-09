# Minimap margins and camera rectangle: diagnosis

Recon on `main` (clean, 1057746e). Nothing built or run; no screenshots were available to me, so the cause of defect 1 is
derived from the code and fits the owner's description (see "Confidence"). Tags: Observable = what the player sees,
Internal = code structure.

## 1. Left/right strips, rectangle stops short

**Verdict.** The strips are the black bands of `fitFrame` (Observable). The frame is a rectangle of tiles that is
fitted into the square image with aspect kept; the shorter side is centred and the rest is band. A frame that is taller
than wide gives bands left and right; a frame at least as wide as tall gives none on the left/right. The bottom "works"
because the long side fills the image. The white rectangle is clipped to the drawn area, not to the 176 px square, so
it stops at the content edge, short of the panel frame the owner sees.

Verbatim, `src/game/src/minimap.cpp:114-124` (Internal):

```cpp
MinimapFit fitFrame(const MinimapFrame& frame, std::int32_t imageSize) {
    ...
    const std::int32_t side = std::max({frame.width, frame.height, 1});
    fit.drawWidth = std::max(1, imageSize * frame.width / side);
    fit.drawHeight = std::max(1, imageSize * frame.height / side);
    fit.offsetX = (imageSize - fit.drawWidth) / 2;
    fit.offsetY = (imageSize - fit.drawHeight) / 2;
```

Bands are painted black by `renderMinimap` (zero RGB, alpha 255, `minimap.cpp:321-324`); only classic mode clears them to
transparent (`clearBands`, `minimap.cpp:525-535`). Design intent: "the longer side fills 176 px, the shorter one is
centred and the bands are black" (`docs/design/minimap.md:19-20`).

Why the frame is often not square: `frameAround` sizes each axis separately from the explored box
(`minimap.cpp:32-42`):

```cpp
frame.width  = std::min(std::max(box.x1 - box.x0 + 1 + 2 * settings.margin, settings.minimumSize), mapWidth);
frame.height = std::min(std::max(box.y1 - box.y0 + 1 + 2 * settings.margin, settings.minimumSize), mapHeight);
centreAxis(box.x0, box.x1, frame.width, mapWidth, frame.x);
```

`join(*current, grown)` (`minimap.cpp:49-54, 111`) only ever enlarges per axis, so the frame stays non-square.
margin = 4, minimumSize = 32 (`assets_src/ui/minimap.json:2-3`, limits `src/data/src/minimap_settings.cpp:73-74`).

Camera side: the camera centre is bound to the tile frame, never to the band (`camera.cpp:38-51`,
`game_input.cpp:162-169`). So bands are not reachable by the camera and the rectangle can never reach them: with a
portrait frame the rectangle's left/right edges are limited by the frame (and by the map via halfX), top/bottom the same,
but the view is landscape and wider than the frame (see 2), so left/right edges are the ones that fall outside.

**"Unrevealed direction", precisely** (Internal): the frame is the bounding box of the hand's explored tile bits
(`ExploredBox`, `minimap.cpp:58-91`, bit `y*width+x` per tile, `fog.hpp:157-160`) plus margin, minimum size, clamped into
the map (`centreAxis`, `minimap.cpp:26-30`: `start = clampTo((low + high + 1 - length) / 2, 0, mapSize - length)`).
A frame side is "toward an unrevealed direction" iff that side is not on the map border (`frame.x > 0`, `frame.x +
frame.width < mapWidth`, same for y); the margin there is real map, black from fog. On a map border the clamp already
removes the margin: the frame does not add band or margin at the physical edge (Internal, `minimap.cpp:29`). There is
no separate "playable area" in this code (Grep of `docs/design/minimap.md` and `src/game/src/minimap.*` found none). So
the only strips at a physical edge come from the aspect fit (bands), not from the margin or an off-by-one: the
tile<->pixel mapping is exact and symmetric (`tileToPixel`/`fillTile`, `minimap.cpp:137-146, 380-408`).

**Remake** (Observable): always the whole map, one pixel per tile, aspect kept, bands only for a non-square map
(`D:\Projekty\kam_remake_ref\src\controls\KM_ControlsMinimapView.pas:97-113`; `docs/research/kam-remake/minimap.md:9-11`).
KaM maps are square (32..256), so Remake normally shows no band. Our cropped frame is the owner's deviation (#66), and
it is what makes bands common.

**Fix plan (defect 1): make the frame square.** In `nextFrame` (`minimap.cpp:93-112`), after `join`/`frameAround`
(and for the empty-box fallback), widen the shorter axis to `side = max(width, height)` by growing it symmetrically
about its centre and clamping into the map (shift inward at the map border, do not leave the map). Only possible while
`side <= min(mapWidth, mapHeight)`; for a non-square map or a frame larger than the short map side keep the unavoidable
band at the physical edge (as Remake). Properties kept: never shrinks (only grows); `contains(current, box)` still
holds; classic/spectator whole-map path unchanged. The camera bound follows automatically (`syncCameraFrame` copies the
fit's frame), so the camera may scroll into the added margin on the short axis, which is unrevealed map, consistent with
the existing margin. Update the doc line `docs/design/minimap.md:19-20` and the `nextFrame` header comment
(`minimap.hpp:43-49`). A test: frame rule (`tests/game/minimap_test.cpp`), a square result, clamped at the border, never
shrinking. Open question for the owner: does a square frame (extra margin on the short side, possibly several tiles of
black) look right, or is a band acceptable? Alternative: leave the frame, paint the bands in the panel colour (classic
style) so they read as panel not map (smaller change, but the rectangle still stops at content).

**Confidence.** Medium-high. The mechanism explains left/right vs bottom and "square minimap + non-square frame".
Not verified against the screenshots: if the frame in the screenshot is square, the cause is elsewhere (then check
`frame.x` vs the explored box with a log of `m_fit`).

## 2. Rectangle beyond the frame, clipping

**Where drawn** (Internal): edges computed every frame in `match_screen.cpp:678-684` (`visibleTiles` then
`minimapViewEdges`), pushed to `GameUi::setMinimapView`, drawn as 1 px `fillRect`s over the image in
`game_ui.cpp:229-240` (UI draw list, no scissor involved):

```cpp
m_list.image({kMinimapX, kMinimapY, kMinimapSize, kMinimapSize});
...
m_list.fillRect({kMinimapX + edge->x0 / factor, kMinimapY + edge->y0 / factor, ...
```

**Why it can leave the frame** (Internal): camera clamp order `camera.cpp:44-60`: first the centre into the frame, then
KaM zbFull "half a view from each map edge" (`camera.cpp:52-59`). When `halfX` (half the view width in tiles) exceeds
the frame width, the second clamp wins ("Where the frame and the map disagree the map wins", `camera.cpp:43`), so the view
is wider than the frame and the rectangle's side(s) fall outside it. This is the cut case the owner describes.

**It is already clipped geometrically** (Observable/Internal): `minimapViewEdges` (`minimap.cpp:163-206`) drops an edge
whose line lies outside the drawn area (`inX`/`inY`) and clips the other edges' runs to it:

```cpp
const std::int32_t runX0 = std::max(left, fit.offsetX);
const std::int32_t runX1 = std::min(right, areaX1);
...
if (inX(left))  { edges[0] = MinimapSegment{left, runY0, left, runY1}; }
```

Test `tests/game/minimap_test.cpp:148-161` covers this. This equals Remake's behaviour: drW/drE/drN/drS dropped when
the view reaches past the map (`KM_Viewport.pas:291-301`, `KM_ControlsMinimapView.pas:289-297`). So with the current
`main` the rectangle should not extend past the drawn area; what the owner sees as "beyond" is most likely the open
(missing) sides, or a build/branch older than the clipping, or the P0 widget branch drawing in different coordinates
(not checked). Residual issue: the clip is to the drawn area, not to the 176 px square, which is the same thing as in
defect 1: with bands the rectangle stops at the content.

**Recommendation** (Observable): keep geometric clipping with cut sides not drawn (open sides). Scissor on the panel
would give the same pixels but needs a new scissor command in the UI list (not present: `fillRect`/`image` only in
`game_ui.cpp:229-240`) and would clip at the 176 px square, i.e. into the bands, which is wrong. Drawing a clamped,
closed rectangle on the frame border would misreport the visible area. After the square-frame fix of defect 1 the drawn
area equals the frame (square maps), so no further change. If the owner still sees overshoot, the first thing to check
is the P0 widget's coordinate origin vs `fit.offsetX/Y` (`factor` division in `game_ui.cpp:236-238` floors each end
separately: `x1/factor - x0/factor + 1`, which can be one logical pixel off at scale > 100; Internal, minor).

## Fix plan summary and size

| Step | File | Lines |
|---|---|---|
| Square the frame in `nextFrame` (+ helper), comment | `src/game/src/minimap.cpp`, `minimap.hpp:43-49` | ~25 |
| Frame-rule tests | `tests/game/minimap_test.cpp` | ~40 |
| Doc line | `docs/design/minimap.md:19-20`, `docs/status.md` (owner-language, not edited here) | ~3 |

Rectangle clipping: no change needed unless a measured case disagrees (verify first on `main`).

Measured read/write size of this recon: read about 75 KB (minimap.cpp 29 KB, minimap.hpp 10 KB, camera.cpp 11 KB, ADR,
design note, Remake excerpts), written about 9 KB; far inside the 150k budget.
