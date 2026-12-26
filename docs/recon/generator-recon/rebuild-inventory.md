# Generator rebuild: inventory of what exists

Pinned to `e5a1a1b8` (main), 2026-12-26. Read-only skim: nothing was built or run. Line counts are file lengths.

## 1. What the editor panel needs from the generator

The panel is `src/game/src/editor/generator_view.{hpp,cpp}` (~430 lines). It is the only user of `mapgen` in `src/`.

| Needed | Contract as used | Source |
|---|---|---|
| `kMinPlayers`, `kMaxPlayers` | 2..12, player slider | generator_view.cpp:98 |
| `GeneratorSettings{seed, players, teams, size}` | `uint64` seed; teams offered 0, 2, 3, 4 (0 = free for all); `size` = square edge, always set by the panel | generate.hpp:19-24, view.cpp:34,92-93 |
| `loadGeneratorNumbers(dataDir)` -> `{numbers, error, ok()}` | panel reads only `numbers.minEdge/maxEdge`; a failed load disables Generate | view.cpp:87,101,334 |
| `recommendedEdge(players, numbers)`, `smallestEdge(players, numbers)` | size on player change; floor for the size slider | view.cpp:152,159 |
| `GeneratorRules{sim, import, numbers}` | borrowed references | view.cpp:206 |
| `generate(settings, rules)` | runs on a `std::jthread`: pure, thread-safe on const data; no progress or cancel | view.cpp:207-210 |
| `GenerateResult{optional<content::MapDocument> map; bool accepted; report}` | no map = "none"; map but not accepted = "flawed", still loaded | view.cpp:225-234,283-300 |
| `report.size`, `report.failures`, `report.planFailures` | logged; first two translatable failures shown | view.cpp:219-230,292 |

Not used by the panel: `GenerateResult::plan/strips`, the other `Report` fields, `CoalField/CoalHolding`, everything in `plan.hpp`, `point.hpp`, `pencil_plan.hpp`.

**String coupling** (view.cpp:44-80): a leading `"player N"`, then the first substring hit of `stage `, `refused`, `no plan`,
`cannot walk`, `no place for`, `buildable`, `soil`, `timber`, `iron_mine`, `gold_mine`, `: stone`, `: coal`, `: iron`,
`: gold`. Unknown reasons are log-only. Inference: a `{enum reason, player}` pair instead of strings removes this for a
small panel edit (`describe()`).

**Other couplings.** The map goes through `mapdoc::EditorDocument::replaceMap` (one undo step; title, author and
description of the open map are kept, history.cpp:95-114), so the document must carry players, teams and starts (today set
in document.cpp:68-82). Texts `kTextEditorGen*` (own_texts.hpp:166-188). Scripted use: `EditorShow`
players/teams/mapSize/seed/generate/confirm (application.hpp:72-79). A layout test sizes the status text
(tests/game/editor_layout_kam_remake_test.cpp:379).

**Smallest interface:** the table above, ~60 header lines. With it the panel, `terrain_page` and the command line stay
unchanged. Rectangular maps would need a panel change.

## 2. Code: keep / remove / unsure

Outside users of `mapgen`: `src/game` (CMake DEPS, generator_view), `tools/mapgen`, `tests/mapgen`,
`src/app/CMakeLists.txt:18` (ships `mapgen/generator.json`), root `CMakeLists.txt:50`, docs (overview.md, tools/README.md).
`mapdoc` does not depend on it. `core/value_noise`, `sim::RngDomain::MapGen` and `sim/terrain_generator.cpp` (the menu's
random world, not this generator) lie outside and stay.

Total in scope: src/mapgen 12083, tools/mapgen 1049, tests/mapgen 1958, generator.json 50 = **15140**.

| Files | Lines | Verdict | Reason |
|---|---|---|---|
| `point.hpp`, `mask.cpp`, `CMakeLists.txt` | ~126 | keep | sub-tile points, stamping segments, draining specks, module shell |
| `generate.hpp`, `numbers.{hpp,cpp}` | 425 | keep shape, rewrite content | the panel's interface and the strict JSON loader; most fields describe the old design |
| `pencil_plan.hpp`, `pencil_*.{cpp,hpp}` (13 files) | 5336 | remove | the old whole-map planner |
| `homes.cpp`, `town_layout.{cpp,hpp}` | 2016 | remove | plan-to-mask glue and old starts; `homes.cpp` holds `settleMountains`, which `tiles.cpp` calls |
| `generate.cpp` | 167 | remove | old retry loop; salvage `recommendedEdge/smallestEdge/checkDocument` (~40) |
| `generator.json` | 50 | remove | values of the old design |
| `tiles.cpp` | 799 | unsure (lean keep) | tile-set transition rules any generator needs, but tied to `Context/Masks/Content`, homes and paving |
| `document.cpp` | 104 | unsure (lean keep) | writes vertex grids into a `MapDocument`; only water turn and homes are design-bound |
| `work.hpp`, `pass.hpp` | 291 | unsure | seeded noise, grid flood (~100) are generic; `Content`, pass list are old |
| `crossings.cpp` | 906 | unsure | bridge tile laying is hard-won data for a bridge component; placement follows the old plan |
| `accept.cpp` | 501 | unsure | walk, buildable, mine-site checks and `toTerrain` are generic; player quotas are old |
| `water.cpp`, `relief.cpp`, `scenery.cpp`, `ground.cpp` | 1351 | unsure | material for water, meadow relief, decoration components; each works on whole-map masks |
| `plan.hpp` | 61 | unsure | `VertexMask` keep, `Crossing` goes with `crossings.cpp` |
| `tools/mapgen/main.cpp`, `CMakeLists.txt` | 568 | keep a part, rewrite | PNG writer and `terrainPicture` (~200) work for any terrain |
| `tools/mapgen/plan_svg.{cpp,hpp}` | 481 | remove | draws `pencil::Plan` only |
| `tests/mapgen/pencil_plan_test.cpp`, `town_layout_test.cpp` | 597 | remove | test removed code |
| `tests/mapgen/generate_test.cpp` | 1361 | remove mostly | keep the ideas: equal settings give equal maps, save-load equality, tile and deposit invariants |

Sums: keep or keep-shape ~550; remove ~7600 (without tests) plus ~2000 test lines; unsure ~4000; tool part 570.
To settle "unsure": decide whether the first meadow slice reuses the vertex-grid model (`Content`: kind, height, object,
deposit). If yes, `tiles`, `document`, `accept` carry over; if not, all are reference material in git history.

## 3. Previewing a map as an image without playing

| What | Command (from the project root, PowerShell) | Gives |
|---|---|---|
| Build headless generator | `tools/check.ps1 -Target mapgen -NoTests -Config release` | `build\release\tools\mapgen\mapgen.exe` |
| Maps per seed | `build\release\tools\mapgen\mapgen.exe --seed 1..50 --players 4 --teams 2 --size 192 --out <dir>` | `.krmap`, report, top-down PNG (3 px a tile) |
| Sheet of 20 | `...\mapgen.exe --sheet --seed 100 --out <dir>` | `sheet-terrain.png` |
| Reports only / old plan only | add `--stats` / `--plan` | text / SVG |
| Game-rendered view of any map, hand-made too | `tools/kr.ps1 run --editor <file.map or .krmap> --camera 96,96,0.1 --window-size 1920x1080 --frames 30 --screenshot <out.png>` | PNG with real sprites; opens a window |
| Generator page, scripted | `tools/kr.ps1 run --editor new --editor-show "tab=generator,players=4,seed=7,map-size=192,generate" --frames 30 --screenshot <out.png>` | the panel and its result |
| Hand-made map statistics | `tools/check.ps1 -Target map_stats -NoTests`, then `build\debug\tools\map_stats\map_stats.exe --json <out.json>` | numbers only, no images; summary in `docs/research/tech-stack/map-statistics.md` |

Sources: tools/README.md:46-64, tools/mapgen/main.cpp:302-482, command_line.cpp:393-575.
- `mapgen` cannot load an existing map; no tool here draws a hand-made map top-down headlessly. Feeding
  `terrainPicture` from a map loader would be a small addition (inference).
- `--camera` zoom is clamped so that a very small value should show the whole map (camera.hpp:61-69; not tried).
- A catalogue of hand-made scenes already exists: `screenshots/inspiration/README.md` and `sources.csv` (157 graded views
  by tag with map and place, generator-slices.md:7-9; out of git). Contents not reviewed. It has no tag for roads.

## 4. Lessons

1. The plan started from the homes, so nothing composed the map: no dominant feature, unrelated scenes
   (ADR-0062; generator-sketch.md "Goal").
2. Deposits fitted into finished terrain look like stickers: coal 8 walking tiles from mines against 1-2 by hand (ADR-0063).
3. Any recognisable grid (places, noise, cells) is ruled out (ADR-0062); later straight seams, ruled rivers and square
   patches were still listed as faults (generator-slices.md "Plan into terrain").
4. Drawing split by layer over the whole map spread one mountain over several files; every start came out alike
   although the plan varied them. Element modules were planned but never built (generator-slices.md "Elements as modules").
5. Owner-flagged compositions: sea reaching almost to the middle (generator-slices.md "Sea"), huge massif, a team in the
   middle (handoff.md "Open", "Models").
6. Plugging dead ground with rock only improves the figure and gives huge mountains (generator-slices.md "Pencil plan").
7. Visual faults: bridge end and parapet seams; a marsh or shallow crossing read as a plain gap (generator-slices.md;
   editor-generator.md "Look").
8. Numbers are not the eye: height measures miss ground that only looks raised (handoff.md "Traps"); coal can seem to lie
   on a shelf (generator-slices.md "Mountains and barriers").
9. Rejecting finished maps and retrying is costly: up to 42 s at 12 players (generator-slices.md "Generation time").
10. Process: owner remarks became documents within seconds, five core designs in 21.5 hours; agents must evaluate before
    writing, and the generator is to be done properly (direction.md "Teraz").

**Note on the new shape.** "Sketch first, priority order, nothing overwrites, elements drawn alone" was already written
down: order of rank, "nothing is erased", one owner per cell, a per-element workshop (generator-slices.md). The code at
this commit still draws by whole-map passes (generate.cpp:123-133), so the idea is untested rather than failed. None of
these documents binds; only direction.md does, and it lists plan-before-terrain as a hypothesis.
