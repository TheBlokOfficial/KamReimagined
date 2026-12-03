# Session 145: phase 5, fog render rule, house worker sight, S4 gates

**Done.**
- House sight (radius 6) only while the house's assigned worker is inside; workerless houses never see (`16f9fc1`).
- Fog render, final: ground-level objects and houses are drawn under the fog like terrain (per pixel); trees are the
  only exception (grey = one shade from the foot vertex, black covers only what lies in front of the foot). Trees are
  marked by `"tree": true` in `assets_src/objects/map_objects.json` (all trees, conifer, dead trees, palms; cacti and
  stumps are ground). A house foot-row rule was tried and dropped by the owner after testing.
- `--dynamic-fog` command line flag for `--map` and generated matches (until the S5 selector).
- ADR-0029 S4: enemy search, ranged check, attack order and world sounds gated by `isVisible`; `!CLEAR_UP` parsed and
  applied after `startFog`. Hand-built test worlds use `tests/support/fog_setup.hpp` (`withMapExplored`). Map:
  [s4-gates-map](../design/fog-recon/s4-gates-map.md).
- Fog documents moved to the per-hand model; S9 scope extended in [fog-of-war.md](../design/fog-of-war.md).

**Decisions (owner).** Workers act on the real world as in Remake; the player sees grey tiles from memory once S9
lands, no "?" bubble. S9 stays in place and also remembers terrain type and heights, with transitions computed from
the player's view. Archers shoot only at visible enemies (range ~11 > sight 9, as Remake). Houses always under fog.

**Decisions (orchestrator).** Initial revealers are not stored until S7 needs them. Unstarted fog in hand-built test
worlds is fixed in the tests, not in game rules.

**Next (in this order).**
1. Diagnose a possible bowman delay: in the S4 scenario work, a bowman ordered to walk at tick 200 (idle long, target
   visible and in range) killed the target only by tick ~1500 instead of ~400. Reproduce with a scenario, find the
   cause in enemy-check timing.
2. Fog S5 (mode selector in match setup), then S6 (`seenHouses`, enemy houses as last seen — today they vanish when
   not visible). Events mapping and E1-E3 can run in parallel.

**Known gaps.** The `!CLEAR_UP` loop in `buildWorld` has no test (only the World calls are tested). `fogShare` meaning
is a TODO for the mission events slices. A git stash "stray render draft from houses-fog agent" and old agent
worktrees in `.claude/worktrees/` can be dropped. Unaudited scope since `627dc3c`: fog S1-S4, house sight, per-hand
fog, object render.
