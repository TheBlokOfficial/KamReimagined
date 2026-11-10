# G3 research: food and animal houses (mill, bakery, swine, stables, butchers, tannery)

Sources: Remake `c24539f` (= r16397 behaviour; `Changelog.txt:17-22` touches none of these houses). WP = `src/units/KM_UnitWorkPlan.pas`, TM = `src/units/tasks/KM_UnitTaskMining.pas`, SS = `src/houses/KM_HouseSwineStable.pas`, U = `src/units/KM_Units.pas`. Frame counts and `ResProductionX`/`WorkerRest` from `D:\Gry\KaM Remake Beta r16397\Export\houses.dat.csv` (CSV, lines in table). Tick = 100 ms. Tags: **O** Observable, **I** Internal.

## 1. Work cycles (confirms WP:326-349 and 452-488, no corrections to the plans)

Common (**O**, per `economy-work-task.md` §1): worker stays inside (no walk), phase 9 takes the input and starts action 0; product is added to output only after the last action; then rest `WorkerRest*10-1` ticks (TM:339-425). Product count per ware = `ResProductionX` (WP:124-131).

| House | Input / cycle | Output / cycle | Steps (action x frames) | CSV lines | Sum T (ticks) | Cycle phase 9 to output | Rest |
|---|---|---|---|---|---|---|---|
| Mill | 1 corn | 1 flour | Work2(8) x47 | 280-286 | 376 | 376 | 49 |
| Bakery | 1 flour | 2 bread | 7 x [Work2(24), Work3(30)] | 46-52 | 378 | 356 | 49 |
| Butchers | 1 pig | 3 sausage | Work1(15) x1, then 6 x [Work2(27), Work4(3), Work3(30)] | 86-95 | 375 | 348 | 49 |
| Tannery | 1 skin | 2 leather | Work1(29) x1, Work2(12) x29 | 442-449 | 377 | 375 | 49 |
| Swine | 1 corn | 1 pig + 1 skin, only if a beast is ready (section 2) | 4 x [Work2(30), Work3(30)], Work2(30) | 422-429 | 270 | 254 | 49 |
| Stables | 1 corn | 1 horse, only if a beast is ready | Work1..Work5 (30 each), 1 time | 382-392 | 150 | 142 | 99 |

- **O** Mill 376 ticks / flour is 37.6 s per flour from 1 corn; bakery 2 bread per ~35.6 s + 4.9 s rest; butchers 3 sausage per ~34.8 s; tannery 2 leather per ~37.5 s. Swine one cycle ~25.4 s + 4.9 s rest, stables ~14.2 s + 9.9 s rest. Cycle length = phase-9 duration + 1 tick (task done) + rest, then the next cycle starts in the same tick (`economy-work-task.md` §2).
- **I** Action durations: `T_i = Round(frames * repeat)` (WP:116-121). Phase 9 waits `T0-1`; later actions wait `T_i-1` while `fPhase < ActCount`, else `T_i-2` (TM:376-379); then +1 tick for the skip to output. Here `fPhase` is the task phase (starts at 10 for action 1), so for plans with more than 10 actions the `-1` branch is live for the first `ActCount-10` later actions: bakery (14 actions) 4 of them, butchers (19 actions) 9 of them (so butchers 375-1-9-18+1 = 348, bakery 378-1-4-18+1 = 356). Plans with at most 10 actions (mill, tannery, swine 9, stables 5, sawmill 3) use `-2` for all: total = sum T - 2*(N-1). This corrects `economy-work-task.md:31` ("`-1` branch practically dead") for bakery and butchers only; the effect is 4 to 9 ticks per cycle.
- **O** Which action plays (haWork1..5) matters only for the house sprite and the sound; swine-farm cut sounds play at Work2 frames 10 and 20 and Work3 frame 1 (U:2115, cosmetic, uses `Random`, not `KaMRandom`).
- **O** Mapping to `assets_src/houses/work_plans.json`: Mill, bakery, butchers, tannery fit the existing sawmill shape (`consumes`, `produces`, `houseSteps` with `action`, `repeat`; the plan lists for bakery/butchers need the repeated groups unrolled or a `group` repeat, order matters). Butchers: Work1, then (Work2, Work4, Work3) x6 (WP:480-486, note the order 2,4,3). Product counts come from `resProductionX` in `houses.json` data (Mill 1, Bakery 2, Butchers 3, Tannery 2, Swine 1 each, Stables 1). Swine needs two products and a gate (section 2). The "ticks" above need the `-1`/`-2` rule from the engine, not stored per plan.
- **O** Tannery: `Flag3` animation is zeroed by Remake (`KM_ResHouses.pas:804`; already `hiddenActions: ["flag3"]` in `houses.json`).

## 2. E23: swine stable and stables beasts (SS:1-116, TM:388-397)

**I** State per house: 5 beast slots, `fBeastAge[1..5]` byte, all 0 at build (saved, SS:41,92). Beast is ready when age > 3 (age 4).

| Step | Rule | Tag | Cite |
|---|---|---|---|
| Corn delivered / consumed | Corn is taken at the start of each cycle (phase 9), one per cycle, whether or not an animal is released | O | TM:345-346; WP:328,341 |
| Feeding | At the end of the cycle (after the last house action, before output) one slot `KaMRandom(5)+1` gets age +1. Deliberately after the animation so leaving and re-entering the house cannot speed it up | I (RNG) / O | SS:51; TM:391-397 |
| Release choice | After the increment, the highest slot index with age > 3 is the released beast (0 = none). It is reset to age 0 immediately (`TakeBeast`). Ages never exceed 4 because every increment that reaches 4 is taken in the same cycle | I | SS:52-62 |
| Product | If a beast was released (`fBeastID <> 0`): swine adds 1 pig + 1 skin, stables add 1 horse, to the output store. No beast: no product, cycle still cost 1 corn and full time | O | TM:408-409,413-416 |
| Cycles per beast | Min 4 (same slot chosen 4 times). Max 16 (pigeonhole: 5 slots x 3 + 1). Average not computed; slots are shared by random pick, so the sequence of pig appearances is irregular | O | derived from SS:46-55 |
| RNG | Exactly one `KaMRandom(5)` per finished cycle, drawn in the tick of the output phase (the shared sim RNG). Drawn even if the cycle has no result. Cosmetic sound uses non-sim `Random` | I | SS:51; SS:79,81 |

**What the player sees (O)**: SS:95-113 and `KM_RenderPool.pas:976-993`. Each slot with age > 0 draws a beast sprite at its own fixed position with growth stage `Min(age,3)` (stages 1..3; age 4 is never on screen because it is taken in the same tick). Beast sprites come from `BeastAnim[house][slot][stage]` (houses.dat, not read here) and animate with the flag animation counter; they draw above the house work animation (flames etc.), the worker (breeder) animation draws above the beasts. Beasts are drawn only when the house is complete. A slot goes empty (sprite vanishes) when its animal is released.

**Sound (O, cosmetic)**: for each existing beast slot `I` (0..4), when `(FlagAnimStep + 20*I) mod 100 = 0`, play one of four pig or horse sounds (`Random(4)`), only when the house tile is fully visible (fog 255). That is one sound per beast per 10 s, staggered by 2 s per slot (SS:65-83). Not simulation state.

**Where it differs from the sawmill model (I)**: the house has persistent per-house state (ages) that must be saved/loaded and hashed; it uses sim RNG inside the work cycle; the output is conditional on state. Beast ages are lost when the house is destroyed (no refund).

## 3. Conditions with no work and specials

| Condition | Result | Tag | Cite |
|---|---|---|---|
| Input below count (corn 1 / flour 1 / pig 1 / skin 1) | No task is created; the worker idles in the house and rechecks after `max(WorkerRest,1)*10` ticks (50, stables 100) | O | U:746-752, 666-667 |
| Any product's output >= 5 (`MAX_WARES_IN_HOUSE`) | No cycle. Swine checks pig and skin separately: full pig OR full skin blocks the whole cycle, even if the cycle would release no beast | O | U:748-749; Defaults:299 |
| Output limit 5 vs workshop limit | `MAX_WARES_OUT_WORKSHOP` (sum <= 5) is only for weapon/armor smithy and workshops (`KM_ResHouses.pas:670`). It does not apply to the sawmill, mill, bakery, butchers, tannery, swine, stables, so the per-ware limit 5 is the only block. This corrects `economy-work-task.md:54`, which lists the sawmill under that rule | O | U:662-664; ResHouses:668-671 |
| Beast ready but ware not delivered | Not possible: the beast is released only inside a finished cycle | I | TM:393-397 |
| Production orders | None for these houses (`DoesOrders` is for smithies and workshops); recipe is fixed | O | U:717-721 |
| Interrupted cycle (destroyed, closed for worker) | Input already consumed is lost and the output is not added. For swine and stables the feeding step is skipped too (no age, no RNG draw) | O | TM:344-351, 391-397 |
| "Closed for worker" abuse | Fixed earlier in Remake: `Changelog.txt:151` (older than r16397). The feed-after-animation rule (TM:391-392) is part of it | O | Changelog:151 |
| Delivery side | The house accepts at most 5 of each input (the generic limit); not read here | O | `KM_Houses.pas:1672` (unverified in detail) |

## Open

- Beast sprite frames, pivots and the number of sprites per slot/stage (`BeastAnim`, `fBeastAnim` in `KM_ResHouses.pas`, around lines 889-894) were not read; needed for the E23 render.
- Frame counts used here come from the Polish-named `houses.dat.csv` export; check our importer produces the same Work1..5 counts (the work-plan importer reads `houses.dat` directly).
- The `-1`/`-2` rule should be verified by a measured cycle in a scenario (bakery/butchers 348 vs naive 339 ticks).
- Expected number of cycles per pig/horse (random-slot process, not computed) if the designer wants a number for the UI or balance notes.
- Whether the original (not Remake) feeds after or before the animation is unknown; the code comment says the order is an anti-abuse change by Remake.
- Input slot capacity for delivery (`KM_Houses.pas:1591-1672`) and the market/storehouse pig-skin flows are outside this slice.
