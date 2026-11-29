# 2026-11-21: session 120, world.cpp cut B, tick contract fixes, ADR-0022 S2–S4, ADR-0023

## Done

- **Cut B.** `world_houses.cpp` (567), `world_fields.cpp` (128), `world_commands.cpp` (248); `world.cpp` 972 lines.
- **Tick contract fixes** from the session-117 review: `tick` stable-sorts `m_pending` by hand (kNoHand last);
  `saveWorld` asserts `!hasPendingCommands()` (new `World` query); end-of-tick assert that `m_tickDirty` is empty.
  None fired, no test changed; `sim.md` updated.
- **ADR-0022 S2–S4.** `scenario.cpp` split into `scenario_build/resolve/setup/orders/run.cpp` with
  `scenario_internal.hpp`; the parser into `scenario_parse.cpp` (core), `_world`, `_orders`, `_expect` with
  `scenario_parse_internal.hpp`; order table `scenario_order_table.cpp` (+41 lines); expectation table
  `scenario_expect_table.cpp` (−47 lines). With several failures in one expectation the listing order may now differ
  (accepted); single wording and verdicts unchanged.
- **ADR-0023 house roles**, Accepted, from [house-roles.md](../design/house-roles.md), its
  [review](../archive/reviews/house-roles-review.md) and the maps `house-roles-sim.md`, `house-roles-ui.md`.
- Every merge: build warning-free, quick suite 1076/1076; full ctest 1084/1084 on `main` 8030bd3; hash dump on 8030bd3
  identical to the base taken at bcdb803.

## Decisions (orchestrator)

- Save precondition as a debug assert plus a query, not a changed `saveWorld` return type (no callers in `src/` yet).
- Side tables for role state rejected after review (net +100 lines, save bump, lifecycle); role structs in `House`.
- Loader will reject `market` with `accepts` (today's ladders test them in different orders); load check gets a
  mode-free `pairPossible`.
- S3 merged despite +41 lines: one row per keyword is the structural goal; the cost is per-keyword signatures.
  Two small warts left: `Parser` lost `private:` (table functions use its members), and the `SetMarketWares` row has a
  `noCommand` stub because `enqueueMarketWares` still issues its commands from `scenario_run.cpp`.

## Next

1. ADR-0023 slices 1a–7 (sim/data; mapping slice before each sim slice, hash dump per slice, report line balance).
   Slice 7 touches about 22 call-site files: split it by role in its mapping.
2. ADR-0022 S5 (`GameSession` scenario driver interface), parallel with 1 (disjoint files).
3. ADR-0023 slices 8–10 (panels, clicks) after 7; the owner checks them in game.
4. `WorldBuilder` only as far as phase 4 needs, then the heat-map rerun (roadmap, "Ocena i punkt końca").
5. Stale agent worktrees in `.claude/worktrees/` (about 100 plus this session's) wait for the owner's call.
