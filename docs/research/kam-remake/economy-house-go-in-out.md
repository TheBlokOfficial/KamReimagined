# Wejście i wyjście z domu (GoInOut) i animacje drwala

Trigger: in `woodcutter_chop.json` the woodcutter vanishes on the tile in front of the house instead of stepping onto the
door tile; its hands are not drawn while walking. English, per the brief. Tags: **O** Observable, **I** Internal.
`Ref` = `D:\Projekty\kam_remake_ref\src\`; `GIO` = `Ref\units\actions\KM_UnitActionGoInOut.pas`; `U` = `Ref\units\KM_Units.pas`;
`UV` = `Ref\units\KM_UnitVisual.pas`; `WP` = `Ref\units\KM_UnitWorkPlan.pas`. Checkout `c24539f`; `Changelog.txt:17-23` does not
touch this area, so r16397 behaviour = the code read. Terms: **entrance** = house tile `(Position.X + EntranceOffsetX, Position.Y)`
(`Ref\houses\KM_Houses.pas:405-406`); **street tile** = the tile below it (`:409`). Our code calls the street tile `door`.

## Q1. Remake GoInOut

| # | Fact | O/I | Source |
|---|---|---|---|
| 1 | Go in: from the street tile to the **entrance tile**, direction `dirN`, `fStep` 1 -> 0. Go out: entrance -> street tile (or a left/right neighbour), `fStep` 0 -> 1, direction `KMGetDirection(door, street)` (S when straight, SW/SE when sidestepping) | O | `GIO:73-77, 298-306, 360-361` |
| 2 | Duration: `fStep` moves by `GetEffectiveWalkSpeed(diag)` per tick = `1/StepsPerTile` (straight), `1/StepsPerTileDiag` (sidestep). `StepsPerTile = Round(1/Speed)`, `Speed = unit.dat/240`; typically 10 ticks straight, 14 diagonal. Same speed as walking, so a door step looks like a normal step | O | `GIO:440-442`; `Ref\res\KM_ResUnits.pas:446-447, 456-462, 602-603` |
| 3 | Drawn during the whole action, **fully opaque, not clipped, no alpha**. Position `KMLerp(door, street, fStep)`, plus a house-specific slide to the doorway: `Mix(0, offset, fStep)`, `offset = (EntranceOffsetXpx - 20)/40` in X and `EntranceOffsetYpx/40` in Y (house.dat). The offset is added in full on the first frame out, so there is no jump | O | `GIO:323-347, 443`; `Ref\res\KM_ResHouses.pas:753-761`; `UV:98-109`; `U:2325, 2358-2360` |
| 4 | Visibility: `Visible := fStep > 0` is set every tick. Going in, the unit is visible on every tick except the last one, where it has reached the entrance (`fStep <= 0`): it **vanishes on the entrance tile**. Going out, it is visible from the first tick, so it appears at the entrance (the slide offset puts it at the doorway). Paint of a settled unit and worker ends at `if not fVisible` | O | `GIO:444, 446-449`; `U:497, 1027` |
| 5 | Animation: the action type passed to the action is drawn while it runs (`uaWalk`, or the plan's `uaWalkBooty`/`uaWalkTool`/`uaWalkTool2`); `AnimStep` advances every tick of the step. Direction as in row 1 | O | `GIO:62-64, 494`; `U:508-521` |
| 6 | Tiles, in: at the start the street tile is released and the **entrance tile** is taken (`UnitRem(Position)`, `UnitAdd(PositionNext)`), so the unit holds a tile while walking in; at the end the entrance tile is released. Out: at the start `UnitAdd(street)`; the entrance tile is never held by a unit inside | I (shows as: nobody can stand on the street tile while a unit exits) | `GIO:285-320, 475-483` |
| 7 | Entering waits (action retries each tick) while the entrance tile holds a unit. Entering a destroyed house cannot start | I | `GIO:275-282, 369-375` |
| 8 | Exit rule, in order: (a) street tile below the entrance if `CanStepTo` (no unit, passable, diagonal rule); (b) else left or right neighbour of the street tile that passes `CanStepTo`; both free = `KaMRandom(2)` (0 = left); (c) else, centre tile / left / right with an **idle allied unit** (`Stay`, not locked, not an animal): that unit gets `SetActionWalkPushed`, the exiting unit waits until the tile is empty, restarts if the pusher changed; centre preferred, then random L/R; (d) else it stays inside and retries every tick. The sidestep walks diagonally (door -> side tile) | O | `GIO:179-272, 378-396, 403-424` |
| 9 | At the end going in: `PositionF := entrance`, `InHouse := house`; a woodcutter re-adds the house axe flag (`haFlagpole`) | O | `GIO:451-467`; `U` mining `KM_UnitTaskMining.pas:254-255` |
| 10 | Callers: exit with `WorkPlan.ActionWalkTo` (phase 0), enter with `actWalkFrom` (phase 8): chop out `uaWalkBooty`, in `uaWalkTool2` when the tree fell else `uaWalkBooty`; plant out `uaWalkTool`, in `uaWalk` | O | `KM_UnitTaskMining.pas:240-243, 251, 336`; `WP:268, 271` |

## Q2. Our code and the gap

| Place | What it does | Source |
|---|---|---|
| Go in | When the unit stands on the street tile (`unit.tile == door`, `door.y = house.y + 1`) and idle, `enterHouse` runs **at once**: frees the tile, sets `insideHouse = true`, `StayAction`. Then a `doorTicks` wait (`straight` step ticks, min 1) runs inside before phase "Enter" | `src/sim/src/world.cpp:429-440`; `house_work.cpp:296-298, 383-388`; `citizen_home.cpp:132-141` |
| Go out | `leaveHouse` puts the unit **on the street tile at once** (`standOutside`: place occupancy, `insideHouse = false`, `tile = next = below`, Stay); `direction = S`; then the `doorTicks` wait, then `walkUnitTo(stand)`. If the tile below is taken (`canPlaceUnit`) or impassable, it waits inside; no left/right, no push | `world.cpp:442-467`; `house_work.cpp:313-328` |
| Draw | `placementOf` returns no sprite when `unit.insideHouse`; pose = snapshot `posX/posY` (the unit's tile-centre position) and the action's anim | `src/game/src/unit_sprites.cpp:134-141, 50-76` |

Gap against Remake (rows refer to Q1):

| What | Remake | Ours |
|---|---|---|
| Tile where it vanishes (row 4) | entrance tile, after a visible step of ~10 ticks | **street tile**, the instant `enterHouse` runs; the `doorTicks` wait is spent invisible (the timing equals Remake, the motion is missing) |
| Where it appears (rows 1, 4) | entrance tile, then slides to the street tile over ~10 ticks | street tile at once, **stands still** ~10 ticks (Stay, direction S) and then starts walking: a visible pause |
| Motion/animation of the step (rows 2, 3, 5) | walk animation, lerp, doorway slide | none: no position interpolation across the door, no slide, no walk/booty animation |
| Occupancy (row 6) | entrance tile held while going in; street tile held from the exit start | street tile freed at the entry tick; entrance tile never held; street tile held from the exit tick |
| Exit with the street tile taken (row 8) | sidestep L/R (random if both), push an idle ally, else wait | wait inside only |
| Entering with a unit on the entrance tile (row 7) | waits | not modelled (the entrance is not an occupiable tile in our model) |
| Total ticks per door step | `Round(1/Speed)` (10 typical) | `stepTicksOf(...).straight` (min 1): the same, as designed (`citizen_home.cpp:136`) |

Cause of "disappears in front of the house" (verified from code): visibility in `placementOf` follows the sim flag `insideHouse`,
which our sim sets for the whole door step, and the position of the unit during that step is the street tile; there is no
position that interpolates onto the entrance tile. (Inference: a fix needs a door-step state in the sim or a render-only pose; not proposed here.)

## Q3. Woodcutter animations

| Phase | Remake action slot (body is always drawn as `uaWalk`/`uaWork`, plus a separate hand layer) | Source |
|---|---|---|
| Out of the house and walk to the tree (chop) | `uaWalkBooty` (axe in hand; house axe flag removed) | `WP:268`; `KM_UnitTaskMining.pas:251-255` |
| Swing | `uaWork`, directions NW/SW/SE/NE (1, 3, 5, 7) | `WP:266, 268` |
| Walk back, tree fell | `uaWalkTool2` (the trunk) | `WP:268`; `KM_UnitTaskMining.pas:240-243` |
| Walk back, no tree | `uaWalkBooty` (`ActionWalkTo`) | `KM_UnitTaskMining.pas:243` |
| Plant: out | `uaWalkTool` (sapling), direction N | `WP:270-271` |
| Plant: work / back | `uaWork`, DirN / `uaWalk` | `WP:271` |

Which of Booty/Tool/Tool2 shows an axe or a trunk is data in `unit.dat` (sprites) and not verified here (binary); the woodcutter supports
`uaWalk, uaWork, uaDie, uaWork1, uaEat..uaWalkTool2`, i.e. `uaWalkArm`, `uaWalkTool`, `uaWalkBooty`, `uaWalkTool2`
(`Ref\res\KM_ResUnits.pas:288`).

**Is the plain walk sprite meant to be drawn without the tool? Yes, confirmed (O).** Every walk of a citizen is **two sprites**: the body
`uaWalk` (parent) plus a child hand layer. For action `uaWalk` the child is `uaWalkArm` (when the unit supports it); for
`uaWalkArm..uaWalkBooty2` the child is that action's own animation (`Ref\units\KM_Units.pas:508-521`; layer table `unit-render.md` §1).
The body alone is deliberately armless, so a walk body without the hand layer shows missing hands.

**Our render (verified):** `addUnit` pushes **one** sprite from `animationOf(action)` (`unit_sprites.cpp:165-182`); `animationOf` returns
`Walk` for `WalkAction`, `Work`/`StayAction::anim` for stay (`src/sim/include/kr/sim/unit.hpp:498-512`); `drawnAction` only handles
the fish (`unit_sprites.cpp:382-388`). `UnitAction::WalkArm` is read only for the group flag (`:206-207`). So: no hand layer, the
slots `WalkBooty/WalkTool/WalkTool2` are never chosen (the sim has no per-phase walk animation: `grep` finds none in `src/`), and a walking
woodcutter is the bare `Walk` body in every phase. The invisible right hand is the missing child layer.

## Attention

- Not verified: house.dat doorway offsets per house, `unit.dat` Speed of the woodcutter, and which of Booty/Tool/Tool2 shows axe vs trunk.
- Float accumulation in `fStep` (`Single`) may shift the door step by one tick in Remake; the integer count `Round(1/Speed)` is the nominal value.
- Left/right sidestep and push are Observable only when the tile below is busy; they matter once several workers share a house front.
