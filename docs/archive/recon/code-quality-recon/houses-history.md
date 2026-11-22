# House additions: what they cost (git history)

Method: 66 hand-picked feature and test commits (2026-10-20 .. 2026-11-20) grouped into 14 cases; `git show --numstat`, lines **added** per area. Merges, docs and WIP commits excluded; some cases overlap (the inn shares `400c845` with the school, counted once in the school/inn rows only where noted). Counts are approximate, grouped by commit hash chosen from `git log --grep`.

Areas: data = `assets_src/` JSON; dcode = `src/data/` (loaders); sim; game (importer, scenario runner, input); ui; render; tests = C++ tests; scen = `tests/data/scenarios/*.json`.

## Cases

| Case | Commits | Files | data | dcode | sim | game | ui | render | tests | scen | Touches house.hpp / world.hpp / save / panel / command |
|---|---|---|---|---|---|---|---|---|---|---|---|
| G1 base (inputs, outputs, recipes, house economy state, enter work house) | 6 | 40 | 68 | 768 | 518 | 51 | 0 | 0 | 775 | 0 | yes / yes / yes / no / no |
| Woodcutter (first real worker: chop/plant, loss, door) | 7 | 37 | 9 | 304 | 664 | 203 | 0 | 0 | 382 | 193 | no / yes / yes / no / no |
| Sawmill (first plain converter) | 3 | 10 | 0 | 13 | 0 | 9 | 0 | 0 | 26 | 162 | no (scenarios only) |
| G3 six food/metal plans (bakery, mill, butcher, smelters...) | 2 | 12 | 43 | 228 | 95 | 0 | 0 | 0 | 207 | 0 | yes / no / no / no / no |
| Quarry (stonemason dig trip) | 1 | 6 | 4 | 0 | 67 | 0 | 0 | 0 | 15 | 79 | no / yes / no / no / no |
| Mines (iron, gold, coal) incl. placement rule | 4 | 25 | 10 | 52 | 87 | 57 | 0 | 0 | 179 | 164 | no / no / yes / no / no |
| Farm (farmer sow/cut) | 3 | 14 | 4 | 34 | 126 | 0 | 0 | 0 | 54 | 85 | no / yes / yes / no / no |
| Vineyard (vintner) | 3 | 19 | 4 | 3 | 78 | 5 | 0 | 60 | 2 | 84 | no / yes / no / no / no |
| Fisherman (trips, failed catch) | 3 | 13 | 5 | 71 | 198 | 0 | 0 | 0 | 82 | 129 | no / yes / no / no / no |
| Swine farm + stables (beasts) | 3 | 22 | 6 | 25 | 54 | 26 | 0 | 39 | 83 | 159 | yes / yes / yes / no / no |
| School (queue, train, page) | 7 | ~45 | ~12 | ~0 | 497 | 261 | 144 | 0 | 484 | 47 | yes / yes / yes / yes / yes |
| Barracks (recruit, equip, rally, page) | 8 | 44 | 0 | 64 | 592 | 295 | 143 | 49 | 72 | 137 | yes / yes / yes / yes / yes |
| Inn (eating, hungry walk) | 5 | ~35 | ~18 | ~280 | 444 | 90 | 0 | 0 | 362 | 88 | yes / yes / yes / no / no |
| Market (trade, exchange, page) | 8 | 53 | 78 | 541 | 366 | 247 | 195 | 65 | 274 | 87 | yes / yes / yes / yes / yes |

Extra data points: armor workshop "refuse input ware" (2 commits, 18 files, sim 49, ui 17, game 26, scen 94): a per-house toggle that cost a command, UI rows and scenario vocabulary. TakeOut delivery mode (`30028fd`, `b9414b6`, `fbe2c87`) and house close were generic mechanics added across store, barracks, market and school at once, each time touching `world.hpp` and the save format.

## Data-only?

Only the second-line plain houses came close. Examples: `95950ae` (swine farm and stables plans, 70 lines, 5 files, but needed a loader field `beasts` plus a sim and render follow-up), `14fe6ac`/`1140a98` (six food/metal plans: 15 lines of JSON but 249 lines of loader and engine change first). Nothing in the history is a house added as JSON alone. The closest, `9e99c0e` (quarry, +5 lines of JSON), still needed +67 sim lines and two scenario files because the stonemason's dig trip was new behaviour.

What is data now: `assets_src/houses/houses.json` (33 types: footprint, cost, workers), `work_plans.json` (78 lines, plans), `build_menu.json`, `market.json`, `ware_distribution.json`. The generic part worked: footprints, costs, build tree, construction, ware accept and the logistics pass were never per-house.

## Shotgun set (files in src/ touched by the 66 commits)

| Count | File |
|---|---|
| 30 | `sim/include/kr/sim/world.hpp` |
| 20 | `sim/src/world.cpp` |
| 16 | `sim/include/kr/sim/world_save.hpp` (save format / fingerprint) |
| 14 | `sim/src/house_work.cpp` (1147 lines, one file for all house work) |
| 11 | `data/src/work_plans.cpp`, `data/.../work_plans.hpp`, `sim/.../unit.hpp` |
| 10 | `assets_src/houses/work_plans.json`, `sim/.../house.hpp` (305 lines) |
| 9 | `game/src/scenario_expect.cpp`, `data/src/house_types.cpp` |
| 8 | `game/src/scenario.cpp`, `game/src/world_assembly.cpp`, `data/.../scenario_file.{hpp,cpp}`, `data/.../house_types.hpp` |
| 7 | `assets_src/houses/houses.json`, `sim/.../command.hpp`, `sim/.../rng_domain.hpp` |
| 6 | `game/src/game_input.cpp`, `sim/src/unit_walk.cpp`, `ui/.../house_panel.hpp` |

Every behavioural house (woodcutter through market) touched `world.hpp` (all but mines and sawmill) and about 70% touched the save code. Scenario test vocabulary (`scenario*`, `scenario_file`) is a second shotgun layer: each new house mechanic first needs new scenario keys (parser in `data`, runner in `game`, expectations).

## Trend

Not flat, not falling: it is bimodal. The generic spine (G1 base, door step, carriers, construction, plans) cost the most up front (~2200 lines added in sim/data/game plus ~780 tests). After it, houses whose behaviour is "stand inside, wait N steps, produce output" cost nearly zero (sawmill: 0 sim lines, scenarios only; six plans: 95 sim lines shared). But every house with an outdoor worker trip got its own code path inside `house_work.cpp`: woodcutter 664 sim, fisherman 198, farm 126, vintner 78, quarry 67. A "field work kind set" (`6ca34e9`, append-only) is the only visible generalisation, and it cut later cases (quarry 67, vineyard 78 vs woodcutter 664) but each still added world.hpp state and often save fields. Houses with player-facing mechanics (school, barracks, market, inn) cost 1000-2000 lines each, spanning sim, save, command, game input, UI panel and render. No second instance of such a mechanic reused the first one's code (barracks after school re-added queue/choice storage, panel page and commands).

## Verdict

The thesis holds for the static part (footprint, cost, workers, wares, build tree: data from the start) and fails for behaviour: house work is hand-coded per kind, house state lives in `world.hpp` and the save format per mechanic, and every UI page is bespoke. Cost drivers, in order: (1) world.hpp + save format growth per mechanic; (2) per-kind trips inside the 1147-line `house_work.cpp`; (3) bespoke panel pages with their commands; (4) scenario vocabulary and loader extensions before each test; (5) tests (about 30-40% of added lines in most cases, expected by project policy). A per-house state slot declared in data (schema-driven state, save and panel rows) and a work-step vocabulary (walk to area, act, carry) would turn most plain-worker houses into JSON; the unique mechanics (school, barracks, market, inn) would remain code but should share queue, choice and panel-page building blocks.
