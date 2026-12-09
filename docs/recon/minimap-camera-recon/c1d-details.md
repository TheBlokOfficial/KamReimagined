# Camera bound, frame margin, game speeds (branch fix/game-camera-bound-growth)

## Why the camera moved, and why the fix removes it
The camera was clamped to the explored frame. The frame grows and re-centres on the explored area while units
explore; on an axis where the view was larger than the frame, the clamp rule "centre on the bound" put the camera on
the frame's middle, so each growth moved it. Now the camera is clamped to a separate reachable frame
(`reachFrame`, `src/game/src/camera.cpp`): the explored frame joined with the previous reachable frame, widened in whole
tiles until it holds the view. It never shrinks and always holds the view, so after exploring the clamp changes
nothing. It widens only on a zoom-out or a larger window (computed after the input's zoom, before the clamp:
`moveCamera` split from `updateCamera`). The zoom floor still uses the shown frame.

## Frame margin tracking
The frame grew in steps because `nextFrame` kept the frame while the explored box (without margin) was inside it, so
the margin was used up before the frame jumped out by a new margin. This was deliberate in docs/design/minimap.md
("does not rescale on every explored tile"); replaced by live tracking per the owner (doc updated). Cost: one more
minimap rebuild per frame change; the raster cost is fixed by the panel size and rebuilds already run every 10 ticks,
so not measurable. Margin now 8 in `assets_src/ui/minimap.json` (struct default in
`src/data/include/kr/data/minimap_settings.hpp` also 8). The file is copied to the build's `data/` by a file-level
CMake rule: editing it needs a build (no recompile, only the copy), no pack re-import. Tests use their own settings.

## White rectangle
Already clamped closed to the drawn area (non-square bands included); no code change. Pinned again in the new explore
test with the real frame on a 160x96 map.

## Speeds
`src/game/include/kr/game/game_speed.hpp`: speed in tenths (10, 15, 30, 100); `speedLabel` prints "x1.5".
`FixedStepLoop::advance` takes tenths and keeps game time in 1/10 ns; cap 5 ticks x speed rounded down (7 at x1.5).
Deviation #79 added. No data file existed for speeds, so changed in place.

## Tests
`tests/game/minimap_test.cpp` (explore invariants, zoom-out then explore, classic, margin per tile),
`tests/game/camera_test.cpp` (growth test replaced), `tests/game/fixed_step_loop_test.cpp`, `game_speed_test.cpp`.

## Not done: task 3 (map objects on grey fog from the seen view)
Budget ran out before it was started. Brief: `docs/recon/fog-memory-recon/trees-research.md` (on main); bug at
`src/game/src/game_session.cpp` ~258, `beginFrame` gets `m_world.terrainView()` instead of `m_seenView.view(m_world)`.
Start from branch tip d8b6cccd; own commit `fix(game): draw map objects on grey fog from the seen view`.

## Drive-by opportunities (not done)
- `minimap.cpp` comment in `minimapViewEdges` and the old C1d note propose a clip; the owner chose clamp, so the
  recon file c1d-diagnosis.md section 5 point 1 is outdated.
