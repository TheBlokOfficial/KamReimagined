# World god-object assessment and split timing

Pinned to `0d891ec9`. Read: `src/sim/include/kr/sim/world.hpp` (all 1591 lines), `docs/architecture/sim.md` (64-193), `docs/status.md` (phase table, queue, audit), `player_view.hpp` (grep). Sampled callers by grep only.

## 1. What the header holds
- Data: `FieldEntry`, `kMax*` constants, a few small private structs (`PlanKey`, `DigStep`, `DeliveryTarget`, `UnlockRuleMasks`).
- Templates: declarations only (`visit`, `visitFields`, `forEachHousePlanKey`, `applyHouseCommand`); bodies in .cpp.
- Inline bodies: a dozen one-line accessors; longer only `setHouseTerms`, `setChartPeriod`.
- Public API: lines ~74-745 (~670), over half are contract comments (CLAUDE.md requires them).
- Private: lines ~746-1478 (~730), several hundred method declarations with comments: subsystem internals.
- Fields: lines 1479-1589 (~110), flat list of ~60 members.
- Implementation is already spread over ~45 `src/sim/src/*.cpp` files; `world.cpp` has 64 `World::` definitions. So the 1100-line .cpp is only the core (constructor, tick, house lifecycle, some applies).
- Line counts are estimates from reading, not measured.

## 2. Responsibilities
Entity registries (houses, units, groups, projectiles, deliveries, plans); terrain, trees, fields; hand settings (controllers, alliances, locks, unit choices, distribution); stats, charts, goals, mission events; fog; command queue and tick; movement (pathfinder, interactions, exchange); groups and combat; construction; logistics; house roles (school, barracks, inn, market, work); snapshots, save, hash, invariant checks.
- Cohesive and cleanly cut already (own .cpp each): movement, logistics, groups/combat, construction, market/school/barracks/inn.
- Shared by nature: the registries (a unit is one actor for many systems), which justifies a facade.
- Verdict: god object inside `sim` (flat members, every system sees and writes everything, `sim.md:179`; `m_logisticsDirty` and `m_handStats` written from many files). Not a god object toward callers: ~394 `World&` mentions in 96 files, mostly reads and `enqueue`; `PlayerView` holds `const World*` without including `world.hpp`, so phase 10 AI is isolated.
- `sim.md:64-105` already specifies the target (composition of state structs with one owner each, `WorldBuilder`, `WorldView`); `sim.md:179-189` lists it as steps 4, 5, 6 not yet done. Only `HandStats` and `FogState` exist.

## 3. Options
- A. Header tidy: move inline bodies and templates to .cpp, private headers per domain. ~100-200 lines, determinism/save/hash risk negligible, buys little (header is long from declarations).
- B. Extract per-domain state structs behind `World` as facade (sim.md steps 4-5: `HandSettings`, `TickState`, `GrowthState`, `TerrainState`, `PlanState`, `LogisticsState`, `MovementState`, `GroupState`, `CombatState`). Thousands of lines across ~45 files, external callers nearly unchanged. Risk medium: save block order (`visitFields`) must stay byte-identical (sim.md:129-137), tick phase order unchanged; needs a layout-fingerprint test first. Buys the real fix: one owner per field.
- C. Full `WorldBuilder` + `WorldView` (step 5-6): moves setup mutators (`insertBuiltHouse`, `add*Wares`, `placeRecruit`, `setHouseTerms`, `setMarketTrade`) and touches scenario code (`scenario_order_table.cpp` alone has 35 `World&`). Risk high, needs ADR and format bump. Buys clean runtime API.

## 4. Timing
- 8.8 and 8.9 touch World mainly through save/load/hash and snapshot start (`world_save.cpp`); B reorders block ownership, so doing it during them doubles the regression risk. The 8.8 design note does not mention World (0 grep hits).
- Phase 9 editor adds map format and terrain mutators and benefits from `TerrainState`/`WorldBuilder`.
- Phase 10 `PlayerView` is already decoupled; neither eased nor blocked.
- Recommendation: after phase 8 closes (8.8, 8.9), after the phase 8 risk audit (last audit `8c044cfc`, many unaudited changes since, status.md:74-78), before phase 9. Audit first on the current layout so it does not chase a moving target. Runner-up: during phase 9, worse because the editor adds mutators on the old layout.

## 5. Slice estimate (option B)
About 6-8 slices: (1) save-layout fingerprint test, small; (2) `HandSettings` + `TickState`, small/medium; (3) `GrowthState` + `TerrainState`, medium; (4) `PlanState` + plan index, medium; (5) `LogisticsState` with the due flag, medium (~40 sites); (6) `MovementState`, `GroupState`, `CombatState`, large, 1-2 slices; (7) header tidy (A) and `sim.md` update, small. Option C adds 3-5 slices plus an ADR.

## Not verified
Exact field and comment line counts, .cpp file sizes, test usage of `World`.

## Build-time measurement

Commit `0d891ec9`, build/debug (Debug, MinGW GCC, Ninja), 12 logical cores, check.ps1 runs ninja with -j6; `CCACHE_DISABLE=1` so touches are not absorbed by ccache. Touch = timestamp only.

**Fan-in** (`ninja -t deps`, 718 live TUs): 243 TUs (34%) depend on world.hpp. By target: kr_sim 46, kr_game 35, kr_content 22, kr_render 9, kr_menu 8, kr_host 7, kr_server 4, tests 112 (sim 35, content 26, game 26+1, host 8, render 8+4, menu 2, ai 1, server 1). 148 files (headers included) include it directly. For scale, house.hpp reaches 276 TUs, unit.hpp 255, terrain.hpp 271, command.hpp 270, entity_id.hpp 283: world.hpp is not the widest header, the sim state headers it drags in are.

**Incremental (touch, rebuild all targets, no tests):**

| Touched | Wall | Objects rebuilt | Sum of compile time |
|---|---|---|---|
| `world.hpp` | 132 s | 203 | 660 s |
| `group_combat.hpp` (6 TUs) | 16 s | 12 | 30 s |
| `src/sim/src/market.cpp` | 14 s | 2 | 3 s |

The wall time includes relinking the test exes and the game. (203 of 243: the rest were not stale in this build.)

**Full-build share** (`.ninja_log`, 766 object entries, no clean rebuild forced; entries come from several builds, 249 are under 1 s, probably older cached or tiny): world.hpp TUs are 723 s of 1367 s total compile time (53%); mean 3.0 s per world TU against 1.2 s for the rest. Slowest 10 (s): game/shell.cpp 11.6 (W), game/application.cpp 8.5 (W), game/scenario.cpp 8.2, sim/world_save.cpp 7.7 (W), content_tests/lanes_save_test 7.5, sim_tests/slot_trade_test 7.5, content/scenario.cpp 7.4, game_tests/mission_units_test 7.2, game_tests/guest_start_test 7.1 (W), server_tests/lobby_server_test 7.1 (W). No single TU dominates.

**world.hpp includes**: 40 `#include` lines, 31 of them `kr/sim/*` and `kr/data/*` headers (house, unit, pathfinder, terrain, snapshot, plan, pool, fog, ...) plus standard `<array> <compare> <cstddef> <cstdint> <optional> <span> <utility> <vector>`. It is 1591 lines. No third-party or heavy standard headers (no `<map>`, `<string>`, `<algorithm>`, iostream); the cost is the sim state headers, all of which every includer pays for.

**Conclusion**: Touching world.hpp (or any widely shared sim state header) costs about 2 minutes wall and 11 CPU-minutes, 8x a small-header touch and 9x a `.cpp` touch in wall time (22x and 220x in compile CPU time), so for edits to World's members it is a real incremental bottleneck. A per-domain split helps only if callers stop including world.hpp (or the split headers are included selectively), since the 243 TUs would otherwise still recompile on every change, and the widest headers (house, unit, terrain) would still fan in to roughly the same set.
