# Design note: economy G3, production chains

Status: input to the G3 ADR; reviewed in reviews/economy-g3-production.md, fixes applied.

Stage G3 of phase 3 ([status](../status.md)): every remaining production house works. This note is the behaviour spec
of the simulation and of the few UI and render pieces the stage needs: the indoor work cycle and its timing, recipes and
output limits, ware orders, the terrain-target workers (quarry, fisher, farm, vineyard) and the mines, depleting stone
and ore, fish, crop growth, exhaustion, the swine farm and stables beasts, commands and save. It extends the G1 model
([ADR-0015](../decisions/0015-economy-g1.md): house with ware slots, tasks as explicit state machines, `RngKey`, tree
wheel) and the G2 model ([ADR-0018](../decisions/0018-economy-g2.md): field registry, flatten, commands).

**Sources.** Research reports in `docs/research/kam-remake/`: [food houses](../research/kam-remake/economy-g3-food-houses.md)
(FH), [war houses](../research/kam-remake/economy-g3-war-houses.md) (WH),
[deposits](../research/kam-remake/economy-g3-deposits.md) (DP), [fields](../research/kam-remake/economy-g3-fields.md)
(FL), [gaps](../research/kam-remake/economy-g3-gaps.md) (GP), [terrain-resources.md](../research/kam-remake/terrain-resources.md)
Q1 and Q2 (TR), [economy-work-task.md](../research/kam-remake/economy-work-task.md) (WT),
[economy-house-data.md](../research/kam-remake/economy-house-data.md) §2 (HD); current code:
code-map.md (CM, pinned to `a8a5254`). Tick = 100 ms. Pointers like "WH §2" mean
report WH, section 2. Type: Observable (the player can see it) or Internal (free to implement differently). Remake is
the behaviour reference throughout.

## 1. Scope

| In G3 | Out of G3 (later hook) |
|---|---|
| quarry; coal, iron and gold mines; fisherman; farm; vineyard | siege workshop (no output ware; siege machines are units) |
| mill, bakery, swine farm, stables, butchers, tannery | inn and school: G4 |
| iron smithy, metallurgist (gold), weapon and armor workshop, weapon and armor smithy | market; ware distribution sliders and ratios: G5 |
| ware orders for the four weapon and armor houses | statistics; AI |
| crop growth and harvest; stone, ore and fish depletion | sounds: the sim emits events and state only |
| exhaustion flag, event and house panel label | message-list UI: an event plus a house panel label only |

Remake-only features left out and listed in [deviations.md #45](deviations.md#d45): the armor workshop timber
and leather accept toggles (WH §2 E23) and the per-house ware distribution slider.

## 2. Work cycle

| # | Element | Design | Type |
|---|---|---|---|
| C1 | Cycle shape | Unchanged from G1 (WT §1-2): inputs taken at the start of the house animation, product added to `wareOut` after the last house action, then rest `max(workerRest·10 − 1, 1)` ticks and the next search in the same tick. An interrupted cycle (house destroyed, worker gone) loses the inputs and gives no product (FH §3) | Observable |
| C2 | Step timing | One engine rule over the step index, not per-plan data. `T_k = round_half_even(frames_k × repeat_k)` (as Delphi `Round`), with `repeat` an integer fraction (numerator/denominator, no float). Action 0 waits `max(T_0 − 1, 1)`; action k ≥ 1 waits `max(T_k − 1, 1)` when k ≤ N − 10, else `max(T_k − 2, 1)`; then 1 tick to the output. N = actions in the plan. Plans with ≤ 10 actions get the `−2` branch for every later action; bakery and butchers run 4 and 9 actions one tick longer, weapon houses 1, armor workshop 3, armor smithy and gold 4 (FH §1, WH §1). Corrects WT §1 ("dead branch") | Observable (up to 9 ticks per cycle) |
| C3 | Plan data | Every new cycle lives in `assets_src/houses/work_plans.json` in the sawmill shape (CM §1). `houseSteps` may hold a group with a repeat count, e.g. `{"group": [w2, w3, w4], "times": 4}`, so the data reads like the source; the loader unrolls it. `repeat` accepts fractions (`0.25`, `0.1`) parsed to an exact integer fraction. Frame counts come from `houses.dat` through the importer (`workFrames[5]`) | Internal |
| C4 | Product count | Per produced ware `resProduction` (houses.dat via importer, `overrides` in `houses.json`; HD §2). Metallurgist 2 gold per cycle, bakery 2 bread, butchers 3 sausage, tannery 2 leather (FH §1, WH §1) | Observable |
| C5 | Recipes | Houses without orders keep the flat `consumes` AND-list (iron smithy and metallurgist: ore + coal; mill corn; bakery flour; butchers pig; tannery skin; swine and stables corn). Order houses get a per-output `consumes` list in `work_plans.json`, the same shape as the flat AND-list (one `canStart` path; "the same ware twice" is a plain count test): axe, lance, bow `[{timber, 2}]`; leather armor `[{leather, 1}]`; wooden shield `[{timber, 1}]`; sword, pike, crossbow, iron armor, iron shield `[{iron, 1}, {coal, 1}]` (costs from WH §2). All outputs of one house share one step list (WH §1) | Observable |
| C6 | Output limit | A cycle starts only while every ware it would produce has `wareOut < 5`; for the swine farm a full pig or a full skin stack blocks the cycle even when no beast would be released (FH §3). `kMaxWareOut` stays one constant | Observable |
| C7 | Workshop gate | Houses with the data flag `outputSumLimit` in `houses.json` (weapon and armor workshop and smithy) also do not look for work while the sum of their `wareOut` is ≥ 5. A flag per type, no type switch in code. The sawmill and the food houses do not have it (FH §3 corrects WT §2) | Observable |
| C8 | No work | No input, a full output, no order or no target: no task; the worker stays in the house and retries after `max(workerRest, 1)·10` ticks; house Idle, no animation (WH §3, FH §3) | Observable |
| C9 | Delivery cap | Inputs keep the G1 demand cap of 5 per slot (`kInputDemandCap`) | Observable |

Indoor cycles of G3 (steps in WH §1 and FH §1; frame counts from the importer):

| House | Consumes → produces | Steps | Actions |
|---|---|---|---|
| Mill | corn → flour | w2 ×47 | 1 |
| Bakery | flour → bread | (w2, w3) ×7 | 14 |
| Butchers | pig → sausage | w1, (w2, w4, w3) ×6 | 19 |
| Tannery | skin → leather | w1, w2 ×29 | 2 |
| Swine farm | corn → pig + skin (if a beast is released, B1) | (w2, w3) ×4, w2 | 9 |
| Stables | corn → horse (if a beast is released) | w1, w2, w3, w4, w5 | 5 |
| Iron smithy | iron ore + coal → iron | (w2, w3) ×4, w2, w3 ×0.25 | 10 |
| Metallurgist | gold ore + coal → gold | (w2, w3, w4) ×4, w2, w3 ×0.1 | 14 |
| Weapon workshop, weapon smithy | recipe (C5) | w1, (w2, w3, w4) ×3, w5 | 11 |
| Armor workshop | recipe (C5) | (w2, w3, w4) ×4, w2 ×0.25 | 13 |
| Armor smithy | recipe (C5) | (w2, w3, w4) ×4, w2, w5 | 14 |

"w2 ×47" is one step of 47 animation loops; "(…) ×7" is a group repeat. Field workers and mines append their in-house steps after the trip (W-table, D2).

## 3. Ware orders

| # | Element | Design | Type |
|---|---|---|---|
| O1 | Houses | Weapon workshop, armor workshop, weapon smithy, armor smithy only: a per-type data flag `orders` in `houses.json`. All other houses produce their fixed recipe (WH §2) | Observable |
| O2 | State | Per house `order[4]` (u16, 0..999, start 0, so a new house makes nothing) and `lastOrderProduced` (0..4, start 0), plus `orderCompletedShown` for O6. Saved and hashed | Observable |
| O3 | PickOrder | Sequential, not proportional: scan the 4 slots starting after `lastOrderProduced`, wrapping, and take the first slot with `order > 0`, that ware's `wareOut < 5`, and the recipe inputs present (two different wares each ≥ 1; the same ware twice needs ≥ 2). A slot without inputs is skipped, so a missing ingredient never blocks another ware. Orders 6 and 2 give 1,2,1,2,1,1,1,1 (WH §2) | Observable |
| O4 | Decrement | The picked order drops by 1 and `lastOrderProduced` is set when the cycle starts, in the same step that takes the inputs; an interrupted cycle still spends the order (WH §2) | Observable |
| O5 | Slot order | Rotation follows the `outputs` order in `houses.json`: weapon smithy sword, pike, crossbow; weapon workshop axe, lance, bow; armor smithy iron armor, iron shield; armor workshop wooden shield, leather armor (WH §2; Open 3) | Observable |
| O6 | Completed event | Any order change clears `orderCompletedShown`. When all four orders are 0 right after a pick and no event was emitted since the last change, the sim emits `WareOrderCompleted{house}` once and sets the flag (WH §2) | Observable |
| O7 | Command | `SetWareOrder{house, slot, delta}` appended to the `Command` variant and codec; the result is clamped to 0..999; dropped for a house of another hand, a non-order house or an empty slot | Internal |
| O8 | Input steps | Left click ±1, right click ±10, Shift multiplies by 100 (Shift+left ±100, Shift+right ±1000, clamped); Alt+left counts as right; the minus button negates. Hold-to-repeat and the mouse wheel (±5, ×10 with Shift) are later (WH §2) | Observable |

## 4. Terrain-target work

One generalised target kind set replaces the hard-coded chop and plant pair (CM §1: `FieldWorkKind`, `FieldAction`,
`planFieldWork`, `updateFieldWork`): **chop, plant, stone, fish, corn cut, corn sow, wine**. Each kind has data in
`work_plans.json` (range, work cycles, after-work delay, animations, product) and one search and one effect function in
`sim`. Mines are an in-house cycle with an ore pick and no walk (D2).

| # | Element | Design | Type |
|---|---|---|---|
| W1 | Search area | Quarry (range 16), fisher (14), farm and vineyard (10): the set of every tile whose shortest path cost from the tile below the entrance is ≤ range·5 (Dijkstra over `Walk` tiles, cost 5 per straight step and 7 per diagonal, diagonal steps refused where an object blocks diagonals; GP §1). Whether Remake's fill re-expands a tile reached again by a shorter path is unread, so Tests pins a boundary tile. The woodcutter keeps its G1 search | Observable |
| W2 | Candidates | Stone: walkable P with a stone stage on the tile above, P not in the top row (DP §1). Fish: pairs (walkable P, direction d) with the 8-neighbour in d being water whose Fish component holds a shoal with `fishCount > 0`, so a tile with 3 such neighbours weighs 3; only neighbours in a body with fish count (inferred reading of DP §1). Corn: registry corn tiles with no overlay; age 0 is a sow target, age 255 a cut target, both in one pool; when the farm's corn output is ≥ 5 only sow targets (FL §2). Wine: wine tiles at age 255 (FL §2). All kinds exclude a tile another unit stands on in a work step (Remake: a unit whose action is locked), and the avoid tile of a retarget (W5) | Observable |
| W3 | Order and choice | The candidate list is in our own order (tile index, then direction for fish), built from the flood fill. Choice is one draw from a stateless `RngKey` (domain work, subject unit, nonce tick, salt purpose; ADR-0015 §6), not a shared stream. Farm and vineyard: a near list (`dx² + dy² ≤ 25` from the tile below the entrance, Remake `Sqr(range div 2)`) is drawn from first, the far list only when near is empty (FL §2). Others: uniform | Observable (distribution), Internal (draw) |
| W4 | Stand and facing | Stone: stand on P, face north. Fish: stand on P, face d; the catch tile is one step in d. Corn: stand on the field tile, no turn (the walk-in direction, or the first direction N..NW with more than 1 frame when it has none). Wine: stand on the field tile, face north (DP §1, FL §2) | Observable |
| W5 | Retarget | While walking, the walk is abandoned when the target tile is taken or the resource is gone; on arrival the target is re-checked (resource present, tile free, worker on it). On failure a new search runs from the house with the old target excluded and the worker walks straight on; none found: home without a ware. For fish the retarget applies only at the arrival check; a failed catch at the effect walks home with no retarget (W6). Corn: a cut target found at age 0 on arrival becomes a sow and walks back with `WalkTool`, not the `Walk` of a planned sow (FL §3, DP §1, WT §3) | Observable |
| W6 | Effect moment | At the end of the work swing, once: stone dig (D3), fish catch (S2), sow, cut corn, cut grapes (F4). A failed effect (stone gone, no fish, crop not ripe) gives no ware; the trip still completes. A failed fish catch plays the full work and shows a Work2 still frame at the effect, walks back with `Walk` (empty), enters the house, runs no step and spends the cycle (rest follows) | Observable |
| W7 | Yield | `resProduction` of the house per successful trip (fisher 1 through the existing override); added after the in-house steps; a sow trip yields nothing (FL §3) | Observable |
| W8 | Output gate | Quarry, fisher and vineyard do not search while their output is ≥ 5; the farm switches to sow-only (W2) (WT §2) | Observable |
| W9 | Task state | `WorkTask` keeps one `target`/`stand` pair; it gains the kind (appended `FieldAction` values) and the fish direction. Append-only enums, save bounds updated | Internal |

Per-kind data (animations from `unit_dat.hpp`, all present, GP §3; work time = cycles × frames of the work animation in
the facing direction, at least 1):

| Kind | Out walk | Work | Back walk (with ware) | Cycles | In-house steps | Source |
|---|---|---|---|---|---|---|
| Stone | Walk | Work | WalkTool | 8 | w1, w2 ×9, w5 | DP §2 |
| Fish | Walk | Work1 throw 13 ticks, Work2 loop 10·n ticks (n the Work2 frame count in the facing direction), Work pull 15 ticks | WalkTool | 10 (Work2) | none; after-work delay 0; rest 50 ticks after the trip | DP §2; [fisher trip](../research/kam-remake/economy-fisher-trip.md) |
| Corn cut | WalkTool | Work | WalkBooty | 6 | none | FL §2-3 |
| Corn sow | Walk | Work1 | Walk | 10 | none (no product) | FL §2-3 |
| Wine | WalkTool2 | Work2 | WalkBooty2 | 5 | w1, w2 ×11, w5 | FL §2-3 |

After-work delay is 0 for stone, corn, wine and fish (FL §3, DP §2, fisher trip). The in-house steps of the other kinds use the C2 timing.

## 5. Stone and ore

| # | Element | Design | Type |
|---|---|---|---|
| D1 | Deposit byte | Sim holds no tile id. `m_ores` (CM §2) becomes a u8 deposit per tile: resource (stone, coal, iron, gold), stage 0..5, exhausted flag. This fulfils ADR-0004 point 4 (`deposit: u8` per tile), so no amendment. Import maps the original tile id → deposit through the TR Q1 stage tables; render maps deposit → drawn tile through the same table, coal included. The miner's search reads the deposit. Mine placement (G2 P8) does not: in Remake r16397 a mine stands on a mountain-edge tile that holds no ore (`TileGoodForIronMine`, `KM_Terrain.pas:1226-1242`), so the import's mine-site bits stay a separate per-tile array (`m_ores` renamed `m_mineSites`), not part of the deposit. A tile with a deposit takes its passability flags and its drawn tile from the deposit, never from its corners; only tiles without a deposit re-blend (D3). A corner-kind change keeps the deposit. Exhausted stone and exhausted coal clear the deposit and become plain ground; only exhausted gold and iron keep one, with the exhausted flag. The stage-1 stone look (TR Q1 :31) takes its ground from the corners of the tile below, in render | Internal |
| D2 | Mine cycle | No walk. At cycle start the miner picks an ore tile in the mine rect centred on the tile below the entrance (DP §1; left, top, right, bottom: coal 4,5,5,2; iron 7,11,5,2; gold 7,11,6,2): the richest non-empty stage class wins, stage 1 only inside the rect shrunk by 2, stage 2 inside the rect shrunk by 1, stages 3-5 anywhere; one `RngKey` draw within the class. Steps w1, w2 ×23 (coal) or ×24 (iron, gold), w5. At the end of the house work the tile is lowered one stage; the ware is added only if the tile still holds a valid stage of that ore, so a tile already lowered but still a stage yields again and is lowered again, and only an exhausted tile gives nothing (two miners on the last stage: the second gets nothing) (DP §1-2) | Observable |
| D3 | Stone dig | At W6 the tile above the stand drops one stage (TR Q1 sequence; the A/B look variant is render's, D4), then the G2 flatten (S8) runs on that tile with the elevation rule ignored (TR Q1). Stage 1 → exhausted: the tile becomes the clean ground of the tile below: that tile's ground kind when its corners are only Stone and one of Grass, CoastSand, Dirt, Snow, SnowOnDirt, else Grass (Remake's tile-below rule in vertex form). A corner shared with a tile that still holds a stone deposit becomes Stone, every other corner the ground kind, so the spent tile shows a stone edge towards the remaining stone as Remake's transition tiles do; neighbours that hold no deposit re-blend by our vertex-kind blending (TR Q1; Open 2). A non-stone tile at the dig gives no ware | Observable |
| D4 | Ore dig and look variants | One stage down in the deposit; no height change; exhausted gold and iron are unwalkable mountain, exhausted coal walkable dirt (turns its corners to Dirt, which is sim; TR Q1). Look variants (stone A/B, iron stage 4 as 150 or 259, exhausted gold 157-159, iron 160-163, coal 35/36) carry equal flags and stage, so render picks them by a hash of (x, y, map seed, stage), not an `RngKey` in sim (ADR-0004 points 5 and 8). Distribution uniform | Observable (look) |
| D5 | Rotation | The tile rotation after a dig is look only, by the same hash (ADR-0004 point 8), not a sim draw | Internal |
| D6 | Updates | Every dig reports through `TerrainDirty`; passability, walk-connect, light and the drawn tile follow the dirty rect | Internal |

## 6. Fish

| # | Element | Design | Type |
|---|---|---|---|
| S1 | Water body | The Fish passability component of the catch tile (one step in d); the component exists (`walk_connect.cpp:130-136`) and a lone water tile has `kNoArea`, as in Remake (GP §2) | Internal |
| S2 | Catch | Reduce `fishCount` of the shoal with the highest count in that water body by 1 (tie: lower unit-pool slot); at 0 the shoal is removed. No shoal with fish: no ware (GP §2, DP §2). The arrival check and the walk abandon (W5) count any shoal with `fishCount > 0` in the water body; only the effect takes the highest-count shoal | Observable |
| S3 | Look | The shoal's drawn fill level follows `fishCount` as today (CM §2) | Observable |

## 7. Fields

| # | Element | Design | Type |
|---|---|---|---|
| F1 | Registry | `FieldEntry.stage` is replaced by `age` (0..254, 255 ripe) plus a `stubble` bit. The visual stage (terrain tile, object) is derived from age by thresholds in `assets_src/objects/map_objects.json`: corn 1..6 sown (61), 7 (59), 11 (60), 22 (60 + object 58), ripe (60 + object 59); wine 1 (object 54), 8 (55), 17 (56), ripe (57), terrain 55 throughout (FL §1). Corn age 0 is tile 62 fresh and tile 63 with `stubble`; the bit is set by cut corn and mission stage 6, cleared by sow and road | Observable |
| F2 | Growth | Age +1 per visit while 1 ≤ age ≤ 254; corn at 32 and wine at 25 jump to 255. A 200-bucket wheel at phase `tile % 200`, like trees; a tile is in the wheel while growing, rebuilt from the registry on load, not saved. No owner or house condition (FL §1) | Observable (period), Internal (wheel) |
| F3 | Sow to ripe | Corn 6001..6200 ticks after sowing, wine 4601..4800 after planting or harvest, by tile phase: 24 visits from age 1 give first visit 1..200 plus 23·200, so FL §1's 4801..5000 is an arithmetic slip (TR Q2 has 4600..4800). Endpoints assume growth runs before units (X6) | Observable |
| F4 | Field effects | Sow: age 1, tile 61, into the wheel; the registry is re-checked first, so no corn is written onto a tile that stopped being a field (a road laid during the swing): an Internal consistency fix of a Remake path inferred from code (FL §3). Cut corn: only at 255; age 0, `stubble` set (tile 63), no object. Cut grapes: only at 255; age 1, object 54, into the wheel (FL §3) | Observable |
| F5 | Mission import | A mission stage maps to an age: the stage's first age plus a draw below half the gap to the next stage (Remake `SetField` with random age, `KM_Terrain.pas:3424-3468`, always on the mission path via `AddField`). Corn 0→0, 1→1..3, 2→7..8, 3→11..15, 4→22..26, 6→0 with `stubble`; wine 0→1..3, 1→8, 2→17..20. The draw is a stateless `RngKey` (domain terrain, subject tile), so fields ripen scattered. Ripe stages (corn 5, wine 3): Remake gives age 31 or 24 with the ripe look, ripe for harvest at the first growth visit (1..200 ticks); our look is derived from age, so we import them as 255, ripe at once (deviation #36; FL §1, TR Q2) | Observable |
| F6 | One source | `TileSurroundings::cropField` is fed from the registry, which ends the ADR-0018 §10 double source; the crop object and tile become derived output, and the load check compares them with the registry | Internal |
| F7 | Writers | G2 builders, road and house dig keep writing the registry (ADR-0018 §10) with ages: corn field age 0 (no `stubble`), wine field age 1 | Internal |

## 8. Exhaustion

| # | Element | Design | Type |
|---|---|---|---|
| E1 | Flag | `House::exhausted` becomes a reason: none, no trees, stone, coal, iron, gold, fish too far, cannot catch. Saved and hashed | Observable |
| E2 | When set | A search that finds nothing sets the reason. Quarry and fisher first search excluding busy tiles, then once more ignoring them; only an empty second search counts (DP §3). Mines: no ore in the rect. Fisher: "too far" when no water tile lies within diagonal distance 14 of the tile below the entrance (straight-line test, not the flood fill), else "cannot catch" (DP §3) | Observable |
| E3 | Event and reset | `HouseExhausted{house, reason}` once per flag set; a later search that finds a resource clears the flag, so the event can come again (DP §3) | Observable |
| E4 | Retry | The worker stays and retries after `max(workerRest, 1)·10` ticks forever; the house does not close (DP §3) | Observable |
| E5 | Mid-trip | No re-check at the start of the house work: a mason whose stone vanished produces nothing, and a miner whose tile is no longer an ore stage produces nothing; a tile lowered but still a valid stage yields (D2; DP §2-3) | Observable |

## 9. Swine farm and stables

| # | Element | Design | Type |
|---|---|---|---|
| B1 | State | `beastAge[5]` (u8) per house, all 0 when built; saved and hashed; lost on destruction (FH §2) | Observable |
| B2 | Feeding | 1 corn per cycle at the start, always. After the last house action, one `RngKey` draw (salt "beast") picks a slot that gains 1 age; then the highest slot with age > 3 is released and reset to 0. Released: swine adds 1 pig + 1 skin, stables 1 horse; otherwise no product. An interrupted cycle skips the feeding (FH §2-3) | Observable |
| B3 | Render | Each slot with age > 0 draws its beast loop at stage `min(age, 3)` from the imported beast table (`houseDatBeastIndex`, GP §3), at house position plus the loop's move offset, frame from the house flag animation counter, after the house's other actions (smoke, flags, idle) and under the Work1-5 layers that show the breeder; only for complete houses. The beast sounds of FH §2 are audio's, from the same counter | Observable |

## 10. UI, data, save

| # | Element | Design | Type |
|---|---|---|---|
| X1 | Order panel | For order houses (O1), built with `kr/ui/panel_kit.hpp`: header "Delivers (x N)", one row per non-empty output slot (ware icon, output count, minus, order number, plus), then a "Costs" header and one row per ware with its one or two ingredient icons (WH §3). Numbers ≥ 1000 cannot occur (max 999). Clicks go out as `HouseAction` values and become `SetWareOrder` | Observable |
| X2 | Exhausted label | The house panel shows a label for the reason (E1) while the flag is set | Observable |
| X3 | Data | `work_plans.json`: plans for every G3 house (C3), recipes (C5), target kinds with their data (§4); `houses.json`: `orders` and `outputSumLimit` flags (the coal mine needs no `mine` key: Remake's ore rule covers iron and gold, coal uses the plain build rule); resource tile table (D1) in a data file; field thresholds in `map_objects.json` (F1). Loader checks: recipe wares are inputs and outputs of the house, group repeats unroll to ≤ 24 actions (Remake `MAX_WORKPLAN`, WH §1) | Internal |
| X4 | Commands and events | `SetWareOrder` appended (O7). Events: `HouseExhausted{reason}`, `WareOrderCompleted`; terrain changes through `TerrainDirty`. Audio and the message list later read these | Internal |
| X5 | Save | `kWorldSaveVersion` bumps per slice without migration (44 orders, 45 deposits, 46 field ages). In `visit` and `hashState`: orders, `lastOrderProduced`, `orderCompletedShown`, exhaustion reason, beast ages, field ages and `stubble` bits, `WorkTask` kind and direction, the deposit array (D1). Derived and rebuilt on load, not saved: crop wheel | Internal |
| X6 | Tick order | Unchanged from ADR-0015 §10 and ADR-0018 §15; crop growth runs in the terrain phase beside tree growth, before units (as `growTrees`; F3 endpoints depend on it) | Internal |

## 11. Tests

Critical tests written with the implementation slices: determinism (same seed and commands give the same state hash
with all G3 houses working, including the beast draw and order picks); save and load in the middle of a mine cycle, a
fisher trip, a farm trip and with beasts and orders set; codec round trip of `SetWareOrder`; the step timing rule C2
on synthetic plans (N ≤ 10, N = 14, fractional repeat with half-even rounding); `work_plans.json` parsing (group
repeat, fraction, recipes, target kinds) and the real-data plan totals with `KR_KAM_REMAKE_DIR`; the original tile
id → deposit import and the deposit → drawn tile table (every stage has a next or exhausted entry, every campaign-map
tile with an ore or stone stage gets a deposit, and the mine-site bits are unchanged); mission stage to age range mapping (F5).

Scenario pins for the review session, as files in `tests/data/scenarios/` ([ADR-0017](../decisions/0017-scenario-expectations.md)):

1. Ticks per cycle, phase 9 to output: bakery 356, butchers 348, mill 376, tannery 375, swine 254, stables 142 (FH §1); the weapon and armor houses from the importer frame counts (C2).
2. Order rotation: orders 6 and 2 give 1,2,1,2,1,1,1,1; a slot without inputs is skipped; a new house makes nothing (O3).
3. Workshop gate: total output 5 stops a weapon workshop with every per-ware stack below 5; a swine farm with 4 pigs and 4 skins still works (C6, C7).
4. Order completed: one event when the last order runs out, again after a change (O6).
5. Corn: sow to ripe 6001..6200 ticks, visual thresholds 7/11/22/32; wine 4601..4800 (F1-F3); farm with 5 corn only sows (W8).
6. Retarget: a ripe target cut by another farmer turns into a sow (W5).
7. Stone: 5 digs from stage 5 to exhausted, flatten after each, clean ground after the last (D3); a quarry search with a tile at path cost exactly range·5 reached only via a detour pins W1.
8. Mines: richest class first, poor stages only near the house, ware lost when two miners share the last stage (D2).
9. Fish: catch reduces the largest shoal in the body, removes it at 0; a pond with no fish gives "cannot catch", no water within 14 gives "too far" (S2, E2).
10. Exhaustion: one event per flag set, cleared when a resource appears, worker retries every `max(workerRest, 1)·10` ticks (E3, E4).
11. Swine and stables: corn consumed per cycle, no product before a beast reaches age 4, at least 4 cycles per beast; a full skin stack blocks the swine farm (B2, C6).
12. Interrupted cycle: house destroyed mid-cycle loses inputs and spends the order (C1, O4).

Vocabulary to add first: order commands, expectations on house orders, beast ages, exhaustion reason, field age at a
tile, deposit at a tile, shoal `fishCount`.

## 12. Open

1. **Mission field ages** (F5). Confirmed in session 86: Remake randomises on the mission path, within half the stage gap. Open: a ripe mission field (corn 5, wine 3) imports as 255 (ripe look, harvestable at once, up to 200 ticks earlier than Remake) or as 31/24 (Remake's timing, but our age-derived look shows the previous stage until the first growth visit). Decided by the owner in session 86: 255, deviation #36.
2. **Exhaustion ring look** (D3). A tile with a deposit takes flags and look from the deposit, and the ring around an exhausted stone tile blends by our vertex-kind blending instead of Remake's transition tiles. The owner compares side by side in game; a `deviations.md` entry is proposed only if it looks different. Known vertex-model limit: a spent tile with stone on two opposite or three sides has four Stone corners and blends as plain stone (Remake draws tiles 140/141) until one of those neighbours is spent.
3. **Armor slot order.** Armor workshop wooden shield first and armor smithy iron armor first come from `houses.json`; confirm against `houses.dat` (WH Open).
4. **Fisher details.** Answered by the fisher trip research (§4 Fish row, W5, W6): no in-house steps, after-work delay 0, rest 50 ticks; a failed catch walks back with `Walk`.
5. **Relabel cost.** Check whether `PassabilityCache::update` relabels the whole map (`walk_connect.cpp:102-114`). A stone exhaustion changes passability, so a full 1024²×5 relabel per dig would need measuring.
6. **`SowCorn` on a road** (F4) is inferred from Remake's code, not seen in play; the fix is Internal only if the path is reachable.
7. **Remake vs original feeding order** (B2): Remake feeds after the animation as an anti-abuse change; unknown for the original (FH Open). Remake's order is kept.
