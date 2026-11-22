# Design review: economy G3, production chains

Applied to the note on 2026-11-10.

Subject: [economy-g3-production.md](../../design/economy-g3-production.md) (uncommitted version, 2026-11-10), input to the G3
ADR. Criteria: contract, Notes "Design review". Sources: research FH, WH, DP, FL, GP, terrain-resources Q1 and Q2
(TR), code map (a8a5254), ADR-0004, house-placement research (PL). Remake code not read; our code spot-checked
(`sim/terrain.hpp`, `sim/passability.hpp`, `sim/walk_connect.*`).

Result: **51 keep, 2 replace, 4 open** (57 elements). "keep + fix" means the element stays and the note needs the
stated correction before the ADR.

## 1. Verdicts

| Element | Type | Verdict | Reason / proposal |
|---|---|---|---|
| C1 cycle shape | Obs. | keep | WT §1-2, FH §3 |
| C2 step timing | Obs. | keep | Rechecked: bakery 378−1−4−18+1 = 356, butchers 348, mill 376, tannery 375, swine 254, stables 142 (FH §1); N−10 branch counts match WH §1. Scenario pin 1 |
| C3 plan data | Int. | keep | Group repeat unrolled by the loader keeps one engine path; exact fractions avoid float |
| C4 product count | Obs. | keep | Pin "Delivers (x N)" and per-cycle counts from the importer (WH Open: weapons 1 or 2) |
| C5 recipes | Obs. | keep + fix | Write each order recipe as a per-output `consumes` list (`[{timber, 2}]`, `[{iron,1},{coal,1}]`), the same shape as the flat AND-list, not Remake's two-slot `WARFARE_COSTS` pair: one `canStart` path, and O3's "same ware twice needs ≥ 2" becomes a plain count test. Identical behaviour |
| C6, C7 output gates | Obs. | keep | FH §3, WH §2. Scenario pin 3 |
| C8, C9 | Obs. | keep | WH §3, FH §3 |
| O1-O4, O6 orders | Obs. | keep | WH §2. Pins 2 and 4 |
| O5 slot order | Obs. | **open** | Note Open 3: does `houses.dat` give armor smithy iron armor first and armor workshop wooden shield first? Importer check, one line of test |
| O7 command | Int. | keep | Hand check, clamp and empty-slot drop are right for multiplayer |
| O8 input steps | Obs. | keep + fix | Add Alt+left = right click (WH §2). Hold-to-repeat and the wheel are Remake UI the note defers: put them in the backlog by name |
| W1 search area | Obs. | keep + fix | State the set as "every tile whose shortest 5/7 path cost from the centre is ≤ range·5" (Dijkstra over `Walk`, `canStepDiagonal`). GP §1 describes a DFS that adds a tile on first visit; whether it re-expands on a shorter path is unread, so pin a boundary tile (cost exactly 80 via a detour) in the stone scenario. 33×33 window, cheap on 1024² |
| W2 candidates | Obs. | keep | Matches DP §1, FL §2. Fish pairs: DP's wording ("at least one neighbour has fish ... over all (P, direction-to-water) pairs") leaves open whether a water neighbour of a fishless body still counts as a pair when another neighbour has fish; the note's choice (only fish-body neighbours) is the reasonable reading, mark it as inferred |
| W3 order, draw | Obs./Int. | keep | One uniform draw over a set is order-free as a distribution; tile-index order is replay-stable |
| W4 stand, facing | Obs. | keep | DP §1, FL §2 |
| W5 retarget | Obs. | keep + fix | A cut target converted to a sow on arrival returns with `WalkTool`, not the planned sow's `Walk` (FL §3) |
| W6-W8 | Obs. | keep | FL §3, DP §2, WT §2 |
| W9 task state | Int. | keep | Append-only enums, as G1 |
| Per-kind table | Obs. | **open** | Fisher in-house steps, fisher after-work delay, and the back walk after a failed catch or failed dig (`Walk`?) are not in the research. Question for one researcher look (WP fisher plan, `W:489-499` per DP) before the fisher slice |
| D1 single source | Int. | **replace** | See §2. Named alternative "deposit byte": `m_ores` (u8 per tile, already saved) becomes `m_deposits` u8 = resource (stone, coal, iron, gold, 2 bits) + stage 0..5 (3 bits) + exhausted flag. Import maps original tile id → deposit with the TR Q1 table, render maps deposit → tile id. Same observable behaviour, keeps ADR-0004 points 2, 4 and 5, same memory, no ADR amendment |
| D2 mine cycle | Obs. | keep + fix | The note says the rect is "around the entrance"; DP §1 ("Common: search centre = tile below the house entrance") puts it one row lower. A one-row error changes which ore a mine reaches. Use the tile below the entrance, or confirm in the mapping. Scenario pin 8 |
| D3 stone dig | Obs. | **open** | Stage sequence, flatten and ground kind from the tile below are kept. Open: the exhaustion look (§2). Variant A/B as D4 |
| D4 ore dig, variants | Obs. look | **replace** | The A/B stone variant, iron 150/259 and the exhausted variant (157-159, 160-163, 35/36) are look only: equal flags and stage. Drawing them in sim with `RngKey` puts appearance in sim state (ADR-0004 point 5). Alternative: render picks the variant by hash `(x, y, mapSeed, stage)` as ADR-0004 point 8, rotation likewise (D5). Distribution stays uniform. Exception: coal exhaustion turns corners to Dirt (walkable), which is sim, and the deposit records it |
| D5, D6 | Int. | keep | ADR-0004 points 8 and 13 |
| F1 water body | Int. | keep | The Fish component exists: `PassabilityCache::relabel` labels all five passabilities (`walk_connect.cpp:130-136`), so note Open 7 is closed. A single water tile has `kNoArea` (`walk_connect.hpp:16-17`), which matches Remake's "nil if `aWaterID = 0`" (GP §2) |
| F2, F3 | Obs. | keep | GP §2 (largest shoal, first in list order; our tie = lower pool slot is invisible). Pin 9 |
| G1 registry | Obs. | keep + fix | Note Open 1: add a `stubble` bit to `FieldEntry` (set by cut and mission stage 6, cleared by sow and road). Age plus the bit gives tiles 62 vs 63 with the registry still the single source (G6). A single look would be a deviation for no gain |
| G2, G3 growth | Obs. | keep | Note Open 4 is the note's way: 24 visits from age 1 = first visit 1..200 + 23·200 = 4601..4800; FL §1's 4801..5000 is an arithmetic slip (same rule gives corn's 6001..6200). Endpoints assume growth runs before units in the tick (code map: `growTrees` before units); say so in X6. Pin 5 |
| G4 field effects | Obs. | keep | Open 8 stays as written |
| G5 mission import | Obs. | **open** | FL §1 and TR Q2: Remake draws a random age within the stage on map load (`aRandomAge`), so mission fields ripen scattered; G5's first-age start ripens them in lockstep. Question: confirm the flag is set on mission load; if yes, a stateless `RngKey` (domain map load, subject tile) within the stage's age range, else keep G5 |
| G6, G7 | Int. | keep | Ends the ADR-0018 §10 double source |
| E1-E4 | Obs. | keep | DP §3. Pin 10 |
| E5 mid-trip | Obs. | keep + fix | "A miner whose tile was lowered produces nothing" contradicts D2 and DP §2: a lowered tile still at a valid stage is lowered again and yields; only a tile no longer an ore stage yields nothing. Reword |
| B1-B3 beasts | Obs. | keep | FH §2, GP §3. Open 9 (feed order): keep Remake's after-animation feed, it is the reference |
| X1, X2, X4, X6 | Obs./Int. | keep | WH §3 |
| X3 data | Int. | keep + fix | Drop "`mine` key for coal" (note Open 6, answered: PL "Mines" rule covers iron and gold; the coal mine uses the normal `tpBuild` rule, house-placement row 6). Coal enters only the deposit byte for the miner's search |
| X5 save | Int. | keep + fix | Save the deposit array instead of "terrain tile ids of resources" (D1) |

## 2. Stone and ore state (note Open 2)

Sim has no tile id today: vertex kinds, `tileBases` (passability flags of the original base) and `m_ores`
(`terrain.hpp:46-64, 214`). D1's "tile id is the only store" would add a tile-id array to sim and have sim read
appearance ids, against ADR-0004 points 2 and 5, while point 4 and its Q1 row already chose `deposit` in state with
the look from a table. The deposit byte (§1 D1) does what D1 needs at the same size.

Exhaustion look: vertices are shared, so setting the exhausted tile's four corners to the ground kind also touches
eight neighbours, and ADR-0004 point 8 clears their base overrides. A neighbour still holding stone would then get its
flags and blend from mixed corners, while Remake leaves stone tiles untouched (TR Q1, `TileHasStone` skip). Rule to
add: a tile with a deposit takes its flags and its drawn tile from the deposit table, never from corners; only
non-deposit tiles re-blend. The ring around the exhausted tile then blends by ADR-0004 point 6 instead of Remake's
`TRAN_TILES` spread, which may look different. Question for the ADR: accept the blended ring after a side-by-side
check in game; if it differs visibly, a `deviations.md` entry, else nothing.

## 3. Proposals

Ranked by impact: (1) deposit byte instead of tile id (D1, X5): avoids a sim tile-id store and an ADR-0004
amendment, cost none, risk low. (2) Variants and rotation by render hash (D4, D5): removes sim draws for look, cost
none. (3) `stubble` bit (G1): one bit, no deviation. (4) Per-output `consumes` recipe (C5): one code path. None for
`deviations.md` yet; the exhaustion ring (§2) may become one.

## 4. Fix list for the note

Rename the field elements G1-G7 to F1-F7 and the fish elements F1-F3 to S1-S3, so they do not collide with stage
names (G1, G2, G3); update the cross-references (W6 "G4", Tests "G1-G3", "G5", Open 1, 8). Then apply every
"keep + fix" and "replace" row above and close Opens 1, 3, 6 and 7 as answered here.
