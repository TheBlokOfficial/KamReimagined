# Why implementers read before the first edit

**Source.** `impl_calls.txt` (scratchpad), 6 of 21 agents, all implementers (no mapping-type slice exists in the file). Every call appears twice in the file (identical index pairs and sizes, in all agents); treated as a logging artifact, unique calls counted. Chars = tool result size, calls before the first Edit. Classes by my reading of each call's purpose (inference, not agent statements).

Agents: af90 = af90f0f3af (G2-8a, map brief), abb3 = abb3791d3e (G2-7c1, spec+file list, no map), a0c9 = a0c9f3ccf1 (G2-3b, map), acdf = acdfe79fe4 (G2-6a, map), a41b = a41b6443eb (G2-7c2, spec+file list, no map), a385 = a385eeb816 (G2-5a, map).

## 1. Classification (k chars, unique calls, before first Edit)

| Class | af90 | abb3 | a0c9 | acdf | a41b | a385 | Sum | Share |
|---|---|---|---|---|---|---|---|---|
| a locate place | 16 | 3 | 16 | 14 | 11 | 10 | 69 | 10% |
| b state/types | 13 | 10 | 22 | 45 | 15 | 24 | 129 | 18% |
| c neighbour behaviour | 60 | 36 | 30 | 32 | 70 | 13 | 241 | 33% |
| d conventions/tests | 31 | 8 | 52 | 21 | 17 | 21 | 149 | 21% |
| e spec/map (mandated) | 12 | 1 | 8 | 13 | 3 | 11 | 49 | 7% |
| f re-read of brief content | 0 | 12 | 0 | 0 | 18 | 0 | 30 | 4% |
| g contract + git | 10 | 9 | 10 | 9 | 9 | 9 | 55 | 8% |
| total | 142 | 79 | 138 | 133 | 142 | 87 | 721 | |

Evidence per class:
- **c** af90: world.cpp 480-690 (11k) and 240-375 (7.5k), deliver.cpp (8.9k), delivery_target.cpp (9.4k), logistics.cpp (5.8k), calls 15-21, 52-59. The brief names these functions (`openDemand`, `offeredWares`, `addInputWares`) but not what they do. a41b: unit_interaction.cpp x4 ranges (13.5k + 6.6k), unit_walk 7k, pathfinder 4.7k, occupancy.hpp 5.5k, calls 14-37, to learn what "free" and "pushable" mean in code. abb3: destroyHouse, build_task, build_dig, plan.cpp openSite, unit_death, calls 10-45.
- **d** a0c9: 52k, of which test files 40k (state_archive_test 6k, mission_houses_test 11.7k, original_map_test 7k, build_query_test 9.7k, world_save_test 4k; calls 32-55) plus the save-version grep 4.2k. af90: site_dig_test whole (14k) plus delivery_test (10k), calls 42-65. a385: world_save_test 14.5k, calls 44-49. The "write 3-4 critical tests" requirement forces reading tests every time (how to build a World, `makeWorld`, fingerprint table).
- **b** acdf: unit.hpp 440-700 (14k), data headers grep 9.8k, pool.hpp 3.6k, RouteGoal 3.9k, calls 5-21, 46, 62. a385: world.hpp 95-205, 425-450, 800-840 (13k), calls 8-13, plus house_types/kWareCount greps.
- **a** af90 calls 34-38: where ware ids get resolved (world_assembly.cpp 10k whole), a0c9 calls 20-25: original_map.cpp 200 lines (10.8k) to find where tile bases are set. Locating is cheap when the map gives file and line (about 3% in abb3); expensive when the answer is "somewhere in game".
- **f** abb3 calls 1,5,17 (spec rows + dig-map summary, 12k) and a41b call 6 (dig-map 13.7k whole) + 10-12 (spec greps): the brief already carried "In short" extracts of S11/S21/S9/S10/S22 and still pointed to the docs; both agents opened them.
- **e** map read whole by 4 agents (8-13k), always in full, not by section.

## 2. Replaceable by a current interface document

| Reads | Share of total | Doc could replace? |
|---|---|---|
| b: struct layouts, World members, Pool API, enum values (acdf 5-21,46; a385 8-13; a0c9 26-27) | 18% | Largely yes: 70-80% would shrink to a page of public types + invariants + save-version rules |
| c: "what does X do for a site/house" (af90 15-21,52-59) | 33% | Partly. A contract line per function ("openDemand: skips non-Done houses, called from ...") would cover signatures and guards; but the agent edits these bodies, so needs the code anyway (about 40% replaceable) |
| d: how to build a test World, fingerprint table, save-test idiom (a0c9, a385, af90) | 21% | Yes for "how to test" (a one-page recipe: `makeWorld`, `insertBuiltHouse`, fingerprint row procedure); scenario/test files themselves are the real examples (about 60% replaceable) |
| a: where to hook | 10% | Yes, if the doc lists extension points (new task kind, new demand, new overlay) |
| f: re-reads | 4% | Fixed by briefs: give the extract OR the pointer |
| Real code unavoidable | | bodies being edited: world.cpp destroyHouse/damageHouse, deliver.cpp, build_dig.cpp, unit_interaction step code (a41b) |

Estimate: an interface doc plausibly removes 25-35% of pre-edit chars (about 180-250k of 721k). It would not touch c-class reads of code the agent modifies.

## 3. Reads caused by structure

| Symptom | Evidence | Structural change |
|---|---|---|
| One house/site lifecycle spread over `world.cpp` (1494 lines; 30 of 54 mentions of destroyHouse/damageHouse/housesMatchTerrain/deliveriesMatchHouses/insertBuiltHouse/openDemand/updateInputDemand) | Read in 5 of 6 agents, 4-11k per slice: af90 14-19, abb3 10/13/16, acdf 36-43, a385 15-19,25, a41b 52-55 | Split `world.cpp` by concern: `house_lifecycle.cpp` (insert/destroy/damage/site demolish), `world_checks.cpp` (`*Match*`/`*Hold` load invariants), `world_save.cpp` visit. Then the guard `buildState != Done` lives in one place |
| `world.hpp` (962 lines, fan-in 82) read by range in all 6 agents: 5-13k each, targeted greps for member names | af90 30,32,46; acdf 28-33,64-67; a385 8-13; a41b 63-69; abb3 55 | Move private state groups into sub-structs with own headers: `HousePool`/`SiteState`, `DeliveryBook`, `PlanBook` (`plan.hpp` already exists); World keeps thin forwarding. Interface header per subsystem stays about 100 lines |
| Site/Done guards scattered (logistics.cpp, delivery_target.cpp, deliver.cpp, world.cpp; commit 8013aac) | af90 52-59 reads 5 files to place one-line lookups; brief names "one-line lookups in logistics.cpp, delivery_target.cpp" | One predicate/accessor (`ware slots of house` in `ware_slot.hpp`, already begun) that all four call; a site becomes a distinct type/state with its own slot view |
| Save-version / fingerprint ritual | a0c9 30-35,100-143; a385 90-101; acdf 116-125; af90/a41b brief paragraphs | Generate fingerprint expectation or add helper `bumpSaveVersion` script; document in one place |
| Walking/step rules (unit_interaction 919 lines, unit_walk, pathfinder) | a41b 14-37 = 50k to find the "free/pushable" meaning | Expose a small `stepFilter`/`freeNeighbours(tile)` query in `occupancy.hpp` so new rules (push-off, walk-out) reuse it instead of re-deriving |
| Terrain/ore data reaches sim through game | a0c9 12-25 = 30k | Boundary doc: who computes per-tile data and where it is stored |

Caveat: file line counts and member counts are from `Grep` count over `src/sim`; whether a split reduces reads is an inference, not measured.

## 4. Did mapped briefs reduce reading?

| Agent | Brief type | Pre-edit k chars | Prod-line budget | k per budgeted line |
|---|---|---|---|---|
| abb3 | spec rows + places + files | 79 | 80 | 1.0 |
| a385 | map | 87 | about 100 | about 0.9 |
| acdf | map | 133 | not stated | n/a |
| a0c9 | map | 138 | 120 | 1.15 |
| af90 | map | 142 | 120 | 1.2 |
| a41b | spec rows + places + files | 142 | 130 | 1.1 |

- **No measurable reduction.** The two unmapped briefs span the same range (79k, 142k) as the four mapped ones (87-142k); scope, not map, tracks volume. Not a controlled comparison (different slices, n = 6).
- **What the maps did:** class a fell (abb3 3%, but also af90 11% despite a map), e is 12-13k per mapped agent (map read whole), and git/branch/contract overhead is constant (about 9k).
- **What they did not do:** c, d, b untouched. Maps give "where" and "what to do" but not "what the neighbour does" or "how to test". acdf's map was pinned to a commit and the agent still read 45k of type definitions.
- **Duplicated content:** briefs with inline extracts (abb3, a41b) still led to opening the full source docs (class f, 12-18k).

## Strongest conclusions

1. Neighbour behaviour (c, 33%) plus test/convention reading (d, 21%) is more than half; location is only 10%, so maps that say "where" are solving the small part.
2. A per-subsystem interface doc with type layouts, guard semantics and a test recipe could replace about a third of pre-edit chars (b, a, most of d); neighbour bodies still need code.
3. `world.cpp`/`world.hpp` concentration (house lifecycle, load checks, demands in one file) is read in 5 of 6 agents; splitting by concern is the structural fix. Briefs should also pick extract or pointer, not both.
