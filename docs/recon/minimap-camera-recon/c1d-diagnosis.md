# C1d: minimap and camera bounds, root cause

Read on `main` (after merge of `fix/game-minimap-explored-crop`, C1b). Nothing was built or run. Scope narrowed by the
owner partway through: the minimap stays the explored frame (no black side bars on it); point 1 is only about clipping
the white view rectangle; point 2 (exploring moves the camera) is the main bug.

## 1. Where the explored frame is computed and who consumes it

There is **one** definition of the frame, so "minimap and camera each derive their own" is not the cause (verified):

- Explored box: `exploredBox(bits, w, h)` `src/game/src/minimap.cpp:67-101`, from `world.fog().exploredBits(hand)`.
- Frame: `nextFrame(current, box, w, h, settings, whole)` `src/game/src/minimap.cpp:103-141`. It keeps `current`
  while the box lies inside it (`:120-122`); otherwise it takes box +/- `margin` (4, `assets_src/ui/minimap.json:2`),
  unions it with `current` (`:129-134`), sizes it to the **map's aspect** with at least `minimumSize` (32,
  `minimap.json:3`) (`matchAspect` `:38-52`, `extent` `:55-58`) and **re-centres it on that union** (`centreAxis`
  `:27-30`, `:138-139`). The new frame always contains the old one.
- Single owner: `GameInput::syncCameraFrame` `src/game/src/game_input.cpp:162-177`, called first in every `update()`
  (`:104`). It stores `m_frame` and copies it to `m_cameraMap.frame` (`:176`).
- Consumers:
  - Minimap image/crop: `MinimapRebuildKey::frame = m_input.minimapFrame()` `src/game/src/match_screen.cpp:743`
    (`game_input.hpp:141-143`), then `fitFrame` `minimap.cpp:147-159` (via `Minimap::rebuild`, `minimap.cpp:585`).
    The drawn area keeps the whole map's aspect; the frame is stretched into it.
  - Minimap view rectangle: `minimapViewEdges(m_minimap.fit(), visibleTiles(camera))` `match_screen.cpp:753-756`,
    `minimap.cpp:198-237`.
  - Minimap click: `minimapAimTile(*m_minimapFit, ...)` `game_input.cpp:363-371`.
  - Camera bounds: `workFrame` `src/game/src/camera.cpp:35-40` -> `clampCentre` `:60-68` -> `clampAxis` `:55-58`,
    from `clampCamera` `:212-220`, which runs at the end of every `updateCamera` (`:253`) and from `centreCamera`
    (`game_input.cpp:336-340`, `:641`).
  - Zoom limits: `minZoom(map, view)` `camera.cpp:195-204` uses the frame, but only through `playerZoom`
    `camera.cpp:49-51` (wheel `:92`, PageUp/Down `:109/:112`, Backspace `:247`). `clampCamera` clamps the zoom to the
    **whole map's** floor only (`:216-218`).

## 2. What the camera does when the bound is smaller than the view, and the chain to a move

- Zoom: **no code path changes the zoom when the frame changes** (verified). The only zoom writes are
  `camera.cpp:77, 109, 112, 218, 247`, `game_input.cpp:96`, and `:218` uses the whole map, which is constant. A
  smaller frame only raises the floor for *player* zoom-out, and `playerZoom` never raises a current zoom.
- Position: `clampAxis` (`camera.cpp:55-58`, Remake zbFull): when the view is larger than the bound on an axis
  (`low + half > high - half`), the centre is **set to the bound's middle**; otherwise it is clamped to
  `[low + half, high - half]`. The comment says so (`:53-54`), and so does C1b (`c1b-details.md:16`).

Chain from "fog reveals a tile" to "camera moves" (all verified in code, numbers worked by hand):

1. A unit's sight stamp sets explored bits (`src/sim/src/fog.cpp:290-326`, through `World::updateFog`
   `src/sim/src/world.cpp:861-864`).
2. Next frame, `GameInput::update` -> `syncCameraFrame` (`game_input.cpp:104`, `:173-176`): `exploredBox` grows past
   `m_frame`, `nextFrame` returns a larger frame **re-centred on the union** of box+margin and the old frame.
3. `m_cameraMap.frame` = new frame (`:176`).
4. Same `update()`: `updateCameraStep` (`:123`, `:1111-1117`) -> `updateCamera` -> `clampCamera` (`camera.cpp:253`)
   -> `clampCentre` -> `clampAxis`.
5. On every axis where the view is wider (or taller) than the frame, the centre is overwritten with the **new
   frame's middle**, so the camera jumps by the shift of the middle. When the frame finally grows past the view on
   that axis, the old centre (the old middle) can lie outside the new `[low + half, high - half]` and is clamped:
   one more jump.

Typical start (square map, explored 20x20 at the start, 1080p, map view ~1700 x 1080 px at zoom 1 = ~42 x 27 tiles):
the frame is 32 x 32 (minimum, square). X: view 42 > frame 32, so X is pinned to the frame middle and every growth of
the frame in X (in ~1-tile, re-centred steps) moves the camera sideways until the frame reaches ~43 tiles. Y: view
27 < 32, clamped normally; growth there never moves the camera (an enlarged frame contains the old one, so the old
allowed interval is inside the new one).

What the owner sees as "zoom out" (inference, not verifiable without running): the camera zoom does not change in
code. At the same moments (a) the minimap image rescales (the same drawn area now shows a larger frame), so the white
rectangle shrinks from the clamped full border to its true size, (b) the camera jumps, (c) black unexplored tiles in
the side bars become terrain, and (d) the zoom floor drops, so the next wheel-out goes further than before. Together
these read as "the camera got room and zoomed out". If the owner still sees the zoom number change with no input
after the fix, that would be a second cause not found here.

Not a cause (checked): the frame is never a frame late (synced before the camera step, `game_input.cpp:104`); the
first frame is not the empty-box placeholder, because fog is explored at assembly (`World::startFog`
`world.cpp:856-859`, called from `src/content/src/world_assembly.cpp:525`); `nextFrame` never shrinks the frame.

## 3. Why the minimap does not show what the camera shows (point 1, narrowed)

The camera may show beyond the frame on an axis where the view is larger (centring above). The minimap draws only
the frame, and `minimapViewEdges` **clamps** both rectangle corners into the drawn area (`minimap.cpp:208-217`), so
a view wider than the frame is drawn as a closed rectangle on the frame's border, as if the view fitted. This was a
deliberate C1 choice ("clipped and closed", `c1-details.md:12-16`, `:39-42`), unlike Remake, which drops lines whose
view edge is outside. The owner now wants the rectangle *clipped*: parts outside the image are not drawn, so the
rectangle is open on the sides where the view extends past the frame. Drawing-only change; camera and frame logic
untouched.

## 4. Why earlier fixes did not hold

- Pre-C1 (M8): bounds read back from the last minimap image, and `clampCamera` clamped the zoom to the frame floor,
  so exploring changed both zoom and position (`c1b-details.md:7-15`, `review.md:40-47`).
- C1 (`fix/game-camera-minimap-frame`): removed the frame from the camera altogether (bounds = whole map,
  `c1-details.md:7-11`). This removed the jumps but broke the owner's model; reverted by C1b.
- C1b (`fix/game-minimap-explored-crop`): restored the frame as the bound, fixed the read-back and the zoom
  dependency, but **kept zbFull's "centre on the bound when the view is larger"** for a bound that now changes during
  play. In Remake that rule is harmless because its bound (the map) never changes. The review already named exactly
  this scenario (`review.md:43-47`) and C1b fixed only its zoom half.
- The invariant never stated: *the set of camera positions the clamp accepts must only grow as the frame grows*
  (`allowed(old frame) ⊆ allowed(new frame)`); then a clamp after growth is the identity. zbFull's edges-in rule
  satisfies it only while the view fits inside the bound; the centring branch violates it.
- Why the test did not catch it: `tests/game/camera_test.cpp:206-222` "a growing frame leaves the zoom and the centre
  alone" starts with the view larger than the frame, but both grown frames are already larger than the view and the
  start centre (80, 52) happens to lie inside their allowed ranges, so it passes. No case grows a frame that stays
  smaller than the view, none grows it asymmetrically, and none uses `nextFrame`'s real output (aspect-locked,
  re-centred) or the `syncCameraFrame` + `updateCamera` sequence (`c1b-details.md:52`: no in-world test).
- Commit `1003ea85` ("crop the minimap and the camera bounds to the explored frame"): **not verified**; this agent had
  no shell for `git log/show` and the hash is not in `.git/logs/HEAD`. From the subject it is the M8-era step that
  made the frame the camera bound; the analysis above does not depend on its content.

## 5. Proposed fix (point 2): a reachable frame that only grows, separate from the shown frame

Two named frames, both owned by `GameInput`, one rule each:

- **Shown frame B** (unchanged): `nextFrame` output; the minimap image, the minimap click and the zoom floor use it.
- **Reachable frame R** (new, camera bound): `CameraMap::frame` becomes R instead of B. Rule, every update after the
  camera step's input and before its clamp (pure function in `camera.hpp`, e.g.
  `CameraFrame reachFrame(const std::optional<CameraFrame>& current, CameraFrame shown, const Camera&, CameraMap, view)`):
  1. `R = hull(R_prev, B)` (start: `R = B`).
  2. On each axis where the view at the current zoom is longer than R, `R = hull(R, view extent on that axis)`,
     rounded outward to whole tiles and clamped into the map (and the top pad).
  3. Classic or spectator: R = whole map (as today; `clampAxis`'s centring then only ever applies to the fixed map,
     which is Remake's case).
- `clampCamera` unchanged (edges-in, centring branch only reachable when the map itself is smaller than the view).

Why this removes the cause: R never shrinks and always contains the current view (step 2), so the camera's position
is always inside `allowed(R_prev)`, and `allowed(R_prev) ⊆ allowed(R_new)` because R_new ⊇ R_prev and both are at
least the view's size. A clamp after exploring is therefore the identity: exploring cannot move the camera, and it
never touched the zoom. Step 2 only fires on zoom-out or a larger window, never on exploring or panning (a pan cannot
make the view longer than R).

Observable effect vs today: at the start the camera stays where the start camera put it (centred on the start tile,
`shell.cpp:835-838`) instead of being re-centred on the frame; the black bars stay put while exploring fills them;
once the explored frame is larger than the view the behaviour is exactly today's.

Point 1 (drawing only): `minimapViewEdges` (`minimap.cpp:198-237`) clips instead of clamping: an edge whose line
lies outside the drawn area is not emitted; the others are shortened to it. Keep C1's anti-flicker by treating an
edge within one image pixel (or a few 1/65536) outside the border as on the border, so a view exactly at the zoom
floor stays closed. The top pad above row 0 then needs the same tolerance or an explicit `topPad` allowance
(Remake draws it on the top border). `GameUi::setMinimapView` (`game_ui.cpp:242-255`) already handles missing edges.

## 6. Invariants to pin with tests (`tests/game/camera_test.cpp`, `tests/game/minimap_test.cpp`)

Pure tests (no World), driving `nextFrame` + `reachFrame` + `clampCamera` the way `GameInput` does:

1. Explored box smaller than the view: on a 128 x 128 and a 160 x 96 map at 1696 x 1080, grow the box one tile at a
   time in each direction (and diagonally, asymmetrically) for 40 steps with no input: after every step `zoom` and
   `centreX/centreY` are bit-identical to the start.
2. Same sequence across the transition where the frame becomes larger than the view on one axis: still unchanged.
3. `R ⊇ B` and `R ⊇ visibleTiles(camera)` after every step; R never shrinks.
4. Property: `allowed(R_prev) ⊆ allowed(R_new)` for random grow sequences, i.e. `clampCamera` after growth is the
   identity for any camera that was clamped before it.
5. Zoom-out at the floor then zoom-in: R grew by the view, the camera is never moved by the next exploration step.
6. Classic: R is the whole map, unchanged by exploring.
7. Replace `camera_test.cpp:206-222` (its start centre passes by luck) with 1-2 above; keep `:224-242` (zoom floor).
8. Minimap clip: a view wider than the frame on X gives only top and bottom edges spanning the drawn width; a view
   inside the frame gives four edges; a view at the zoom floor (+-3/65536 past the border) still gives four edges;
   no pixel outside the drawn area (existing property loop, adapted).

## 7. Open questions (owner) with recommendations

- Q1 Clip vs closed rectangle: C1 implemented "clipped and closed" (clamp) at the owner's request; the new request is
  a real clip (open sides). Recommendation: real clip (Remake's look), with the sub-pixel tolerance; confirm that an
  open rectangle on the sides is what the owner wants.
- Q2 Clip to the image or to the drawn area: on a non-square map the bands are transparent. Recommendation: the drawn
  area (the frame); outside it nothing of the map is drawn.
- Q3 After a zoom-out and back in, R keeps the larger extent, so the player can pan into the black strip the wider
  view showed (at most one view width beyond B). Recommendation: accept (it is fog-black, and the alternative,
  shrinking R, reintroduces moves).
- Q4 Start position: the camera stays on the start tile rather than snapping to the frame middle on frame 1.
  Recommendation: accept (Remake opens on `CenterScreen`; nearly the same place).
- Q5 After load, R is rebuilt from B and the restored view (not saved); a slightly smaller pan area than before the
  save. Recommendation: accept, as C1b did for B.

## 8. The handover's open decision (B = explored box + margin of black tiles, `minimap.json` margin)

It fits and is already in place: `nextFrame` adds `settings.margin` (4 tiles) around the box (`minimap.cpp:125-128`),
and `MinimapSettings::margin` is parsed (`src/data/src/minimap_settings.cpp:73`, range 0..64). It is orthogonal to the
fix: it decides how much black shows inside B; R decides where the camera may go. A larger margin makes the frame
exceed the view sooner, which only hides the bug, so it is not a substitute for R.

## 9. Size of the fix

One module (`game`), no sim, save or data change.

| Part | Read | Write |
|---|---|---|
| `camera.hpp/.cpp` (`reachFrame`, header contract) | ~410 | ~45 |
| `game_input.hpp/.cpp` (`m_reach`, call after input, before clamp; classic reset) | ~150 | ~20 |
| `minimap.cpp` `minimapViewEdges` clip + header comment | ~60 | ~30 |
| Tests `camera_test.cpp`, `minimap_test.cpp` | ~300 | ~150 |
| Docs: `deviations.md` #66 wording, `docs/design/minimap.md` view rectangle | ~60 | ~10 |

About 1000 lines to read and 250 to write: one Opus/Sonnet slice within budget. Order note: the reach step must run
after `updateCamera`'s input and before its `clampCamera`; simplest is to pass R into `updateCamera` via
`CameraMap::frame` computed from the camera *before* input (step 2 then uses the pre-input view and the clamp catches
a zoom-out within the same frame on the next update), or to split `updateCamera` into input and clamp. Prefer the
split: it keeps "a zoom-out never moves the camera" exact in the same frame.
