# Woodcutter render: chop/plant frames, falling tree, hand layer

Scope: slice G1-10b. Tags: **O** Observable, **I** Internal. `Ref` = `D:\Projekty\kam_remake_ref\src\`; `TM` = `Ref\units\tasks\KM_UnitTaskMining.pas`;
`WP` = `Ref\units\KM_UnitWorkPlan.pas`; `ST` = `Ref\units\actions\KM_UnitActionStay.pas`; `U` = `Ref\units\KM_Units.pas`;
`T` = `Ref\terrain\KM_Terrain.pas`; `RP` = `Ref\render\KM_RenderPool.pas`. Checkout `c24539f`; `Changelog.txt` top (r16397 and later) has no entry on
woodcutter drawing, tree fall or hand layers, so r16397 = code read. Not repeated here: walk slots, door step and hand-layer rule
(`economy-house-go-in-out.md` Q3, `unit-render.md` §1), phase machine and timing rules (`economy-work-task.md` §0-1), fall sprite lists
(`sprites-mapelem.md` §3), interpolation (`animation-interpolation.md`). Tick = 100 ms.

## Q1. Woodcutter at the tree, per tick

Plan values: cut `WalkStyle(tmp, uaWalkBooty, uaWork, 15, 20, uaWalkTool2, gsWoodCutterCut)`, DirNW/SW/SE/NE (1,3,5,7); plant
`WalkStyle(tmp, uaWalkTool, uaWork, 12, 0, uaWalk, gsWoodCutterPlant)`, DirN (`WP:266-271`; `WalkStyle` stores to/work/cycles/delay/from `WP:102-107`).
`SetActionLockedStay(time, action, stayStill=True, stillFrame=0)` (`U:185`). `stayStill=False` animates, `True` pins `AnimStep := stillFrame`
(`ST:101-115`). The unit never moves (`Stay`), its tile is the tree-adjacent `Loc`.

| Phase (`TM`) | Ticks | Drawn action (`fAction.fType`) | AnimStep | Direction | Layers | O/I |
|---|---|---|---|---|---|---|
| 2, 3 arrive: `Stay(0, ActionWalkTo)` x2 | 1 + 1 (time 0 -> one Execute each) | cut `uaWalkBooty`, plant `uaWalkTool` | pinned frame 0 | still the walk direction (not yet turned) | body `uaWalk` + hand child of that action (`U:517-520`) | O (2 ticks of standing with tool; `TM:273, 280-281`; `ST:97-122`) |
| 4 swing: `Stay(WorkCyc * max(frames,1), uaWork, stayStill=False)` | cut `15 * frames(uaWork, dir)`; plant `12 * frames(uaWork, N)` | `uaWork` | animates, +1 per tick (`ST:110`) | set to `WorkDir` first; if that dir has `Count < 1`, first dir N..NW with `Count > 1` (`TM:285-294`) | **one sprite**, no hand child (`U:515-516`) | O |
| 5 cut: `Stay(10, uaWork, True, 5, 5)` | 10 | `uaWork` | pinned to frame **5** | `WorkDir` | one sprite | O (`TM:301`) |
| 5 plant: `Stay(0, uaWork)` | 1 | `uaWork` | pinned frame 0 | N | one sprite | O (`TM:303`) |
| 6 cut: `FallTree` at phase start, then `Stay(20, uaWork, True, 5, 5)` | 20 | `uaWork` | pinned frame 5 | `WorkDir` | one sprite | O (`TM:324-329`) |
| 6 plant: `SetObject` (sapling) at phase start, `Stay(0, ...)` | 1 | `uaWork` | pinned frame 0 | N | one sprite | O (`TM:317-323, 329`) |
| 7 after | walk to `PointBelowEntrance`, thought `thHome` | cut `uaWalkTool2` if tree fell else `uaWalkBooty`; plant `uaWalk` | walk cycle | walk dir | body + child | O (`TM:333-334`; `TM:240-243` per `economy-house-go-in-out.md` Q1 row 10) |

Facts that follow:
- The swing is `WorkCyc` full loops of the swing animation (15 for cut, 12 for plant). Tick count = `15 * Count`; `Count` is in `unit.dat` (binary, **not verified**). I
- The "~10 ticks before the fall" is a stand-still on **swing frame 5**, not an animation. The fall starts at the **first tick of phase 6**, after those 10 ticks. The "~20 ticks after" is the same frame 5 pinned (`Stay(20)`); the unit does not turn or lower the axe. O
- The tree's fall plays during the first ticks of those 20 ticks (Q2); the woodcutter stays on frame 5 throughout and only then walks home. O
- Plant: sapling object appears at the start of phase 6 (`TM:321`), after the 12 swings + 1 tick pinned; delay 0 gives 1 more tick pinned on frame 0 (`AfterWorkDelay 0` -> `max(0,1)`, `economy-work-task.md` §1). Dig sound plays each `AnimStep mod Count = 0` in dir N (below). O
- Frame 5 as `StillFrame`: valid only if the woodcutter's `uaWork` anim has `Count > 5` in the four diagonal directions (binary, unverified; Remake does not guard it, `ST:113`). I
- Phase 4 does not reset `AnimStep`; the loop starts at whatever step the unit last had (inference from `TM:296-297` having no assignment; not tested). I

Sounds during work (`ST:68-94`, played only when `fTimeToStay >= 1`, tile fully revealed `ST:73, 108`): `sfxChopTree` when `AnimStep mod Count = 3` and dir != N; `sfxWoodcutterDig` when
`AnimStep mod Count = 0` and dir == N (the `else` at `ST:90` binds to the inner `if`; for dir N the dig is the effective branch). Only during the swing phase (pinned phases skip `MakeSound`, `ST:101-111`). O

## Q2. Falling tree

| Fact | O/I | Source |
|---|---|---|
| `FallTree(tile)` runs at phase 6 start with tile = vertex `KMGetVertexTile(Loc, WorkDir)`. If the tile object is a full-grown row of `CHOPABLE_TREES`, it **at once** sets `Land.Obj := Stump` object (column 6) and appends the `caAgeFall` object (column 5) to `FallingTrees` with start step `fAnimStep`. Returns False (no fall, no sound) if the object is not a full tree | O | `T:3233-3251`; `TM:325`; `Ref\res\KM_ResMapElements.pas:61-78` |
| The falling thing is **map element `CHOPABLE_TREES[row, caAgeFall]`** (e.g. 91, 101, 106, 111, 115, 120, 96, 125, 152, 156, 161, 166, 171). Its frames are that element's `mapelem.dat` `Anim.Step[1..Count]` (`Count` <= 30 `SmallInt`, + `MoveX/Y`), indexes into `Trees.rxx` (`+1`). Fall `Count`: 5/5/6/5 (rows 1-4), 6/6 (rows 5-6), 5 (row 7), 4 (row 8); pines rows 9-13 not listed in the note | O | `Ref\common\KM_CommonTypes.pas:71-75`; `RP:604, 611-612`; `sprites-mapelem.md:167-175` |
| Frame choice: `RenderMapElement1(elem, aAnimStep = fAnimStep - startStep, ..., aLoopAnim = False)`; `Interpolation.Tree` uses `step = aStep mod Count + 1` and sprite `Anim.Step[step] + 1` (with interpolation off or missing sprite). **One frame per tick**, frame 1 on the start tick; no loop flag so the last frame has no sub-step interpolation | O | `RP:496-502, 611`; `Ref\res\KM_ResInterpolation.pas:153-173` |
| Length: removed when `fAnimStep >= start + Count - 1`, so the fall lives `Count - 1` ticks (4 to 5 ticks for Count 5-6); frames drawn `1..Count-1` in my reading (the last frame coincides with removal; inference from the order `Inc(fAnimStep)` then check at `T:5431-5436`, render later) | O (length) / I (last frame) | `T:5431-5436` |
| Stump replaces it: `ChopTree` sets `TreeAge := 0`, removes the list entry; the stump **object was already in `Land.Obj` from tick 0**. So the stump is drawn **together with** the falling sprite during the fall (both lists are rendered: objects `RP:488-494`, then falling trees `RP:496-502`), then only the stump remains. Also removes a "stamp" near a house entrance if blocked | O | `T:3255-3270`; `T:3241` |
| Passability updates on tick 0 (rect grown by 1), not at fall end: the tile is walkable/buildable per stump rules immediately | O | `T:3247-3248`; `economy-work-task.md` §1 |
| Time from last swing: 10 ticks (pinned) -> fall tick 0. The fall is over (`Count-1` ticks) long before the woodcutter leaves (20 ticks) | O | `TM:301, 325, 329` |
| Sound: `sfxTreeDown` at the tree position, once, at `FallTree`, only if the tile is fully revealed (`CheckTileRevelation >= 255`) | O | `T:3244-3245` |
| Fog: with dynamic FOW and tile revelation <= 128 the animation step is forced 0 (frozen first frame); no fall sprite if vertex revealed <= `FOG_OF_WAR_MIN` | O | `RP:590, 606-610` |
| Save: `FallingTrees` (loc, elem, start step) is saved and loaded, so a fall resumes after load | I | `T:5237, 5300` |
| A tree with growth under `TREE_AGE_FULL` is not cut (`CanWorkAt`); and `Assert` caps fall length at 100 ticks | I | `TM:205`; `RP:501` |

mapelem.dat fields used (layout in `sprites-mapelem.md` §1): `Anim.Step[1..30]` (rxTrees sprite id - 1), `Anim.Count`, `Stump` (ShortInt, `KM_ResMapElements.pas:21`),
`DontPlantNear`, `CanBeRemoved`. The row-to-element mapping (which object falls, which is the stump) is **hardcoded** in `CHOPABLE_TREES`, not in mapelem.dat.

## Q3. Hand layer per phase

The layers follow the **action type** of the current action, not the task (`U:508-521`): `uaWalk` -> body `uaWalk` + child `uaWalkArm` if
`SupportsAction(uaWalkArm)`; `uaWalkArm..uaWalkBooty2` -> body `uaWalk` + child `act`; `uaWork..uaEat` -> **one** sprite of `act`, no child.
A `Stay` action uses the same rule with its own `ActionType`.

| Woodcutter phase | Action type | Body | Hand child | O/I | Source |
|---|---|---|---|---|---|
| Out to chop | `uaWalkBooty` | `uaWalk` | `uaWalkBooty` (axe, per house axe flag removal) | O (slot) / unverified (sprite = axe) | `WP:268`; `TM:251-255` |
| Standing at the tree before the swing (2 ticks) | `uaWalkBooty` (Stay) | `uaWalk` frame 0 | `uaWalkBooty` frame 0 | O | `TM:273, 281` |
| Swing, 10 + 20 pinned ticks | `uaWork` | `uaWork` (axe baked into the sprite) | **none** | O | `U:515-516` |
| Back with trunk (fell) | `uaWalkTool2` | `uaWalk` | `uaWalkTool2` | O (slot) / trunk sprite unverified | `WP:268`; `TM:240-243` |
| Back without trunk (tree gone) | `uaWalkBooty` | `uaWalk` | `uaWalkBooty` (axe again) | O | `TM:240-243` |
| Out to plant | `uaWalkTool` | `uaWalk` | `uaWalkTool` (sapling) | O (slot) / unverified | `WP:271` |
| Plant dig (12 loops + 2 pinned ticks) | `uaWork`, DirN | `uaWork` | none | O | `U:515-516`; `TM:296, 303, 329` |
| Back from planting | `uaWalk` | `uaWalk` | `uaWalkArm` (empty hand) | O | `WP:271`; `U:509-514` |
| Idle outside (stay, e.g. after failed work plan) | `uaWalk` Stay | `uaWalk` | `uaWalkArm` | O | `U:1481-1483` (stay `uaWalk`), `U:509-514` |

- Axe vs trunk vs sapling is decided by **which `unit.dat` slot** (`UnitAnim[uaWalkBooty / uaWalkTool2 / uaWalkTool, dir]`) the child sprite comes from. The woodcutter supports the whole range (`Ref\res\KM_ResUnits.pas:288`, per `economy-house-go-in-out.md` Q3). **Contents of these slots are binary and not verified**; the table labels (axe/trunk/sapling) come from the plan comments (`WP:266-271`, `TM:253`) and the Remake plan names `Booty` = "axe out", `Tool2` = "trunk back", not from sprite inspection. I
- The hand layer is drawn with the same `AnimStep` and direction as the body (`U:519-520`, same `V.AnimStep`/`V.Dir`), so the child must have the same frame count as the walk body for each direction. I
- No hand layer during `uaWork`: the swing sprites already include the axe/arms (the slot `uaWork` is a single full-body animation). O

## Attention

- Unverified (binary): `unit.dat` woodcutter `uaWork` frame count per direction (swing ticks, frame 5 valid?), `Count` of `uaWalkBooty/Tool/Tool2`, pine fall `Count` (rows 9-13). A short Python `-I` dump would close them.
- Order inside one tick (`FallTree` in the unit update vs `Inc(fAnimStep)` in terrain update) decides whether the fall's first frame shows on tick 0 or tick 1; not traced.
- For G1-10b: map to our model needs (a) a work-phase pose "pinned frame 5 for 30 ticks", (b) a falling-tree sprite object with life `Count-1` ticks over an already-placed stump, (c) per-phase second sprite for walks. (b) interacts with our map-object render; not designed here.
