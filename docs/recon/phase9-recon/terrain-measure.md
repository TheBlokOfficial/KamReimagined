# terrain-measure

**Goal.** Time `PassabilityCache::update` on a 3x3 rect and `TerrainRenderer::update` over the full map, at map sizes
256 and 1024, before the terrain slices. Record the numbers in the design note.

**Depends on.** Nothing. Run it with no other builds or heavy processes on the machine, since they skew the times.
Design: [terrain-state.md](../../design/terrain-state.md), paragraph "Unverified".

**Files to change.** `tests/sim/road_route_test.cpp`, `tests/render/terrain_gpu_test.cpp`,
`docs/design/terrain-state.md`. No production code, no CMake change.

**Public signatures to add.** None.

**Write sites this slice moves.** None.

## Steps

1. In `road_route_test.cpp` add `TEST_CASE("PassabilityCache update time on a 3x3 rect", "[sim][slow][benchmark]")`.
   For sizes 256 and 1024: a flat grass map with a one-tile-wide road along row `y = n/2`, across the whole width. Build
   the cache with `rebuild` outside timing. Rect: `{n/2-1, n/2-1, n/2+2, n/2+2}`. 20 samples of each:
   - unchanged: `update` without an edit, require false;
   - changed: toggle the overlay of tile `(n/2, n/2)` between `Road` and `None`, then `update`, require true. After each
     sample check that `walkConnectAt(n/2-2, n/2, Passability::WalkRoad)` and the same at `n/2+2` differ with the road
     cut and are equal with it restored.
   Only the `update` call is timed; the edit and the checks are outside.
2. In `terrain_gpu_test.cpp` add
   `TEST_CASE("TerrainRenderer update time on a full map", "[render][gpu][benchmark]")`. Set up as the excerpt below
   (window, synthetic tileset and style, `setTerrain` on a bare `Terrain(n, n)`, sizes 256 and 1024), outside timing.
   20 samples: change one vertex height, one vertex kind and one tile's road overlay (different values each sample), then
   call `update(terrain.view(), dirty)` with
   `dirty{.rect = {0, 0, n+1, n+1}, .mask = Height | Kind | Overlay}`. Call `glFinish()` before starting the clock.
   Record two times: the call alone, and the call plus a following `glFinish()`. No pixel check.
3. Each case prints with `std::cout` the median per size and variant, in ms. No timing threshold passes or fails a test.
4. Run:

```
tools/check.ps1 -Config release -Full -Filter 'PassabilityCache update time|TerrainRenderer update time'
```

   The output of passing tests is in `build/release/Testing/Temporary/LastTest.log`, not in the log `check.ps1` names.
5. In `docs/design/terrain-state.md`, in the "Unverified" paragraph, replace the sentences that ask for these
   measurements with the results: release build, map pattern, rect and mask, 20 samples, median in ms, machine and GPU,
   and which side of about 4 ms each falls on (cache and renderer separately). Keep the rule that follows from the 4 ms
   threshold. If the GL context is skipped, the renderer times stay marked unmeasured.

## Tests

The two new cases are the whole test work. The command of step 4 must report 0 skipped; then `tools/check.ps1` must
pass. No golden file is touched.

## Done when

Both commands pass and the design note holds the four cache times and the four renderer times (or says the renderer
is unmeasured and why).

## Excerpts

`src/sim/src/walk_connect.cpp:108-145` (what `update` costs: the rect recompute, then a whole-map relabel on change):

```cpp
bool PassabilityCache::update(const Terrain& terrain, const PassabilityRules& rules, TileRect rect,
                              HeightScale scale) {
    assert(terrain.width() == m_width && terrain.height() == m_height);
    bool changed = false;
    for (std::int32_t y = std::max(rect.y0, 0); y < std::min(rect.y1, m_height); ++y) {
        for (std::int32_t x = std::max(rect.x0, 0); x < std::min(rect.x1, m_width); ++x) {
            changed = recomputeTile(terrain, rules, x, y, scale) || changed;
        }
    }
    // A local relabel (as the Remake tries) would save little on our map sizes and risk ids that differ
    // from a rebuild.
    if (changed) {
        relabel();
    }
    return changed;
}
```

`tests/sim/road_route_test.cpp:203-228` (existing hidden benchmark; reuse its clock code and `passabilityRules()`):

```cpp
TEST_CASE("Whole-map relabel time with the WalkRoad passability", "[.benchmark]") {
    using Clock = std::chrono::steady_clock;
    constexpr std::int32_t kSize = 1024;
    ...
        kr::sim::PassabilityCache cache;
        cache.rebuild(terrain, passabilityRules());

        constexpr int kRepeats = 20;
        const auto start = Clock::now();
        for (int i = 0; i < kRepeats; ++i) {
            terrain.setTileOverlay(1, 1, (i % 2 == 0) ? TileOverlay::Road : TileOverlay::None);
            REQUIRE(cache.update(terrain, passabilityRules(), {0, 0, 3, 3}));
        }
        const double updateMs =
            std::chrono::duration<double, std::milli>(Clock::now() - start).count() / kRepeats;
```

`tests/render/terrain_gpu_test.cpp:299-309` (setup; `syntheticTileset` and `syntheticStyle` are in the same file, GL
functions come with `gpu_test_support.hpp`):

```cpp
TEST_CASE("update() with dirty rectangles gives the same picture as a full upload", "[render][gpu]") {
    auto window = createWindowOrSkip();
    OffscreenTarget target(kViewport);
    REQUIRE(target.complete());
    const auto tileset = syntheticTileset();
    ...
    TerrainRenderer incremental = createRenderer(tileset, syntheticStyle());
    incremental.setTerrain(world.terrainView(), 9);
```

`src/render/src/terrain_renderer.cpp:461-489`: `update` falls back to `setTerrain` when the size differs, so keep the
size; `Height` uploads heights, `Kind` refreshes the appearance over the rect (which covers the overlays).

## Size

About 570 lines read, 130 written.
